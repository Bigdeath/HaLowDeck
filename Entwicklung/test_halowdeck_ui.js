const assert=require("node:assert/strict"),{chromium}=require("playwright"),fs=require("node:fs"),os=require("node:os"),path=require("node:path"),crypto=require("node:crypto"),{spawn,spawnSync}=require("node:child_process"),net=require("node:net");
(async()=>{
 const root=fs.mkdtempSync(path.join(os.tmpdir(),"halowdeck-ui-"));let server,browser;
 try{
  const conf=path.join(root,"conf"),base=path.join(root,"base"),sd=path.join(root,"sd"),mnt=path.join(root,"mounts");
  for(const d of [conf,base,sd])fs.mkdirSync(d,{mode:0o700});
  fs.writeFileSync(mnt,`/dev/mmcblk0p1 ${sd} vfat rw,relatime 0 0\n`);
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
  run("cc",["-O2","jw_ota_state.c","-o",path.join(base,"ota-state")]);for(const args of [["init"],["prepare","1","2"],["begin"],["commit","1","2"]])run(path.join(base,"ota-state"),[conf,...args]);
  const web=path.join(root,"web");run("cc",["-std=c99","-O2","-Wno-misleading-indentation",`-DJW_OTA_BASE="${base}"`,`-DJW_OTA_CONF="${conf}"`,`-DJW_OTA_SD="${sd}"`,`-DJW_OTA_MOUNTS="${mnt}"`,"jw_web_config.c","jw_config_store.c","jw_slot_config.c","jw_password.c","jw_crypto.c","jw_mqtt_settings.c","jw_ota_web.c","-o",web]);
  let sock=net.createServer();await new Promise(r=>sock.listen(0,"127.0.0.1",r));let port=sock.address().port;await new Promise(r=>sock.close(r));server=spawn(web,["127.0.0.1",String(port),conf,"--password"],{stdio:"ignore"});await new Promise(r=>setTimeout(r,150));
  browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH||"/usr/bin/chromium",headless:true,args:["--no-sandbox"]});
  const page=await browser.newPage({viewport:{width:1160,height:840},deviceScaleFactor:1});
  const errors=[];page.on("pageerror",e=>errors.push(String(e)));
  const imgDir=path.resolve("halowdeck-preview");fs.mkdirSync(imgDir,{recursive:true});
  await page.goto("http://127.0.0.1:"+port);await page.locator("#auth-label").getByText("Passwort").waitFor();await page.screenshot({path:path.join(imgDir,"HaLowDeck-Anmeldung.png")});
  await page.locator("#token").fill(pass);await page.getByRole("button",{name:"Verbinden"}).click();await page.locator("#content").waitFor();assert.equal(await page.locator("#summary-slots").textContent(),"3 / 3");assert.equal(await page.locator("#brand-version").textContent(),"Version 2");assert.equal(await page.locator("#summary-version").textContent(),"Bereit");
  await page.screenshot({path:path.join(imgDir,"HaLowDeck-Desktop.png"),fullPage:true});
  const w=page.locator(".slot").nth(1);await w.getByLabel("Name",{exact:true}).fill("Ungespeichert");
  await page.getByRole("button",{name:"RTSP-Quellen"}).click();await page.locator("#sources-section").waitFor();assert.equal(await page.locator("#camera-section").isHidden(),true);
  await page.getByRole("button",{name:"Kameraplätze"}).click();assert.equal(await w.getByLabel("Name",{exact:true}).inputValue(),"Ungespeichert");await w.getByLabel("Name",{exact:true}).fill("Wohnzimmer");
  await page.getByRole("button",{name:"Updates"}).click();assert.equal(await page.locator("#ota-section").isVisible(),true);await page.screenshot({path:path.join(imgDir,"HaLowDeck-OTA.png"),fullPage:true});
  await page.getByRole("button",{name:"MQTT"}).click();assert(await page.locator("#mqtt-form").isVisible());
  await page.getByRole("button",{name:"Passwort",exact:true}).click();assert(await page.locator("#password-form").isVisible());
  await page.getByRole("button",{name:"Kameraplätze"}).click();
  await page.locator("#theme-toggle").click();assert.equal(await page.locator("html").getAttribute("data-theme"),"light");await page.locator("#theme-toggle").click();
  await page.setViewportSize({width:390,height:844});assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);
  await page.screenshot({path:path.join(imgDir,"HaLowDeck-Mobile.png"),fullPage:true});
  const mobileSlot=page.locator(".slot").nth(1);assert(await mobileSlot.getByLabel("Name",{exact:true}).isHidden());await mobileSlot.getByRole("button",{name:"Bearbeiten"}).click();assert(await mobileSlot.getByLabel("Name",{exact:true}).isVisible());await mobileSlot.getByLabel("Name",{exact:true}).fill("Handy-Entwurf");await mobileSlot.getByRole("button",{name:"Schließen"}).click();await mobileSlot.getByRole("button",{name:"Bearbeiten"}).click();assert.equal(await mobileSlot.getByLabel("Name",{exact:true}).inputValue(),"Handy-Entwurf");
  await page.getByRole("button",{name:"Abmelden"}).click();await page.locator("#login").waitFor();assert(await page.locator("#brand-version").isHidden());assert.equal(errors.length,0,errors.join("\n"));
  console.log("PASS: real web backend login, all tabs, version and SD status, preserved drafts, theme switching, mobile no overflow, logout; screenshots generated.");
 }finally{if(browser)await browser.close();if(server)server.kill();fs.rmSync(root,{recursive:true,force:true});}
})().catch(err=>{console.error(err);process.exit(1)});
