/* File Explorer (ismail #4292): MC0 / MC1 / MASS tabs, back / forward / up / enter,
   folders as folder icons, files as a details table with Delete / Download / View.
   Uses the PS2 file API: /?dir= (JSON folder), /?del=, /?download=, /?view=. */
(()=>{'use strict';
const TR={title:'Dosya Gezgini',back:'Geri',fwd:'İleri',up:'Yukarı',enter:'Gir',refresh:'Yenile',folders:'Klasörler',files:'Dosyalar',name:'Dosya adı',size:'Boyut',act:'İşlem',del:'Sil',dl:'İndir',view:'Görüntüle',none:'Bu klasörde dosya yok.',nofold:'Alt klasör yok.',load:'Yükleniyor…',prot:'Korumalı dosya (sistem/açılış/çalışan ELF) silinemez.',ask:'Bu dosya kalıcı olarak silinsin mi?\n',deleted:'Silindi: ',err:'Açılamadı: ',hint:'Klasöre çift tıkla ya da seçip Gir\'e bas.',sel:'Seçili: ',items:' öğe',play:'Oynat',pause:'Duraklat',fs:'Tam ekran',close:'Kapat',noframe:'Videoda kare yok.'};
const EN={title:'File Explorer',back:'Back',fwd:'Forward',up:'Up',enter:'Enter',refresh:'Refresh',folders:'Folders',files:'Files',name:'File name',size:'Size',act:'Actions',del:'Delete',dl:'Download',view:'View',none:'No files in this folder.',nofold:'No subfolders.',load:'Loading…',prot:'Protected file (system/boot/running ELF) cannot be deleted.',ask:'Delete this file permanently?\n',deleted:'Deleted: ',err:'Cannot open: ',hint:'Double-click a folder, or select it and press Enter.',sel:'Selected: ',items:' items',play:'Play',pause:'Pause',fs:'Full screen',close:'Close',noframe:'No frames in this video.'};
const L=()=>(window.ps2Language==='en'?EN:TR);
const pane=document.querySelector('#explorer-pane');if(!pane)return;
const DEV=[['mc0','MC0'],['mc1','MC1'],['mass','MASS']];
const st={};for(const [d] of DEV)st[d]={path:d+':/',back:[],fwd:[],sel:null};
let dev='mc0',busy=false,gen=0;   /* gen: only the newest folder request may draw (ChatGPT #4296) */
const css=`#explorer-pane .xt{display:flex;gap:4px;border-bottom:2px solid #3e527a;margin:10px 0 0}
#explorer-pane .xt button{flex:none;min-width:90px;border-radius:10px 10px 0 0;border-bottom:0;padding:10px 18px}
#explorer-pane .xt button[aria-selected=true]{background:#17647e}
#explorer-pane .xb{display:flex;gap:6px;flex-wrap:wrap;align-items:center;margin:10px 0}
#explorer-pane .xb button{padding:8px 12px}#explorer-pane .xb button:disabled{opacity:.4;cursor:default}
#explorer-pane .xp{flex:1 1 200px;font:14px monospace;background:#0b1325;border:1px solid #3e527a;border-radius:9px;padding:9px;overflow-wrap:anywhere}
#explorer-pane h3{font-size:14px;margin:14px 0 6px;color:#9bc}
#explorer-pane .xf{display:grid;grid-template-columns:repeat(auto-fill,minmax(96px,1fr));gap:6px}
#explorer-pane .xf button{display:flex;flex-direction:column;align-items:center;gap:4px;background:transparent;border:1px solid transparent;padding:8px 4px;font-size:12px;overflow-wrap:anywhere}
#explorer-pane .xf button:hover{background:#1b2a46}#explorer-pane .xf button[aria-pressed=true]{background:#17476e;border-color:#4aa3df}
#explorer-pane table{width:100%;border-collapse:collapse;font-size:14px}
#explorer-pane th,#explorer-pane td{text-align:left;padding:7px 8px;border-bottom:1px solid #2a3856;vertical-align:middle}
#explorer-pane th{background:#16213a;color:#9bc;font-weight:600}#explorer-pane td.s{white-space:nowrap;text-align:right}
#explorer-pane td.a{min-width:120px}#explorer-pane .xw{overflow-x:auto}
@media(max-width:600px){#explorer-pane td,#explorer-pane th{padding:6px 4px;font-size:13px}#explorer-pane td.a button{padding:6px 8px}#explorer-pane .xt button{min-width:0;flex:1}}#explorer-pane td.a button{padding:6px 10px;margin:2px;font-size:13px;border:0}
#explorer-pane .del{background:#b03a2e}#explorer-pane .dl{background:#1e8449}#explorer-pane .vw{background:#2471a3}
#explorer-pane td.a button:disabled{opacity:.35;cursor:not-allowed}#explorer-pane .xm{min-height:1.4em;color:#9bc}`;
const FOLDER='<svg width="44" height="36" viewBox="0 0 44 36" aria-hidden="true"><path d="M2 6a3 3 0 0 1 3-3h11l4 4h19a3 3 0 0 1 3 3v21a3 3 0 0 1-3 3H5a3 3 0 0 1-3-3z" fill="#e8b33a"/><path d="M2 12h40v19a3 3 0 0 1-3 3H5a3 3 0 0 1-3-3z" fill="#f6cd5b"/></svg>';
const FILE='<svg width="14" height="17" viewBox="0 0 14 17" aria-hidden="true" style="vertical-align:-3px;margin-right:6px"><path d="M1 1h8l4 4v11H1z" fill="#cfd8e6"/><path d="M9 1v4h4" fill="#8fa3bf"/></svg>';
const el=(t,a={},...k)=>{const e=document.createElement(t);for(const [n,v] of Object.entries(a)){if(n==='on')for(const [ev,f] of Object.entries(v))e.addEventListener(ev,f);else if(n==='html')e.innerHTML=v;else if(v!==false&&v!=null)e.setAttribute(n,v===true?'':v)}for(const c of k)e.append(c);return e};
const size=n=>n<1024?n+' B':n<1048576?(n/1024).toFixed(1)+' KB':(n/1048576).toFixed(2)+' MB';
const join=(p,n)=>p+(p.endsWith('/')?'':'/')+n;
const parent=p=>{const r=p.indexOf(':/')+2;if(p.length<=r)return null;const i=p.lastIndexOf('/');return i<r?p.slice(0,r):p.slice(0,i)};
const q=p=>encodeURIComponent(p);
let tabs,bBack,bFwd,bUp,bEnter,bRef,pathBox,foldBox,fileBody,msg,foldHead,fileHead,table;
function build(){const t=L();pane.replaceChildren();
 pane.append(el('style',{},css),el('h2',{},t.title));
 tabs=el('div',{class:'xt',role:'tablist'});for(const [d,label] of DEV)tabs.append(el('button',{type:'button',role:'tab','data-dev':d,'aria-selected':String(d===dev),on:{click:()=>{if(d===dev)return;dev=d;load(st[d].path)}}},label));
 bBack=el('button',{type:'button',on:{click:()=>nav(-1)}},'← '+t.back);bFwd=el('button',{type:'button',on:{click:()=>nav(1)}},t.fwd+' →');
 bUp=el('button',{type:'button',on:{click:()=>{const p=parent(st[dev].path);if(p)go(p)}}},'↑ '+t.up);
 bEnter=el('button',{type:'button',on:{click:()=>{const s=st[dev].sel;if(s)go(join(st[dev].path,s))}}},'↵ '+t.enter);
 bRef=el('button',{type:'button',on:{click:()=>load(st[dev].path)}},'⟳ '+t.refresh);
 pathBox=el('div',{class:'xp','aria-live':'polite'});
 foldHead=el('h3',{},t.folders);foldBox=el('div',{class:'xf'});
 fileHead=el('h3',{},t.files);fileBody=el('tbody');
 table=el('table',{},el('thead',{},el('tr',{},el('th',{},t.name),el('th',{style:'text-align:right'},t.size),el('th',{},t.act))),fileBody);
 msg=el('p',{class:'xm',role:'status'},t.hint);
 pane.append(tabs,el('div',{class:'xb'},bBack,bFwd,bUp,bEnter,bRef,pathBox),foldHead,foldBox,fileHead,el('div',{class:'xw'},table),msg)}
function go(p){if(busy)return;const s=st[dev];if(p===s.path)return load(p);s.back.push(s.path);s.fwd=[];load(p)}
function nav(d){if(busy)return;const s=st[dev],from=d<0?s.back:s.fwd,to=d<0?s.fwd:s.back;if(!from.length)return;to.push(s.path);load(from.pop())}
function buttons(){const s=st[dev];bBack.disabled=busy||!s.back.length;bFwd.disabled=busy||!s.fwd.length;bUp.disabled=busy||!parent(s.path);bEnter.disabled=busy||!s.sel;bRef.disabled=busy;
 for(const b of tabs.children)b.setAttribute('aria-selected',String(b.dataset.dev===dev))}
async function load(p){const t=L(),s=st[dev],my=++gen;busy=true;s.sel=null;buttons();msg.textContent=t.load;pathBox.textContent=p;
 try{const r=await fetch('/?dir='+q(p),{cache:'no-store'}),body=await r.text();if(!r.ok)throw Error(body||String(r.status));
  const j=JSON.parse(body);if(my!==gen)return;s.path=j.path;render(j)}
 catch(e){if(my!==gen)return;s.path=p;foldBox.replaceChildren(el('span',{},'—'));fileBody.replaceChildren();msg.textContent=t.err+p+' — '+e.message}
 finally{if(my===gen){busy=false;buttons()}}}
function render(j){const t=L(),s=st[dev];pathBox.textContent=j.path;
 const dirs=j.entries.filter(e=>e.d).sort((a,b)=>a.n.localeCompare(b.n)),files=j.entries.filter(e=>!e.d).sort((a,b)=>a.n.localeCompare(b.n));
 foldBox.replaceChildren();if(!dirs.length)foldBox.append(el('span',{style:'color:#789;font-size:13px'},t.nofold));
 for(const d of dirs){const b=el('button',{type:'button','aria-pressed':'false',title:d.n,html:FOLDER});b.append(el('span',{},d.n));
  b.addEventListener('click',()=>{if(busy)return;s.sel=d.n;for(const x of foldBox.children)x.setAttribute('aria-pressed',String(x===b));msg.textContent=t.sel+d.n;buttons()});
  b.addEventListener('dblclick',()=>go(join(s.path,d.n)));b.addEventListener('keydown',e=>{if(e.key==='Enter'){e.preventDefault();go(join(s.path,d.n))}});foldBox.append(b)}
 fileBody.replaceChildren();if(!files.length)fileBody.append(el('tr',{},el('td',{colspan:'3',style:'color:#789'},t.none)));
 for(const f of files){const full=join(j.path,f.n),name=el('td',{html:FILE});name.append(f.n);
  const del=el('button',{type:'button',class:'del',disabled:!!f.p,title:f.p?t.prot:t.del,on:{click:()=>remove(full,f.n)}},t.del);
  const dl=el('button',{type:'button',class:'dl',on:{click:()=>{const a=el('a',{href:'/?download='+q(full),download:f.n});document.body.append(a);a.click();a.remove()}}},t.dl);
  const vw=el('button',{type:'button',class:'vw',on:{click:()=>/\.avi$/i.test(f.n)?player(full,f.n):window.open('/?view='+q(full),'_blank','noopener')}},t.view);
  fileBody.append(el('tr',{},name,el('td',{class:'s'},size(f.s)),el('td',{class:'a'},del,dl,vw)))}
 msg.textContent=dirs.length+files.length+t.items+(dirs.length?' · '+t.hint:'')}
async function remove(full,n){const t=L();if(busy||!confirm(t.ask+full))return;busy=true;buttons();
 try{const r=await fetch('/?del='+q(full),{cache:'no-store'}),body=await r.text();if(!r.ok)throw Error(body||String(r.status));busy=false;await load(st[dev].path);msg.textContent=t.deleted+n}
 catch(e){busy=false;buttons();msg.textContent=n+': '+e.message}}
/* ismail #4629: AVI player in a window-style modal. The PS2 writes Motion-JPEG AVI (+ optional
   16 kHz mu-law sound); browsers cannot play AVI, so the file is parsed here: each '00dc'
   chunk is a JPEG shown in an <img>, '01wb' sound plays through Web Audio. */
const PCSS=`.avw{position:fixed;inset:0;background:#000a;z-index:9999;display:flex;align-items:center;justify-content:center;padding:8px}
.avw .w{width:min(680px,100%);background:#f3f3f3;border:1px solid #777;border-radius:8px;box-shadow:0 12px 40px #000c;color:#111;overflow:hidden;display:flex;flex-direction:column;font:13px 'Segoe UI',sans-serif}
.avw .tb{display:flex;align-items:center;background:linear-gradient(#fff,#e2e2e2);border-bottom:1px solid #bbb;height:34px;padding-left:10px}
.avw .tb span{flex:1;overflow:hidden;white-space:nowrap;text-overflow:ellipsis}
.avw button{font:inherit;color:#111;cursor:pointer}
.avw .tb button{width:46px;height:34px;border:0;border-radius:0;background:transparent;font-size:16px;padding:0;margin:0}
.avw .tb button:hover{background:#d6d6d6}.avw .tb .x:hover{background:#e81123;color:#fff}
.avw .sc{background:#000;aspect-ratio:4/3;position:relative;display:flex;align-items:center;justify-content:center}
.avw .sc img{width:100%;height:100%;object-fit:contain}.avw .sc p{position:absolute;color:#ddd;margin:0}
.avw .cb{display:flex;gap:8px;align-items:center;padding:8px 10px}
.avw .cb button{border:1px solid #aaa;background:#fff;border-radius:4px;padding:5px 10px;margin:0}.avw .cb button:hover{background:#e5f1fb}
.avw .cb button:disabled{opacity:.5}.avw .cb input{flex:1;min-width:60px}.avw .cb .tm{white-space:nowrap;font-variant-numeric:tabular-nums}
.avw .w:fullscreen{width:100vw;height:100vh;border-radius:0}.avw .w:fullscreen .sc{flex:1;aspect-ratio:auto}`;
function parseAvi(buf){const d=new DataView(buf),u=new Uint8Array(buf),s4=o=>String.fromCharCode(u[o],u[o+1],u[o+2],u[o+3]);
 if(u.length<12||s4(0)!=='RIFF'||s4(8)!=='AVI ')throw Error('not an AVI file');
 const v={us:0,rate:16000,frames:[],audio:[]};let type='';
 const walk=(o,end)=>{while(o+8<=end){const id=s4(o),n=d.getUint32(o+4,true);
   if(id==='LIST')walk(o+12,Math.min(end,o+8+n));
   else if(id==='avih')v.us=d.getUint32(o+8,true);
   else if(id==='strh')type=s4(o+8);
   else if(id==='strf'&&type==='auds')v.rate=d.getUint32(o+12,true)||16000;
   else if(/^\d\dd[cb]$/.test(id))v.frames.push(new Blob([u.subarray(o+8,o+8+n)],{type:'image/jpeg'}));
   else if(/^\d\dwb$/.test(id))v.audio.push(u.subarray(o+8,o+8+n));
   o+=8+n+(n&1)}};
 walk(12,Math.min(u.length,8+d.getUint32(4,true)));if(!v.us)v.us=400000;return v}
function muLaw(chunks,ctx,rate){let n=0;for(const c of chunks)n+=c.length;if(!n)return null;
 const b=ctx.createBuffer(1,n,rate),o=b.getChannelData(0);let i=0;
 for(const c of chunks)for(let x of c){x=~x&255;const t=(((x&15)<<3)+132)<<((x&112)>>4);o[i++]=((x&128)?132-t:t-132)/32768}return b}
let openPlayer=null;
function player(full,name){if(openPlayer)return;const t=L(),back=document.activeElement,ac=window.AbortController?new AbortController():null;let v=null,urls=[],pos=0,playing=false,t0=0,timer=0,ctx=null,abuf=null,src=null;
 const img=el('img',{alt:''}),note=el('p',{},t.load),title=el('span',{},name);
 const bPlay=el('button',{type:'button',disabled:true},'▶ '+t.play),seek=el('input',{type:'range',min:'0',max:'0',value:'0',disabled:true}),tm=el('span',{class:'tm'},'0:00 / 0:00');
 const bDl=el('button',{type:'button',on:{click:()=>{const a=el('a',{href:'/?download='+q(full),download:name});document.body.append(a);a.click();a.remove()}}},'⬇ '+t.dl);
 const win=el('div',{class:'w',role:'dialog','aria-modal':'true','aria-label':name});
 const bFs=el('button',{type:'button',title:t.fs,on:{click:()=>{if(document.fullscreenElement)document.exitFullscreen();else if(win.requestFullscreen)win.requestFullscreen().catch(()=>{})}}},'⛶');
 const bX=el('button',{type:'button',class:'x',title:t.close,on:{click:()=>close()}},'✕');
 win.append(el('div',{class:'tb'},title,bFs,bX),el('div',{class:'sc'},img,note),el('div',{class:'cb'},bPlay,seek,tm,bDl));
 const ov=el('div',{class:'avw',on:{click:e=>{if(e.target===ov)close()}}},el('style',{},PCSS),win);
 const key=e=>{if(e.key==='Escape'&&!document.fullscreenElement)close();else if(e.key===' '&&v){e.preventDefault();toggle()}};
 document.addEventListener('keydown',key);document.body.append(ov);openPlayer=ov;bX.focus();
 const ms=()=>v.us/1000,fmt=x=>{x=Math.floor(x/1000);return Math.floor(x/60)+':'+String(x%60).padStart(2,'0')};
 function show(i){pos=Math.max(0,Math.min(v.frames.length-1,i));img.src=urls[pos];seek.value=pos;tm.textContent=fmt(pos*ms())+' / '+fmt(v.frames.length*ms())}
 function stopAudio(){if(src){try{src.stop()}catch(e){}src=null}}
 function pause(){playing=false;clearTimeout(timer);stopAudio();bPlay.textContent='▶ '+t.play}
 function tick(){const i=Math.floor((performance.now()-t0)/ms());if(i>=v.frames.length){show(v.frames.length-1);pause();return}if(i!==pos)show(i);timer=setTimeout(tick,Math.min(50,ms()/2))}
 function play(){if(pos>=v.frames.length-1)pos=0;playing=true;bPlay.textContent='❚❚ '+t.pause;t0=performance.now()-pos*ms();show(pos);
  if(abuf){try{if(ctx.state==='suspended')ctx.resume();src=ctx.createBufferSource();src.buffer=abuf;src.connect(ctx.destination);src.start(0,Math.min(abuf.duration,pos*ms()/1000))}catch(e){}}tick()}
 function toggle(){playing?pause():play()}
 bPlay.addEventListener('click',toggle);
 seek.addEventListener('input',()=>{const was=playing;pause();show(+seek.value);if(was)play()});
 function close(){if(!ov.isConnected)return;if(ac)ac.abort();if(v)pause();document.removeEventListener('keydown',key);openPlayer=null;if(document.fullscreenElement)document.exitFullscreen().catch(()=>{});for(const x of urls)URL.revokeObjectURL(x);if(ctx)ctx.close().catch(()=>{});ov.remove();if(back&&back.focus)back.focus()}
 fetch('/?download='+q(full),{cache:'no-store',signal:ac?ac.signal:undefined}).then(r=>{if(!r.ok)return r.text().then(b=>{throw Error(b||String(r.status))});return r.arrayBuffer()}).then(buf=>{
  if(!ov.isConnected)return;v=parseAvi(buf);if(!v.frames.length)throw Error(t.noframe);
  urls=v.frames.map(b=>URL.createObjectURL(b));
  if(v.audio.length&&window.AudioContext){ctx=new AudioContext();abuf=muLaw(v.audio,ctx,v.rate)}
  note.remove();seek.max=String(v.frames.length-1);seek.disabled=false;bPlay.disabled=false;show(0);play()
 }).catch(e=>{if(!ov.isConnected||(e&&e.name==='AbortError'))return;note.textContent=t.err+name+' — '+e.message})}
build();buttons();
document.addEventListener('click',e=>{const b=e.target.closest('[data-tab]');if(b&&b.dataset.tab==='explorer'&&!pane.dataset.loaded){pane.dataset.loaded='1';load(st[dev].path)}});
})();
