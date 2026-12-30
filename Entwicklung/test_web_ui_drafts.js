const assert=require("node:assert/strict"),vm=require("node:vm"),fs=require("node:fs");
class Element {
  constructor(tag){this.tagName=tag;this.children=[];this.value="";this.checked=false;this.textContent="";this.classList={toggle(){}};this.events={};}
  append(...xs){this.children.push(...xs);}
  replaceChildren(...xs){this.children=xs;}
  setAttribute(){}
  addEventListener(n,f){this.events[n]=f;}
}
const ids=Object.fromEntries(["hosts","slots","status","auth","token","login","content","logout"].map(n=>[n,new Element(n)]));
let calls=[],config={endpoints:["192.168.10.2:8554","","",""],slots:[2,3,4].map(slot=>({slot,name:"Camera "+slot,url:"",split_url:"",resolution:"640x360",audio:false,enabled:false}))};
const sandbox={document:{createElement:t=>new Element(t),getElementById:id=>ids[id]},fetch:async(url,opts)=>{calls.push({url,opts});return {ok:true,json:async()=>config}}};
vm.createContext(sandbox);vm.runInContext(fs.readFileSync("web-ui/app.js","utf8"),sandbox);
vm.runInContext("render",sandbox)(config);
const slot3=ids.slots.children[1],slot4=ids.slots.children[2],name3=slot3.children[1].children[0],name4=slot4.children[1].children[0],notice3=slot3.children.at(-1).children[1],notice4=slot4.children.at(-1).children[1];
(async()=>{
name3.value="Draft 3";slot3.events.input();name4.value="Saved 4";slot4.events.input();
await slot4.onsubmit({preventDefault(){}});
assert.equal(name3.value,"Draft 3");assert.equal(notice3.textContent,"Ungespeichert");assert.equal(notice4.textContent,"✓ Gespeichert");
assert.equal(calls.length,1);assert.equal(calls[0].url,"/api/slot");assert(calls[0].opts.body.startsWith("4\nSaved 4\n"));
await slot3.onsubmit({preventDefault(){}});assert.equal(notice3.textContent,"✓ Gespeichert");assert(calls[1].opts.body.startsWith("3\nDraft 3\n"));
console.log("PASS: save slot 4 preserves unsaved slot 3, individual success feedback, no refresh.");
})().catch(e=>{console.error(e);process.exit(1)});
