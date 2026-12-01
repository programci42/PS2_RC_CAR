/* Robot panel extras served as /panel-ui.js (keeps the embedded page under its budget). */
(()=>{const st=document.createElement('style');st.textContent='.voice{display:flex;align-items:center;gap:10px;margin-top:8px}#voice{padding:10px 14px;border-radius:12px}#voice.on{background:#1e7e4a}#heard{font-size:12px;color:#a8b7ce}';document.head.appendChild(st)})();
(()=>{
/* ismail #3981 voice commands (Turkish, Chrome Web Speech API, free):
   "gel" forward and "git" back are held until "dur"; "sola dön"/"sağa dön" turn for 1 s.
   Safety: "dur" acts on partial results; a held move stops after 30 s without a new
   command, when the page is hidden, or when recognition ends. */
const tr=(en,tu)=>(window.ps2Language||'tr')==='tr'?tu:en,btn=document.querySelector('#voice'),heard=document.querySelector('#heard');
const SR=window.SpeechRecognition||window.webkitSpeechRecognition;let rec=null,on=false,guard=null;
function label(){btn.textContent=on?tr('🎤 Voice control on','🎤 Sesli komut açık'):tr('🎤 Voice control','🎤 Sesli komut');btn.classList.toggle('on',on);btn.setAttribute('aria-pressed',on)}
function say(t){heard.textContent=t}
function arm(){clearTimeout(guard);guard=setTimeout(()=>{window.ps2Drive.stop();say(tr('Stopped: 30 s without a command.','Durdu: 30 sn komut yok.'))},30000)}
function stop(){clearTimeout(guard);window.ps2Drive.stop()}
function deactivate(){if(!on)return;on=false;label();stop();try{rec.abort()}catch(e){}}
function act(text,final){const t=text.toLocaleLowerCase('tr').replace(/[.,!?]/g,' ').trim().replace(/\s+/g,' ');
 if(t.split(' ').includes('dur')){stop();say('⏹ '+tr('stop','dur'));return}
 if(!final)return;
 let ok=null;
 if(t==='sola dön'){clearTimeout(guard);ok=window.ps2Drive.pulse('left',1000)&&'⬅ '+tr('left 1 s','sola 1 sn')}
 else if(t==='sağa dön'||t==='saga don'){clearTimeout(guard);ok=window.ps2Drive.pulse('right',1000)&&'➡ '+tr('right 1 s','sağa 1 sn')}
 else if(t==='gel')ok=window.ps2Drive.hold('forward')&&(arm(),'⬆ '+tr('forward until "dur"','"dur" diyene kadar ileri'));
 else if(t==='git')ok=window.ps2Drive.hold('back')&&(arm(),'⬇ '+tr('back until "dur"','"dur" diyene kadar geri'));
 say(ok||('“'+text.trim()+'”'+(window.ps2Drive.ready()?'':' · '+tr('relay board not ready','röle kartı hazır değil'))))}
function start(){
 if(!SR){say(tr('This browser has no speech recognition. Use Chrome.','Bu tarayıcıda konuşma tanıma yok. Chrome kullanın.'));return}
 if(!window.isSecureContext){say(tr('Chrome allows the microphone only on secure pages. In chrome://flags enable "Insecure origins treated as secure" and add ','Chrome mikrofonu yalnız güvenli sayfada açar. chrome://flags içinde "Insecure origins treated as secure" seçeneğini açıp şunu ekleyin: ')+location.origin);return}
 (async()=>{
 /* ismail #4005: still "not-allowed" with the flag set. getUserMedia shows Chrome's own
    permission prompt and names the exact reason when it is refused. */
 if(navigator.mediaDevices&&navigator.mediaDevices.getUserMedia){try{const ms=await navigator.mediaDevices.getUserMedia({audio:true});ms.getTracks().forEach(t=>t.stop())}
  catch(err){say(tr('Microphone refused: ','Mikrofon reddedildi: ')+err.name+(err.name==='NotAllowedError'?tr(' — allow it in Site settings → Microphone; on Android also Settings → Apps → Chrome → Permissions → Microphone.',' — Site ayarları → Mikrofon → İzin ver; Android de ayrıca Ayarlar → Uygulamalar → Chrome → İzinler → Mikrofon.'):err.name==='NotFoundError'?tr(' — no microphone on this device.',' — bu cihazda mikrofon yok.'):''));return}}
 else{say(tr('This page cannot reach the microphone (chrome://flags setting not active).','Bu sayfa mikrofona erişemiyor (chrome://flags ayarı etkin değil).'));return}
 rec=new SR();rec.lang='tr-TR';rec.continuous=true;rec.interimResults=true;
 const listener=rec;
 rec.onresult=e=>{if(!on||rec!==listener||document.hidden)return;for(let i=e.resultIndex;i<e.results.length;i++){const r=e.results[i];act(r[0].transcript,r.isFinal)}};
 rec.onerror=e=>{if(!on||rec!==listener)return;
  /* ismail #3997: "not-allowed" = Chrome refused the microphone for this page */
  say(e.error==='not-allowed'||e.error==='service-not-allowed'?tr('Microphone blocked. In Chrome: lock/info icon left of the address → Site settings → Microphone → Allow, then reload. The chrome://flags setting for '+location.origin+' must be Enabled.','Mikrofon engellendi. Chrome da adres çubuğunun solundaki kilit/bilgi simgesi → Site ayarları → Mikrofon → İzin ver, sonra sayfayı yenileyin. chrome://flags ayarında '+location.origin+' Enabled olmalı.'):tr('Speech error: ','Konuşma hatası: ')+e.error);deactivate()};
 rec.onend=()=>{if(!on||rec!==listener)return;stop();try{listener.start()}catch(e){deactivate()}};
 try{rec.start();on=true;say(tr('Listening: gel, git, sola dön, sağa dön, dur','Dinliyorum: gel, git, sola dön, sağa dön, dur'))}catch(e){say(String(e))}label()})()}
btn.onclick=()=>{if(on){deactivate();say('')}else start()};
document.addEventListener('visibilitychange',()=>{if(document.hidden)deactivate()});
document.addEventListener('ps2-tab-change',deactivate);
label()})();
