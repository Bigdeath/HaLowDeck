const assert=require("node:assert/strict"),vm=require("node:vm"),fs=require("node:fs");
function setup(){
 const names=["hosts","slots","status","auth","token","login","content","logout","ota-reconnect","ota-upload","ota-apply","ota-commit","ota-rollback","ota-reload"];
 const nodes=Object.fromEntries(names.map(n=>[n,{hidden:true,disabled:false,textContent:"",classList:{toggle(){}}}]));
 const s={document:{getElementById:n=>nodes[n]},fetch:async()=>{throw Error("unexpected network")},AbortController,setTimeout,clearTimeout,Date,confirm:()=>true};
 vm.createContext(s);vm.runInContext(fs.readFileSync("web-ui/app.js","utf8"),s);vm.runInContext('token="old-session"',s);
 return {s,nodes};
}
(async()=>{
 let {s,nodes}=setup(),ticks=0,reloads=0,calls=[],responses=[200,0,200,401];
 let current=0;let run=vm.runInContext("waitForOtaRestart",s);
 assert.equal(await run({wait:async ms=>{ticks+=ms},now:()=>ticks,request:async(url,opt)=>{calls.push({url,opt});let a=responses[current++];if(!a)throw Error("offline");return {status:a}},reload:()=>{reloads++}}),true);
 assert.equal(reloads,1);assert.equal(calls.length,4);assert(calls.every(c=>c.url==="/api/ota"&&c.opt.headers.Authorization==="Bearer old-session"&&!c.opt.method));assert.equal(vm.runInContext("token",s),"");
 assert(nodes["ota-apply"].disabled);assert(nodes["ota-reconnect"].textContent.includes("Wieder verbunden"));
 ({s,nodes}=setup());ticks=0;reloads=0;run=vm.runInContext("waitForOtaRestart",s);
 assert.equal(await run({wait:async ms=>{ticks+=ms},now:()=>ticks,request:async()=>({status:200}),reload:()=>{reloads++},limit:4500}),false);
 assert.equal(reloads,0);assert.equal(nodes["ota-reload"].hidden,false);assert(nodes["ota-reconnect"].textContent.includes("nicht erneut"));
 ({s,nodes}=setup());s.fetch=async()=>({ok:false,status:400});await vm.runInContext("requestOtaRestart",s)("/api/ota/apply","Update?");
 assert.equal(nodes["ota-apply"].disabled,false);assert.equal(nodes["ota-reconnect"].textContent,"Eingabe nicht zulässig");
 console.log("PASS: OTA autoreload waits through old server and outages; new session 401 reloads exactly once; timeout and HTTP denial are safe.");
})().catch(err=>{console.error(err);process.exit(1)});
