const assert=require("node:assert/strict"), {chromium}=require("playwright");
const fs=require("node:fs"), os=require("node:os"), path=require("node:path"), {spawn}=require("node:child_process"), net=require("node:net");
(async()=>{
const dir=fs.mkdtempSync(path.join(os.tmpdir(),"jw-ui-"));let server,browser;
try {
  const token="a".repeat(64), config="JOLLYWELL-CONFIG-1\nendpoint/0=192.168.10.2:8554\n"+[1,2,3].map(i=>"endpoint/"+i+"=\n").join("")+[2,3,4].map(i=>["name/set=Camera "+i,"url/set=","split_url/set=","resolution/set=640x360","audio/set=OFF","enabled/set=OFF"].map(t=>"slot/"+i+"/"+t+"\n").join("")).join("");
  fs.writeFileSync(path.join(dir,"settings"),config,{mode:0o600});fs.writeFileSync(path.join(dir,"web-token"),token+"\n",{mode:0o600});
  let sock=net.createServer();await new Promise(r=>sock.listen(0,"127.0.0.1",r));let port=sock.address().port;await new Promise(r=>sock.close(r));server=spawn(path.join(process.env.JW_TEST_BIN_DIR||"/tmp","jw-web-config"),["127.0.0.1",String(port),dir],{stdio:"ignore"});await new Promise(r=>setTimeout(r,150));
  browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH||"/usr/bin/chromium",headless:true,args:["--no-sandbox"]});
  let page=await browser.newPage({viewport:{width:800,height:600}});
  await page.goto("http://127.0.0.1:"+port);await page.locator("#token").fill(token);await page.getByRole("button",{name:"Verbinden"}).click();
  let third=page.locator(".slot").nth(1),fourth=page.locator(".slot").nth(2);
  await third.getByLabel("Name",{exact:true}).fill("Draft 3");await fourth.getByLabel("Name",{exact:true}).fill("Saved 4");
  await fourth.getByRole("button",{name:"Speichern"}).click();await fourth.getByText("✓ Gespeichert").waitFor();
  assert.equal(await third.getByLabel("Name",{exact:true}).inputValue(),"Draft 3");
  assert.equal(await third.locator(".save-status").textContent(),"Ungespeichert");
  assert.equal(await page.locator("#status").textContent(),"Verbunden");
  await third.getByRole("button",{name:"Speichern"}).click();await third.getByText("✓ Gespeichert").waitFor();
  await page.reload();await page.locator("#token").fill(token);await page.getByRole("button",{name:"Verbinden"}).click();
  assert.equal(await third.getByLabel("Name",{exact:true}).inputValue(),"Draft 3");assert.equal(await fourth.getByLabel("Name",{exact:true}).inputValue(),"Saved 4");
  console.log("PASS: save slot 4 preserves dirty slot 3; per-form confirmation; both persist after reload.");
}finally{if(browser)await browser.close();if(server)server.kill();fs.rmSync(dir,{recursive:true,force:true})}
})().catch(e=>{console.error(e);process.exit(1)});
