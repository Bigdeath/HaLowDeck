"use strict";
let token="",passwordMode=false;
const sessionKey="halowdeck.session";
function rememberToken(){if(passwordMode&&token){try{sessionStorage.setItem(sessionKey,token);}catch(e){}}}
function forgetToken(){try{sessionStorage.removeItem(sessionKey);}catch(e){}}
function readToken(){try{return sessionStorage.getItem(sessionKey)||"";}catch(e){return "";}}
const $=id=>document.getElementById(id);
function updateSummary(c){
  const n=$("summary-slots");
  if(n&&c&&Array.isArray(c.slots))n.textContent=c.slots.filter(s=>s.enabled).length+" / "+c.slots.length;
}
const panelNames=["camera-section","mqtt-section","native-section","ota-section","maintenance-section","password-section"];
function selectPanel(requested){
  if(!$("control-tabs"))return;
  const allowed=passwordMode?panelNames:["camera-section"];
  const selected=allowed.includes(requested)?requested:allowed[0];
  for(const name of panelNames)$(name).hidden=name!==selected;
  for(const button of $("control-tabs").querySelectorAll("button[data-panel]")){
    button.hidden=!allowed.includes(button.dataset.panel);
    if(button.dataset.panel===selected)button.setAttribute("aria-current","page");
    else button.removeAttribute("aria-current");
  }
  try{sessionStorage.setItem("halowdeck.panel",selected);}catch(e){}
}
function rememberedPanel(){try{return sessionStorage.getItem("halowdeck.panel")||"camera-section";}catch(e){return "camera-section";}}
if($("control-tabs"))$("control-tabs").addEventListener("click",ev=>{
  const button=ev.target.closest("button[data-panel]");if(button)selectPanel(button.dataset.panel);
});
if($("theme-toggle")){
  const root=document.documentElement;
  let theme="dark";try{theme=localStorage.getItem("halowdeck.theme")==="light"?"light":"dark";}catch(e){}
  function showTheme(){root.dataset.theme=theme;$("theme-toggle").textContent=theme==="dark"?"☀ Hell":"☾ Dunkel";}
  $("theme-toggle").onclick=()=>{theme=theme==="dark"?"light":"dark";try{localStorage.setItem("halowdeck.theme",theme);}catch(e){}showTheme();};
  showTheme();
}
function msg(s,bad=false){const login=$("login"),notice=$("login-notice"),status=$("status");if(login&&!login.hidden&&notice){notice.textContent=s;notice.hidden=!s;notice.classList.toggle("error",bad);status.textContent="";}else{if(notice){notice.hidden=true;notice.textContent="";}status.textContent=s;status.classList.toggle("error",bad);}}
async function call(path,body,contentType="text/plain; charset=UTF-8"){let r=await fetch(path,{method:body===undefined?"GET":"POST",headers:{"Authorization":"Bearer "+token,...(body===undefined?{}:{"Content-Type":contentType})},cache:"no-store",...(body===undefined?{}:{body})});if(!r.ok){const e=Error(r.status===401?"Anmeldung fehlgeschlagen oder abgelaufen":r.status===429?"Zu viele Versuche. Bitte 30 Sekunden warten.":r.status===400?"Eingabe nicht zulässig":"Speichern fehlgeschlagen");e.status=r.status;if(r.status===401&&token&&path!=="/api/login"&&$("login").hidden){loggedOut("Sitzung abgelaufen. Bitte erneut anmelden.",true);window.scrollTo(0,0);}throw e;}return r.json();}
function node(tag,text){let x=document.createElement(tag);if(text!==undefined)x.textContent=text;return x;}
function field(form,label,value,type="text"){let l=node("label",label),i=document.createElement("input");i.type=type;if(type==="checkbox")i.checked=Boolean(value);else{i.value=value;i.maxLength=255;}l.append(i);form.append(l);return i;}
function saveControl(form,path,body){
  let group=node("div"),button=node("button","Speichern"),notice=node("span");
  group.className="save-row";notice.className="save-status";
  notice.setAttribute("role","status");group.append(button,notice);form.append(group);
  let pending=false,savedBody=body();
  function show(text,bad=false){notice.textContent=text;notice.classList.toggle("error",bad);}
  form.addEventListener("input",()=>{if(!pending)show(body()===savedBody?"":"Ungespeichert");});
  form.onsubmit=async ev=>{
    ev.preventDefault();if(pending)return;
    const submitted=body();pending=true;button.disabled=true;show("Speichert …");
    try{
      const updated=await call(path,submitted);
      updateSummary(updated);if(typeof form.onConfigSaved==="function")form.onConfigSaved(updated);savedBody=submitted;
      show(body()===savedBody?"✓ Gespeichert":"Gespeichert; weitere Änderungen offen");
    }catch(e){show(e.message,true);}
    finally{pending=false;button.disabled=false;}
  };
}
function render(c){
  updateSummary(c);
  $("slots").replaceChildren();
  c.slots.forEach(s=>{
    let f=node("form");f.className="slot mobile-collapsed";
    const title=node("h3"),titleText=node("span","Platz "+s.slot+" · "+s.name),toggle=node("button","Bearbeiten");
    toggle.type="button";toggle.className="slot-disclosure secondary";toggle.setAttribute("aria-expanded","false");
    let opened=false;toggle.onclick=()=>{opened=!opened;f.classList.toggle("mobile-collapsed",!opened);toggle.setAttribute("aria-expanded",String(opened));toggle.textContent=opened?"Schließen":"Bearbeiten";};
    title.append(titleText,toggle);f.append(title);
    let name=field(f,"Kameraname",s.name),pair=node("div");
    const full=node("div"),multi=node("div");full.className=multi.className="slot-mode";
    full.append(node("h4","▣ Vollbild – eine Kamera"),node("p","Einzelansicht auf dem 854 × 480-Pixel-Monitor. Hier die tatsächliche Auflösung des RTSP-Streams eintragen, nicht die Bildschirmauflösung. Beispiel: 640x360. Mehr Pixel kosten Leistung und bringen auf diesem Display nur wenig."));
    multi.append(node("h4","▦ Mehrfachansicht – 640 × 360 px"),node("p","Gemeinsame Ansicht mit bis zu vier Kameras. Ein Bildbereich ist etwa 427 × 240 Displaypixel groß. Der Zusatzstream muss H.264 mit 640 × 360 Quellpixeln liefern; 10 Bilder/s und niedrige Bitrate empfohlen."));
    let url=field(full,"RTSP-Adresse · Vollbild",s.url),res=field(full,"Tatsächliche Quellauflösung · Breite x Höhe (px)",s.resolution),split=field(multi,"RTSP-Adresse · Mehrfachansicht",s.split_url);
    f.append(full,multi);
    pair.className="pair";let enabled=field(pair,"Aktiv",s.enabled,"checkbox"),audio=field(pair,"Ton übertragen",s.audio,"checkbox");f.append(pair);
    f.onConfigSaved=current=>{const actual=current?.slots?.find(x=>x.slot===s.slot);if(actual)titleText.textContent="Platz "+s.slot+" · "+actual.name;};
    saveControl(f,"/api/slot",()=>[s.slot,name.value,url.value,split.value,res.value,audio.checked?"ON":"OFF",enabled.checked?"ON":"OFF"].join("\n"));
    $("slots").append(f);
  });
}
async function refresh(){render(await call("/api/config"));}
function loggedOut(s="Abgemeldet",bad=false){
  token="";forgetToken();if($("github-global"))$("github-global").hidden=true;if($("brand-version"))$("brand-version").hidden=true;$("content").hidden=true;$("login").hidden=false;$("slots").replaceChildren();msg(s,bad);
}
async function showLoggedIn(){await refresh();if(passwordMode)await refreshServices();$("login").hidden=true;$("content").hidden=false;selectPanel(rememberedPanel());msg("Verbunden");if(passwordMode&&githubOptedIn())void checkGithubRelease();}
async function authMode(){
 try{const r=await fetch("/api/auth-mode",{cache:"no-store"});if(!r.ok)throw Error();passwordMode=Boolean((await r.json()).password);$("auth-label").textContent=passwordMode?"Passwort":"Wartungsschlüssel";selectPanel(rememberedPanel());
 if(passwordMode&&(token=readToken())){try{await showLoggedIn();}catch(e){token="";if(e.status===401){forgetToken();msg("Sitzung abgelaufen. Bitte erneut anmelden.",true);}else msg("Verbindung nicht verfügbar. Seite erneut laden.",true);}}
 }catch(e){msg("Verbindung nicht verfügbar",true);}
}
$("auth").onsubmit=async ev=>{
 ev.preventDefault();let entered=$("token").value;$("token").value="";token="";forgetToken();
 try{if(passwordMode){let r=await call("/api/login",entered);token=r.token;rememberToken();}else token=entered.trim();
 entered="";await showLoggedIn();
 }catch(e){entered="";token="";forgetToken();msg(e.message,true);}
};
$("logout").onclick=async()=>{if(passwordMode){try{await call("/api/logout","1");}catch(e){}}loggedOut();};
function localNotice(id,text,bad=false){let n=$(id);n.textContent=text;n.classList.toggle("error",bad);}
async function refreshMqtt(){
  let c=await call("/api/mqtt");
  $("mqtt-ip").value=c.ip||"";$("mqtt-port").value=c.port||"1883";$("mqtt-id").value=c.id||"halowdeck";$("mqtt-user").value=c.username||"";$("mqtt-password").value="";if($("mqtt-display-name"))$("mqtt-display-name").value=c.display_name||"HaLowDeck";
  localNotice("mqtt-status",c.configured?"Konfiguriert":"Deaktiviert");
}
async function refreshOta(){
  const c=await call("/api/ota");const kv=Object.fromEntries((c.state||"").trim().split(/\s+/).filter(x=>x.includes("=")).map(x=>x.split("=")));
  const internal=c.storage==="internal";let s=internal?(c.available?"Interner Speicher bereit. Freier Platz: "+Math.floor(c.free_bytes/1024)+" KiB. Reserve: "+Math.ceil(c.reserve_bytes/1024)+" KiB.":"Interner Speicher oder Prüfschlüssel nicht verfügbar."):(c.available?"SD-Karte erkannt.":"Keine beschreibbare SD-Karte oder kein vertrauenswürdiger Updateschlüssel.");
  const testing=Boolean(kv.pending&&kv.pending!=="0"&&kv.attempted==="1");
  runningProductVersion=c.product_version||"";
  const expected=testing?Number(kv.pending_version):Number(kv.version);
  const known=Number.isInteger(c.running_build)&&c.running_build>=1;
  const mismatch=known&&expected>0&&expected!==c.running_build;
  const build=known?c.running_build:expected;
  const label=c.product_version?(c.product_version+" · Build "+build):String(build||kv.version||"");
  if(kv.version)s+=mismatch?" Gespeicherter Build: "+kv.version+"; ausgeführt: "+label+".":testing?" Aktuell übernommen: Build "+kv.version+".":" Aktive Version: "+label+".";
  if(kv.pending&&kv.pending!=="0")s+=" Testversion "+(testing?label:"Build "+kv.pending_version)+" wartet auf Bestätigung.";
  $("ota-state").textContent=s;
  renderOtaGlobal(kv,testing,label,mismatch);
  if($("brand-version")&&kv.version){
    $("brand-version").hidden=false;$("brand-version").textContent=testing?"Test · "+label:"Version "+label;
    otaOverview={available:c.available,testing,label};renderUpdateOverview();
  }
  $("ota-form").hidden=!c.available||Boolean(kv.pending&&kv.pending!=="0");
  $("ota-commit").hidden=!(kv.pending&&kv.pending!=="0"&&kv.attempted==="1")||mismatch;
  $("ota-rollback").hidden=Boolean(kv.pending&&kv.pending!=="0")||!kv.active||kv.active==="0";
}
async function refreshServices(){try{await Promise.all([refreshMqtt(),refreshOta(),refreshNative(),refreshMaintenance()]);}catch(e){msg(e.message,true);}}
let otaRestarting=false;
let otaTrialActive=false,otaPollBusy=false;
function renderOtaGlobal(kv,testing,label,mismatch=false){
 otaTrialActive=testing||mismatch;
 const panel=$("ota-global");if(!panel)return;
 const failed=!testing&&Number(kv.floor)>Number(kv.version)&&(!kv.pending||kv.pending==="0");
 panel.hidden=!(testing||failed||mismatch);
 $("ota-global-title").textContent=mismatch?"Gespeicherter und ausgeführter Build unterscheiden sich":testing?"Testversion "+label+" wartet auf Übernahme":failed?"Aktive Version "+label+" · neuere Version nicht aktiv":"";
 $("ota-global-message").textContent=mismatch?"Aktuell ausgeführt: "+label+". Der gespeicherte Stand ist noch nicht geladen. HaLowDeck prüft die interne Version weiter.":testing?"Prüfe Bild, Ton und Originalkamera. Bestätige innerhalb von etwa 10 Minuten ab Teststart, sonst wird die vorherige Version wiederhergestellt.":failed?"Eine neuere Version wurde nicht übernommen oder zurückgesetzt. Weitere Informationen unter Updates.":"";
 $("ota-global-commit").hidden=!testing||mismatch;
}
async function commitOta(){
 if(!confirm("Bild, Ton und Originalkamera erfolgreich geprüft?"))return;
 const buttons=[$("ota-commit"),$("ota-global-commit")].filter(Boolean);buttons.forEach(b=>b.disabled=true);
 try{await call("/api/ota/commit","CONFIRM");await refreshOta();localNotice("ota-status","✓ Version übernommen.");}
 catch(e){localNotice("ota-status",e.message,true);if($("ota-global-message"))$("ota-global-message").textContent="Übernahme nicht bestätigt. Bitte Status erneut prüfen: "+e.message;}
 finally{buttons.forEach(b=>b.disabled=false);}
}
if($("ota-global-commit"))$("ota-global-commit").onclick=commitOta;
if($("ota-global-details"))$("ota-global-details").onclick=()=>selectPanel("ota-section");
if($("ota-global"))setInterval(async()=>{
 if(!token||!passwordMode||!otaTrialActive||otaRestarting||otaPollBusy)return;
 otaPollBusy=true;try{await refreshOta();}
 catch(e){$("ota-global-message").textContent="Status nicht erreichbar. Bitte Seite neu laden und Versionsstand prüfen.";}
 finally{otaPollBusy=false;}
},5000);
const pause=ms=>new Promise(resolve=>setTimeout(resolve,ms));
async function waitForOtaRestart({wait=pause,request=fetch,reload=()=>window.location.reload(),now=()=>Date.now(),limit=90000}={}){
  const begin=now(),oldToken=token,notice=$("ota-reconnect");
  notice.hidden=false;
  notice.classList.toggle("error",false);
  for(const id of ["ota-upload","ota-apply","ota-commit","ota-rollback"])$(id).disabled=true;
  notice.textContent="Erweiterung startet neu. Warte auf Verbindung …";
  while(now()-begin<limit){
    await wait(1500);
    const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),2500);
    try{
      // A new server process invalidates the old RAM session. A 200 response
      // from the original process is not enough; never resend an OTA action.
      const r=await request("/api/ota",{headers:{"Authorization":"Bearer "+oldToken},cache:"no-store",signal:controller.signal});
      if(r.status===401){
        notice.textContent="Wieder verbunden. Lade Oberfläche neu …";
        token="";try{sessionStorage.setItem("halowdeck.panel","ota-section");}catch(e){}
        reload();
        return true;
      }
    }catch(e){/* expected while the extension restarts */}
    finally{clearTimeout(timer);}
    notice.textContent="Warte auf Verbindung … "+Math.floor((now()-begin)/1000)+" s";
  }
  notice.textContent="Keine neue Verbindung innerhalb von 90 Sekunden. Bitte Seite neu laden und Versionsstatus prüfen. Das Update wurde nicht erneut ausgelöst.";
  notice.classList.toggle("error",true);
  $("ota-reload").hidden=false;
  return false;
}
async function requestOtaRestart(path,question){
  if(otaRestarting||!confirm(question+" Ungespeicherte Eingaben gehen beim Neustart verloren."))return;
  otaRestarting=true;
  $("ota-reconnect").hidden=false;localNotice("ota-reconnect","Update wird geprüft und vorbereitet …");
  for(const id of ["ota-upload","ota-apply","ota-commit","ota-rollback"])$(id).disabled=true;
  try{
    await call(path,"CONFIRM");
  }catch(e){
    // A definite HTTP error is not an accepted update. Network failure could
    // mean the restart has already disconnected this page: only check status.
    if(!(e instanceof TypeError)){localNotice("ota-reconnect",e.message,true);$("ota-reconnect").hidden=false;otaRestarting=false;for(const id of ["ota-upload","ota-apply","ota-commit","ota-rollback"])$(id).disabled=false;return;}
  }
  $("ota-apply").hidden=true;
  await waitForOtaRestart();
}
if($("mqtt-name-form"))$("mqtt-name-form").onsubmit=async ev=>{ev.preventDefault();try{const name=$("mqtt-display-name").value.trim();const r=await call("/api/mqtt-name",name);$("mqtt-display-name").value=r.display_name;localNotice("mqtt-name-status","✓ Gerätestammdaten aktualisiert.");}catch(e){localNotice("mqtt-name-status",e.message,true);}};
if($("mqtt-form")){
  $("mqtt-form").onsubmit=async ev=>{ev.preventDefault();try{
    await call("/api/mqtt",[$("mqtt-ip").value,$("mqtt-port").value,$("mqtt-id").value,$("mqtt-user").value,$("mqtt-password").value].join("\n"));
    $("mqtt-password").value="";localNotice("mqtt-status","✓ Gespeichert");
  }catch(e){localNotice("mqtt-status",e.message,true);}};
  $("mqtt-disable").onclick=async()=>{try{await call("/api/mqtt","OFF");await refreshMqtt();}catch(e){localNotice("mqtt-status",e.message,true);}};
  $("ota-form").onsubmit=async ev=>{ev.preventDefault();let f=$("ota-file").files[0];if(!f||f.size>128*1024){localNotice("ota-status","Datei zu groß.",true);return;}
    $("ota-upload").disabled=true;
    try{let r=await call("/api/ota/upload",f,"application/octet-stream");localNotice("ota-status","✓ Signatur geprüft. Version "+r.version+" bereit.");$("ota-apply").hidden=false;}catch(e){localNotice("ota-status",e.message,true);}finally{$("ota-upload").disabled=false;}
  };
  $("ota-apply").onclick=()=>requestOtaRestart("/api/ota/apply","Signiertes Update aktivieren? Nur die Erweiterung wird neu gestartet.");
  $("ota-commit").onclick=commitOta;
  $("ota-rollback").onclick=()=>requestOtaRestart("/api/ota/rollback","Vorherige Erweiterungsversion wiederherstellen?");
  $("ota-reload").onclick=()=>window.location.reload();
}
if($("password-form")){
  $("password-form").onsubmit=async ev=>{
    ev.preventDefault();const old=$("current-password"),next=$("new-password"),notice=$("password-status");
    try{await call("/api/password",old.value+"\n"+next.value);old.value=next.value="";loggedOut("Passwort geändert. Bitte neu anmelden.");}catch(e){notice.textContent=e.message;notice.classList.add("error");old.value=next.value="";}
  };
  authMode();
}

async function refreshNative(){
 const c=await call("/api/native-stream");$("native-access-mode").value=c.peer&&c.peer!=="LAN"?"LIST":"LAN";$("native-peer").value=c.peer&&c.peer!=="LAN"?c.peer:"";$("native-peer-row").hidden=$("native-access-mode").value!=="LIST";$("native-enabled").checked=Boolean(c.enabled);$("native-channel").value=String(c.channel);$("native-audio").value=c.audio;$("native-url").textContent=c.url;$("native-url-main").textContent=c.url_main||c.url+"/main";$("native-url-sub").textContent=c.url_sub||c.url+"/sub";
 if($("summary-native")){const label=!c.enabled?"Deaktiviert":!c.queue_ready?"Nicht verfügbar":c.running?"RTSP aktiv":"Startet …";$("summary-native").textContent=label;$("summary-native-detail").textContent=c.running&&c.queue_ready?"Full HD + Substream":!c.enabled?"Unter Baby-Kamera RTSP aktivieren":!c.queue_ready?"Medienpuffer noch nicht verfügbar":"Warte auf den RTSP-Dienst";}
 localNotice("native-status",!c.queue_ready?(!c.shim_present?"Die lokale Medien-Schnittstelle fehlt in der Basis-Firmware. Noch kein Livebild verfügbar.":"Originaler Medienpuffer noch nicht aktiv."):c.running?"RTSP-Server aktiv.":c.enabled?"Warte auf Start.":"Deaktiviert.");
}
if($("native-form"))$("native-form").onsubmit=async ev=>{ev.preventDefault();if($("native-enabled").checked&&$("native-access-mode").value==="LIST"&&!$("native-peer").value.trim()){localNotice("native-status","Bitte mindestens eine lokale Client-IP angeben.",true);return;}try{await call("/api/native-stream",[$("native-enabled").checked?"ON":"OFF",($("native-access-mode").value==="LAN"?"LAN":$("native-peer").value.split(",").map(x=>x.trim()).join(",")),$("native-channel").value,$("native-channel").value==="0"?"h265":"h264",$("native-audio").value].join("\n"));await refreshNative();}catch(e){localNotice("native-status",e.message,true);}};
if($("native-access-mode"))$("native-access-mode").onchange=()=>{$("native-peer-row").hidden=$("native-access-mode").value!=="LIST";};
if($("native-refresh"))$("native-refresh").onclick=()=>refreshNative().catch(e=>localNotice("native-status",e.message,true));

// Public release metadata only. Never send local session/auth data or auto-apply an OTA.
let runningProductVersion="",githubChecking=false;
let otaOverview={available:true,testing:false,label:""},remoteOverview={label:"Noch nicht geprüft",detail:"GitHub-Stand manuell prüfen"};
function renderUpdateOverview(){if(!$("summary-version"))return;if(otaOverview.testing){$("summary-version").textContent="Testversion";$("summary-sd").textContent=otaOverview.label;return;}if(!otaOverview.available){$("summary-version").textContent="OTA nicht verfügbar";$("summary-sd").textContent="Interner Speicher oder Prüfschlüssel";return;}$("summary-version").textContent=remoteOverview.label;$("summary-sd").textContent=remoteOverview.detail;}
function releaseOverview(label,detail){remoteOverview={label,detail};renderUpdateOverview();}
const githubApi="https://api.github.com/repos/Bigdeath/HaLowDeck/releases/latest";
const githubReleases="https://github.com/Bigdeath/HaLowDeck/releases/";
function githubOptedIn(){try{return localStorage.getItem("halowdeck.githubAuto")==="true";}catch(e){return false;}}
function parseProductVersion(v){
 const m=/^v?(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})(-[a-z0-9.-]{1,32})?$/.exec(String(v));
 return m?{parts:m.slice(1,4).map(Number),pre:Boolean(m[4])}:null;
}
function isNewerRelease(latest,current){
 const a=parseProductVersion(latest),b=parseProductVersion(current);if(!a||!b||a.pre)return false;
 for(let i=0;i<3;i++){if(a.parts[i]!==b.parts[i])return a.parts[i]>b.parts[i];}
 return b.pre;
}
async function checkGithubRelease(){
 if(!token||!passwordMode||githubChecking||!$("github-check"))return;
 githubChecking=true;$("github-check").disabled=true;
 $("github-status").textContent="Prüfe öffentliche GitHub-Version …";releaseOverview("Wird geprüft …","GitHub-Veröffentlichungen");
 $("github-release").hidden=true;$("github-download").hidden=true;$("github-notes").hidden=true;$("github-global").hidden=true;
 const controller=new AbortController(),timeout=setTimeout(()=>controller.abort(),6000);
 try{
  // Do not call the authenticated local API helper here.
  const r=await fetch(githubApi,{method:"GET",credentials:"omit",referrerPolicy:"no-referrer",redirect:"error",cache:"no-store",signal:controller.signal,headers:{Accept:"application/vnd.github+json"}});
  if(!r.ok)throw Error("GitHub antwortet nicht");
  const info=await r.json();if(!token)return;
  const tag=String(info.tag_name||"");if(info.draft||info.prerelease||(!parseProductVersion(tag)&&!/^v[0-9]{1,6}$/.test(tag)))throw Error("Unbekannte Veröffentlichungsnummer");
  const newer=isNewerRelease(tag,runningProductVersion),sem=parseProductVersion(tag);
  $("github-release").href=githubReleases+"tag/"+encodeURIComponent(tag);$("github-release").hidden=false;
  $("github-status").textContent=newer?"Neue Version "+tag.replace(/^v/,"")+" verfügbar.":sem?"Dein Entwicklungsstand ist aktuell oder neuer.":"Letzte öffentliche Version: "+tag+" (bisherige OTA-Nummer).";
  releaseOverview(newer?"Update verfügbar":sem?"Aktuell":"Kein neues Paket",(newer?"Version ":"Geprüft: ")+tag+" · "+new Date().toLocaleTimeString("de-DE",{hour:"2-digit",minute:"2-digit"}));
  if(typeof info.body==="string"&&info.body.length){$("github-notes").textContent=info.body.slice(0,4000);$("github-notes").hidden=false;}
  if(newer){
   $("github-global-message").textContent="Version "+tag.replace(/^v/,"")+" verfügbar. Vor Installation bitte Hinweise lesen.";
   $("github-global").hidden=false;
   const expected="HaLowDeck-"+(tag.startsWith("v")?tag:"v"+tag)+".jwu";
   const asset=Array.isArray(info.assets)&&info.assets.find(a=>a&&a.name===expected&&a.state==="uploaded"&&Number.isInteger(a.size)&&a.size>116&&a.size<=1024*1024+116);
   if(asset){$("github-download").href=githubReleases+"download/"+encodeURIComponent(tag)+"/"+encodeURIComponent(expected);$("github-download").hidden=false;}else $("github-status").textContent+=" Signiertes Standardpaket noch nicht gefunden. Bitte Veröffentlichung öffnen.";
  }
 }catch(e){if(token){$("github-status").textContent="GitHub derzeit nicht erreichbar. Die lokale Kamera bleibt unverändert.";releaseOverview("Nicht prüfbar","GitHub nicht erreichbar");}}
 finally{clearTimeout(timeout);githubChecking=false;$("github-check").disabled=false;}
}
if($("github-check"))$("github-check").onclick=()=>checkGithubRelease();
if($("github-auto")){$("github-auto").checked=githubOptedIn();$("github-auto").onchange=()=>{try{localStorage.setItem("halowdeck.githubAuto",String($("github-auto").checked));}catch(e){}if($("github-auto").checked)void checkGithubRelease();};}
if($("github-open-updates"))$("github-open-updates").onclick=()=>selectPanel("ota-section");

async function refreshMaintenance(){const c=await call("/api/maintenance");if(!$("ssh-enabled"))return;$("ssh-enabled").checked=Boolean(c.enabled);$("ssh-address").textContent="ssh -p 2222 root@"+c.host;$("ssh-fingerprint").textContent=c.fingerprint?"Server-Fingerabdruck: "+c.fingerprint:"";localNotice("ssh-status",c.running?"SSH aktiv":c.enabled?(c.error||"SSH startet …"):"SSH ausgeschaltet",Boolean(c.error));}
if($("ssh-form"))$("ssh-form").onsubmit=async ev=>{ev.preventDefault();try{await call("/api/maintenance",$("ssh-enabled").checked?"ON":"OFF");await refreshMaintenance();}catch(e){localNotice("ssh-status",e.message,true);}};
if($("ssh-refresh"))$("ssh-refresh").onclick=()=>refreshMaintenance().catch(e=>localNotice("ssh-status",e.message,true));
