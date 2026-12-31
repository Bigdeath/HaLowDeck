const assert=require("node:assert/strict"),{chromium}=require("playwright"),fs=require("node:fs"),os=require("node:os"),path=require("node:path"),crypto=require("node:crypto"),{spawn,spawnSync}=require("node:child_process"),net=require("node:net");
(async()=>{
 const root=fs.mkdtempSync(path.join(os.tmpdir(),"halowdeck-ui-"));let server,browser;
 try{
  const cm=path.join(root,"internal"),conf=path.join(cm,"jollywell"),base=path.join(root,"base"),runtime=path.join(root,"runtime"),sd=path.join(root,"unused-sd"),mnt=path.join(root,"mounts");
  for(const d of [cm,conf,base,runtime,path.join(runtime,"ota-upload"),path.join(conf,"ota-internal")])fs.mkdirSync(d,{mode:0o700});
  fs.writeFileSync(mnt,`/dev/mtdblock4 ${cm} jffs2 rw,sync 0 0\n`);
  fs.writeFileSync(path.join(base,"trusted-key.bin"),Buffer.alloc(32,7));
  const pass="preview-only-password",raw=Buffer.from(pass),salt=Buffer.alloc(16,3),hash=crypto.pbkdf2Sync(crypto.createHash("sha256").update(raw).digest(),salt,60000,32,"sha256");
  fs.writeFileSync(path.join(conf,"web-auth"),Buffer.concat([Buffer.from("JWA1"),salt,hash]),{mode:0o600});
  let lines=["JOLLYWELL-CONFIG-1","endpoint/0=192.168.10.2:8554","endpoint/1=","endpoint/2=","endpoint/3="];
  for(const [slot,name,stream] of [[2,"Küche","kueche_low"],[3,"Wohnzimmer","wohnzimmer_low"],[4,"Schlafzimmer","schlafzimmer_low"]]){
    let url="rtsp://192.168.10.2:8554/"+stream;
    for(const [field,value] of Object.entries({name,url,split_url:url,resolution:"640x360",audio:"OFF",enabled:"ON"}))lines.push("slot/"+slot+"/"+field+"/set="+value);
  }
  fs.writeFileSync(path.join(conf,"settings"),lines.join("\n")+"\n",{mode:0o600});
  function run(cmd,args){const a=spawnSync(cmd,args,{encoding:"utf8"});assert.equal(a.status,0,a.stderr+a.stdout);return a.stdout;}
  run("cc",["-O2","-DJW_BASE_VERSION=8","jw_ota_state.c","-o",path.join(base,"ota-state")]);for(const args of [["init"],["prepare","1","9"],["begin"]])run(path.join(base,"ota-state"),[conf,...args]);
  fs.writeFileSync(path.join(base,"ota-commit.sh"),`#!/bin/sh\nexec "${base}/ota-state" "${conf}" commit 1 9\n`,{mode:0o700});
  fs.writeFileSync(path.join(runtime,"selected-info"),"1 9\n",{mode:0o600});
  const web=path.join(root,"web");run("cc",["-std=c99","-O2","-Wno-misleading-indentation",`-DJW_OTA_BASE="${base}"`,`-DJW_OTA_CONF="${conf}"`,`-DJW_OTA_CONF_MOUNT="${cm}"`,`-DJW_OTA_RUNTIME="${runtime}"`,`-DJW_OTA_MOUNTS="${mnt}"`,"jw_web_config.c","jw_config_store.c","jw_slot_config.c","jw_password.c","jw_crypto.c","jw_mqtt_settings.c","jw_ota_web.c","-DJW_RTSP_EMBED","-I../src","-I.","../src/native_service.c","../src/mdq.c","../src/rtsp.c","../src/maintenance_client.c","-o",web]);
  let sock=net.createServer();await new Promise(r=>sock.listen(0,"127.0.0.1",r));let port=sock.address().port;await new Promise(r=>sock.close(r));server=spawn(web,["127.0.0.1",String(port),conf,"--password"],{stdio:"ignore"});await new Promise(r=>setTimeout(r,150));
  browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH||"/usr/bin/chromium",headless:true,args:["--no-sandbox"]});
  const page=await browser.newPage({viewport:{width:1160,height:840},deviceScaleFactor:1});
  const errors=[];page.on("pageerror",e=>errors.push(String(e)));
  const imgDir=path.resolve("../build/preview");fs.mkdirSync(imgDir,{recursive:true});
  await page.goto("http://127.0.0.1:"+port);await page.locator("#auth-label").getByText("Passwort").waitFor();await page.screenshot({path:path.join(imgDir,"HaLowDeck-Anmeldung.png")});
  await page.locator("#token").fill(pass);await page.getByRole("button",{name:"Verbinden"}).click();await page.locator("#content").waitFor();assert.equal(await page.locator("#summary-slots").textContent(),"3 / 3");assert.equal(await page.locator("#brand-version").textContent(),"Test · 0.4.0-dev · Build 9");assert(await page.locator("#ota-global").isVisible());assert.match(await page.locator("#ota-global-message").textContent(),/10 Minuten/);page.on("dialog",d=>d.accept());await page.locator("#ota-global-commit").click();await page.waitForFunction(()=>document.querySelector("#ota-global").hidden);assert.equal(await page.locator("#brand-version").textContent(),"Version 0.4.0-dev · Build 9");assert.equal(await page.locator("#summary-version").textContent(),"Noch nicht geprüft");
  await page.screenshot({path:path.join(imgDir,"HaLowDeck-Desktop.png"),fullPage:true});
  const w=page.locator(".slot").nth(1);await w.getByLabel("Kameraname",{exact:true}).fill("Ungespeichert");
  await page.getByRole("button",{name:"MQTT"}).click();await page.locator("#mqtt-section").waitFor();assert.equal(await page.locator("#camera-section").isHidden(),true);
  await page.getByRole("button",{name:"Kameraplätze"}).click();assert.equal(await w.getByLabel("Kameraname",{exact:true}).inputValue(),"Ungespeichert");await w.getByLabel("Kameraname",{exact:true}).fill("Wohnzimmer");
  await page.getByRole("button",{name:"Updates"}).click();assert.equal(await page.locator("#ota-section").isVisible(),true);await page.reload();await page.locator("#content").waitFor();assert(await page.locator("#ota-section").isVisible());assert(await page.locator("#login").isHidden());assert.equal(await page.getByRole("button",{name:"RTSP-Quellen"}).count(),0);assert(!(await page.locator("body").textContent()).includes("UNABHÄNGIGES KAMERAPROJEKT"));await page.locator('#native-section').locator('#native-url-main').count().then(n=>assert.equal(n,1));assert((await page.locator("#native-url-main").textContent()).endsWith("/baby/main"));assert((await page.locator("#native-url-sub").textContent()).endsWith("/baby/sub"));assert.equal(await page.locator("#native-codec").count(),0);
  
  let queries=0,tag="v0.4.1";const filename="HaLowDeck-v0.4.1.jwu";
  await page.route("https://api.github.com/repos/Bigdeath/HaLowDeck/releases/latest",async route=>{
   queries++;assert(!route.request().headers().authorization);assert(!route.request().headers().cookie);
   await route.fulfill({status:200,contentType:"application/json",headers:{"access-control-allow-origin":"*"},body:JSON.stringify({tag_name:tag,draft:false,prerelease:false,body:"<img src=x onerror=alert(1)>",assets:[{name:"HaLowDeck-v0.4.1-0000000000000000.jwu",state:"uploaded",size:500000},{name:filename,state:"uploaded",size:500000}]})});
  });
  assert.equal(queries,0);assert(!(await page.locator("#github-auto").isChecked()));
  await page.locator("#github-check").click();await page.waitForFunction(()=>!document.querySelector("#github-global").hidden);
  assert.equal(queries,1);assert.equal(await page.locator("#summary-version").textContent(),"Update verfügbar");assert.equal(await page.locator("#github-download").getAttribute("href"),"https://github.com/Bigdeath/HaLowDeck/releases/download/v0.4.1/"+filename);
  assert.equal(await page.locator("#github-notes").textContent(),"<img src=x onerror=alert(1)>");assert.equal(await page.locator("#github-notes img").count(),0);
  tag="v3";await page.locator("#github-check").click();await page.waitForFunction(()=>document.querySelector("#github-status").textContent.includes("bisherige OTA-Nummer"));
  assert(await page.locator("#github-global").isHidden());assert(await page.locator("#github-download").isHidden());
await page.screenshot({path:path.join(imgDir,"HaLowDeck-OTA.png"),fullPage:true});
  await page.getByRole("button",{name:"MQTT"}).click();assert(await page.locator("#mqtt-form").isVisible());assert.equal(await page.locator("#mqtt-display-name").inputValue(),"HaLowDeck");await page.locator("#mqtt-display-name").fill("HaLowDeck Küche");await page.getByRole("button",{name:"Gerätename speichern"}).click();await page.waitForFunction(()=>document.querySelector("#mqtt-name-status").textContent.includes("aktualisiert"));assert.equal(fs.readFileSync(path.join(conf,"mqtt-display-name"),"utf8"),"HaLowDeck Küche");
  await page.getByRole("button",{name:"Passwort",exact:true}).click();assert(await page.locator("#password-form").isVisible());
  await page.getByRole("button",{name:"Kameraplätze"}).click();
  await page.locator("#theme-toggle").click();assert.equal(await page.locator("html").getAttribute("data-theme"),"light");await page.locator("#theme-toggle").click();
  await page.setViewportSize({width:390,height:844});assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);
  await page.screenshot({path:path.join(imgDir,"HaLowDeck-Mobile.png"),fullPage:true});
  const mobileSlot=page.locator(".slot").nth(1);assert(await mobileSlot.getByLabel("Kameraname",{exact:true}).isHidden());await mobileSlot.getByRole("button",{name:"Bearbeiten"}).click();assert(await mobileSlot.getByLabel("Kameraname",{exact:true}).isVisible());await mobileSlot.getByLabel("Kameraname",{exact:true}).fill("Handy-Entwurf");await mobileSlot.getByRole("button",{name:"Schließen"}).click();await mobileSlot.getByRole("button",{name:"Bearbeiten"}).click();assert.equal(await mobileSlot.getByLabel("Kameraname",{exact:true}).inputValue(),"Handy-Entwurf");
  await page.getByRole("button",{name:"Abmelden"}).click();await page.locator("#login").waitFor();assert(await page.locator("#brand-version").isHidden());
  await page.evaluate(()=>sessionStorage.setItem("halowdeck.session","expired-session-test"));await page.reload();
  await page.locator("#login #login-notice").waitFor();await page.waitForFunction(()=>document.querySelector("#login-notice").textContent.includes("Sitzung abgelaufen"));assert(await page.locator("#login #login-notice").isVisible());assert.equal(await page.locator("#status").textContent(),"");assert.equal(errors.length,0,errors.join("\n"));
  console.log("PASS: real web backend login, all tabs, version and internal storage status, preserved drafts, theme switching, mobile no overflow, logout; screenshots generated.");
 }finally{if(browser)await browser.close();if(server)server.kill();fs.rmSync(root,{recursive:true,force:true});}
})().catch(err=>{console.error(err);process.exit(1)});
