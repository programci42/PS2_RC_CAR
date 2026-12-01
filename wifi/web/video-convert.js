/* PS2 camera: convert a downloaded recording (MJPEG + 8 kHz mu-law AVI) to MP4 or GIF
   in the browser (ismail #4016). Sound is AAC when the browser can encode it
   (WhatsApp, iPhone and most players do not play Opus inside MP4, ismail #4044),
   otherwise Opus. The PS2 always records AVI; the conversion runs on the
   viewing device: MP4 = H.264 + Opus through WebCodecs and mp4-muxer, GIF = gifenc.
   Both libraries come from cdn.jsdelivr.net, so MP4/GIF need internet; AVI does not. */
window.ps2Video = (() => {
  const MUXER = 'https://cdn.jsdelivr.net/npm/mp4-muxer@5.2.2/+esm';
  const GIFENC = 'https://cdn.jsdelivr.net/npm/gifenc@1.0.3/+esm';
  const fcc = (b, o) => String.fromCharCode(b[o], b[o + 1], b[o + 2], b[o + 3]);
  const u32 = (b, o) => (b[o] | b[o + 1] << 8 | b[o + 2] << 16 | b[o + 3] << 24) >>> 0;

  /* Walk the RIFF tree; collect '00dc' JPEG frames and '01wb' audio. */
  function parse(buf) {
    const b = new Uint8Array(buf), frames = [], audio = [];
    let us = 400000, w = 320, h = 240, alen = 0, arate = 8000, stype = '';
    if (fcc(b, 0) !== 'RIFF' || fcc(b, 8) !== 'AVI ') throw Error('not an AVI file');
    const walk = (start, end) => {
      for (let o = start; o + 8 <= end;) {
        const id = fcc(b, o), size = u32(b, o + 4), body = o + 8;
        if (id === 'LIST') walk(body + 4, Math.min(end, body + size));
        else if (id === 'strh') stype = fcc(b, body);
        else if (id === 'strf' && stype === 'auds') arate = u32(b, body + 4) || arate;
        else if (id === 'avih') { us = u32(b, body) || us; w = u32(b, body + 32) || w; h = u32(b, body + 36) || h; }
        else if (id === '00dc' && size) frames.push(b.subarray(body, body + size));
        else if (id === '01wb' && size) { audio.push(b.subarray(body, body + size)); alen += size; }
        o = body + size + (size & 1);
      }
    };
    walk(12, b.length);
    const pcm = new Float32Array(alen);
    let k = 0;
    for (const a of audio) for (let i = 0; i < a.length; i++) {
      const u = ~a[i] & 255, e = (u >> 4) & 7, x = ((((u & 15) << 3) + 132) << e) - 132;
      pcm[k++] = (u & 128 ? -x : x) / 32768;
    }
    return { frames, fps: 1e6 / us, w, h, pcm, arate };
  }

  const bitmap = j => createImageBitmap(new Blob([j], { type: 'image/jpeg' }));

  async function toMp4(src, progress) {
    /* WebCodecs exists only on secure pages: plain http://192.168.1.36 needs the same
       chrome://flags setting as voice control (ChatGPT #4021). */
    if (!window.VideoEncoder) throw Error(window.isSecureContext ? 'this browser has no WebCodecs (use Chrome or Edge)'
      : 'MP4 needs chrome://flags/#unsafely-treat-insecure-origin-as-secure with ' + location.origin + ' Enabled');
    const { Muxer, ArrayBufferTarget } = await import(MUXER);
    const vcfg = { codec: 'avc1.42001f', width: src.w, height: src.h, bitrate: 1500000, framerate: Math.max(1, src.fps) };
    if (!(await VideoEncoder.isConfigSupported(vcfg)).supported) throw Error('H.264 encoding not supported here');
    /* AAC first (plays everywhere, WhatsApp too); Opus only if AAC cannot be encoded here */
    const ok = async c => window.AudioEncoder && (await AudioEncoder.isConfigSupported(c).catch(() => ({}))).supported;
    let rate = 0, acfg = null, acodec = '';
    if (src.pcm.length) for (const [codec, mux, r, br] of [['mp4a.40.2', 'aac', 48000, 96000], ['mp4a.40.2', 'aac', 44100, 96000], ['opus', 'opus', 48000, 48000]]) {
      const c = { codec, sampleRate: r, numberOfChannels: 1, bitrate: br };
      if (await ok(c)) { acfg = c; acodec = mux; rate = r; break; }
    }
    const audio = !!acfg;
    const muxer = new Muxer({
      target: new ArrayBufferTarget(), fastStart: 'in-memory', firstTimestampBehavior: 'offset',
      video: { codec: 'avc', width: src.w, height: src.h, frameRate: Math.max(1, Math.round(src.fps)) },
      ...(audio ? { audio: { codec: acodec, numberOfChannels: 1, sampleRate: rate } } : {})
    });
    let failed = null;
    const venc = new VideoEncoder({ output: (c, m) => muxer.addVideoChunk(c, m), error: e => { failed = e; } });
    venc.configure(vcfg);
    const step = 1e6 / src.fps;
    for (let i = 0; i < src.frames.length; i++) {
      const bm = await bitmap(src.frames[i]);
      const f = new VideoFrame(bm, { timestamp: Math.round(i * step), duration: Math.round(step) });
      venc.encode(f, { keyFrame: i % 30 === 0 }); f.close(); bm.close();
      if (progress) progress(i + 1, src.frames.length);
      if (failed) throw failed;
    }
    await venc.flush();
    if (audio) {
      const aenc = new AudioEncoder({ output: (c, m) => muxer.addAudioChunk(c, m), error: e => { failed = e; } });
      aenc.configure(acfg);
      /* recording rate (16 kHz since 0.4.74, 8 kHz before) -> encoder rate, linear */
      const k = src.arate / rate, up = new Float32Array(Math.floor(src.pcm.length / k)), last = src.pcm.length - 1;
      for (let i = 0; i < up.length; i++) { const x = i * k, j = Math.floor(x), f = x - j; up[i] = src.pcm[j] * (1 - f) + src.pcm[Math.min(j + 1, last)] * f; }
      for (let o = 0; o < up.length; o += rate) {
        const part = up.subarray(o, Math.min(up.length, o + rate));
        const d = new AudioData({ format: 'f32', sampleRate: rate, numberOfFrames: part.length, numberOfChannels: 1, timestamp: Math.round(o * 1e6 / rate), data: part });
        aenc.encode(d); d.close();
      }
      await aenc.flush();
    }
    if (failed) throw failed;
    muxer.finalize();
    return new Blob([muxer.target.buffer], { type: 'video/mp4' });
  }

  async function toGif(src, progress) {
    const { GIFEncoder, quantize, applyPalette } = await import(GIFENC);
    const c = document.createElement('canvas'); c.width = src.w; c.height = src.h;
    const g = c.getContext('2d', { willReadFrequently: true }), gif = GIFEncoder();
    const delay = Math.round(1000 / src.fps);
    for (let i = 0; i < src.frames.length; i++) {
      const bm = await bitmap(src.frames[i]); g.drawImage(bm, 0, 0); bm.close();
      const { data } = g.getImageData(0, 0, src.w, src.h);
      const palette = quantize(data, 256), index = applyPalette(data, palette);
      gif.writeFrame(index, src.w, src.h, { palette, delay });
      if (progress) progress(i + 1, src.frames.length);
    }
    gif.finish();
    return new Blob([gif.bytes()], { type: 'image/gif' });
  }

  /* format: 'mp4' | 'gif'. Returns a Blob. */
  async function convert(aviBuffer, format, progress) {
    const src = parse(aviBuffer);
    if (!src.frames.length) throw Error('recording has no frames');
    return format === 'gif' ? toGif(src, progress) : toMp4(src, progress);
  }
  return { parse, convert };
})();
