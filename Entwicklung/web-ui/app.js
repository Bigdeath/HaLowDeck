"use strict";
let token="",passwordMode=false;
const $=id=>document.getElementById(id);
function updateSummary(c){
  const n=$("summary-slots");
  if(n&&c&&Array.isArray(c.slots))n.textContent=c.slots.filter(s=>s.enabled).length+" / "+c.slots.length;
}
const panelNames=["camera-section","sources-section","mqtt-section","ota-section","password-section"];
function selectPanel(requested){
  if(!$("control-tabs"))return;
  const allowed=passwordMode?panelNames:panelNames.slice(0,2);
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
function msg(s,bad=false){$("status").textContent=s;$("status").classList.toggle("error",bad);}
async function call(path,body,contentType="text/plain; charset=UTF-8"){let r=await fetch(path,{method:body===undefined?"GET":"POST",headers:{"Authorization":"Bearer "+token,...(body===undefined?{}:{"Content-Type":contentType})},cache:"no-store",...(body===undefined?{}:{body})});if(!r.ok)throw Error(r.status===401?"Anmeldung fehlgeschlagen oder abgelaufen":r.status===429?"Zu viele Versuche. Bitte 30 Sekunden warten.":r.status===400?"Eingabe nicht zulässig":"Speichern fehlgeschlagen");return r.json();}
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
  $("hosts").replaceChildren();
  c.endpoints.forEach((v,i)=>{
    let f=node("form");f.className="host";
    let e=field(f,"Server "+(i+1),v);
    saveControl(f,"/api/endpoint",()=>i+"\n"+e.value);
    $("hosts").append(f);
  });
  $("slots").replaceChildren();
  c.slots.forEach(s=>{
    let f=node("form");f.className="slot mobile-collapsed";
    const title=node("h3"),titleText=node("span","Platz "+s.slot+" · "+s.name),toggle=node("button","Bearbeiten");
    toggle.type="button";toggle.className="slot-disclosure secondary";toggle.setAttribute("aria-expanded","false");
    let opened=false;toggle.onclick=()=>{opened=!opened;f.classList.toggle("mobile-collapsed",!opened);toggle.setAttribute("aria-expanded",String(opened));toggle.textContent=opened?"Schließen":"Bearbeiten";};
    title.append(titleText,toggle);f.append(title);
    let name=field(f,"Name",s.name),url=field(f,"RTSP – Vollbild",s.url),split=field(f,"RTSP – Splitscreen (640×360)",s.split_url),res=field(f,"Vollbild-Auflösung",s.resolution),pair=node("div");
    pair.className="pair";let enabled=field(pair,"Aktiv",s.enabled,"checkbox"),audio=field(pair,"Ton übertragen",s.audio,"checkbox");f.append(pair);
    f.onConfigSaved=current=>{const actual=current?.slots?.find(x=>x.slot===s.slot);if(actual)titleText.textContent="Platz "+s.slot+" · "+actual.name;};
    saveControl(f,"/api/slot",()=>[s.slot,name.value,url.value,split.value,res.value,audio.checked?"ON":"OFF",enabled.checked?"ON":"OFF"].join("\n"));
    $("slots").append(f);
  });
}
async function refresh(){render(await call("/api/config"));}
function loggedOut(s="Abgemeldet"){
  token="";if($("brand-version"))$("brand-version").hidden=true;$("content").hidden=true;$("login").hidden=false;$("slots").replaceChildren();$("hosts").replaceChildren();msg(s);
}
async function authMode(){
  try{const r=await fetch("/api/auth-mode",{cache:"no-store"});if(!r.ok)throw Error();passwordMode=Boolean((await r.json()).password);$("auth-label").textContent=passwordMode?"Passwort":"Wartungsschlüssel";selectPanel("camera-section");}catch(e){msg("Verbindung nicht verfügbar",true);}
}
$("auth").onsubmit=async ev=>{
  ev.preventDefault();let entered=$("token").value;$("token").value="";token="";
  try{if(passwordMode){let r=await call("/api/login",entered);token=r.token;}else token=entered.trim();
    entered="";await refresh();if(passwordMode)await refreshServices();$("login").hidden=true;$("content").hidden=false;selectPanel(rememberedPanel());msg("Verbunden");
  }catch(e){entered="";token="";msg(e.message,true);}
};
$("logout").onclick=async()=>{if(passwordMode){try{await call("/api/logout","1");}catch(e){}}loggedOut();};
function localNotice(id,text,bad=false){let n=$(id);n.textContent=text;n.classList.toggle("error",bad);}
async function refreshMqtt(){
  let c=await call("/api/mqtt");
  $("mqtt-ip").value=c.ip||"";$("mqtt-port").value=c.port||"1883";$("mqtt-id").value=c.id||"jollywell";$("mqtt-user").value=c.username||"";$("mqtt-password").value="";
  localNotice("mqtt-status",c.configured?"Konfiguriert":"Deaktiviert");
}
async function refreshOta(){
  const c=await call("/api/ota");const kv=Object.fromEntries((c.state||"").trim().split(/\s+/).filter(x=>x.includes("=")).map(x=>x.split("=")));
  let s=c.available?"SD-Karte erkannt.":"Keine beschreibbare SD-Karte oder kein vertrauenswürdiger Updateschlüssel.";
  if(kv.version)s+=" Aktive Version: "+kv.version+".";
  if(kv.pending&&kv.pending!=="0")s+=" Testversion "+kv.pending_version+" wartet auf Bestätigung.";
  $("ota-state").textContent=s;
  const testing=kv.pending&&kv.pending!=="0"&&kv.attempted==="1";
  if($("brand-version")&&kv.version){
    $("brand-version").hidden=false;$("brand-version").textContent=testing?"Test · v"+kv.pending_version:"Version "+kv.version;
    $("summary-version").textContent=c.available?"Bereit":"Nicht verfügbar";
    $("summary-sd").textContent=testing?"Testversion "+kv.pending_version:"Signierte Pakete auf SD";
  }
  $("ota-form").hidden=!c.available||Boolean(kv.pending&&kv.pending!=="0");
  $("ota-commit").hidden=!(kv.pending&&kv.pending!=="0"&&kv.attempted==="1");
  $("ota-rollback").hidden=Boolean(kv.pending&&kv.pending!=="0")||!kv.active||kv.active==="0";
}
async function refreshServices(){try{await Promise.all([refreshMqtt(),refreshOta()]);}catch(e){msg(e.message,true);}}
let otaRestarting=false;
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
if($("mqtt-form")){
  $("mqtt-form").onsubmit=async ev=>{ev.preventDefault();try{
    await call("/api/mqtt",[$("mqtt-ip").value,$("mqtt-port").value,$("mqtt-id").value,$("mqtt-user").value,$("mqtt-password").value].join("\n"));
    $("mqtt-password").value="";localNotice("mqtt-status","✓ Gespeichert");
  }catch(e){localNotice("mqtt-status",e.message,true);}};
  $("mqtt-disable").onclick=async()=>{try{await call("/api/mqtt","OFF");await refreshMqtt();}catch(e){localNotice("mqtt-status",e.message,true);}};
  $("ota-form").onsubmit=async ev=>{ev.preventDefault();let f=$("ota-file").files[0];if(!f||f.size>1024*1024+116){localNotice("ota-status","Datei zu groß.",true);return;}
    $("ota-upload").disabled=true;
    try{let r=await call("/api/ota/upload",f,"application/octet-stream");localNotice("ota-status","✓ Signatur geprüft. Version "+r.version+" bereit.");$("ota-apply").hidden=false;}catch(e){localNotice("ota-status",e.message,true);}finally{$("ota-upload").disabled=false;}
  };
  $("ota-apply").onclick=()=>requestOtaRestart("/api/ota/apply","Signiertes Update aktivieren? Nur die Erweiterung wird neu gestartet.");
  $("ota-commit").onclick=async()=>{if(!confirm("Bild, Ton und Originalkamera erfolgreich geprüft?"))return;try{await call("/api/ota/commit","CONFIRM");await refreshOta();localNotice("ota-status","✓ Version übernommen.");}catch(e){localNotice("ota-status",e.message,true);}};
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
