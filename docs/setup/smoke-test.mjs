import assert from "node:assert/strict";
import {createHash} from "node:crypto";
import {readFile} from "node:fs/promises";
import {fileURLToPath, pathToFileURL} from "node:url";
const dir=process.argv[2] ?? fileURLToPath(new URL(".", import.meta.url));
const files=(await import(pathToFileURL(dir+"/firmware.mjs"))).default;
for(const spec of Object.values(files)){
 const data=await readFile(dir+"/"+spec.file);
 assert.equal(data.length,spec.size);
 for(const type of ["sha256","md5"]) assert.equal(createHash(type).update(data).digest("hex"), spec[type==="sha256"?"sha":"md5"]);
}
const elements=new Map;
globalThis.document={getElementById(id){if(!elements.has(id))elements.set(id,{value:"",textContent:"",addEventListener(e,cb){this[e]=cb;}});return elements.get(id);}};
globalThis.isSecureContext=true;
let serialWrites=[];
Object.defineProperty(navigator,"serial",{value:{async requestPort(){
 let channel;
 return {async open(){
  this.readable=new ReadableStream({start(c){channel=c;}});
  this.writable=new WritableStream({write(chunk){
   const text=new TextDecoder().decode(chunk);
   serialWrites.push(text);
   const reply=text.includes("status")?"Test (bridge) usb=ready Wi-Fi=connected Bonjour=active\n192.0.2.11\n":text.startsWith("ssid ")?"SSID staged\n":text.startsWith("pass ")?"Wi-Fi settings saved.\n":"";
   channel.enqueue(new TextEncoder().encode(reply));
  }});
 },async setSignals(){},async close(){}};
}}});
await import(pathToFileURL(dir+"/setup.mjs"));
const el=id=>elements.get(id);
assert.equal(el("flash").disabled,true);
el("confirm").checked=true;el("confirm").change();
assert.equal(el("flash").disabled,false);
el("ssid").value="Network test";
el("pass").value="password-example";
el("wifi").submit({preventDefault(){}});
await new Promise(r=>setTimeout(r,950));
assert.match(el("wifi-state").textContent,/details saved/);
assert.equal(el("pass").value,"");
assert.deepEqual(serialWrites,["\nstatus\n","ssid Network test\n","pass password-example\n"]);
assert(!el("wifi-state").textContent.includes("password-example"));
el("status").click();
await new Promise(r=>setTimeout(r,950));
assert.match(el("status-log").textContent,/192\.0\.2\.11/);
console.log("firmware SHA/MD5 and mocked Web Serial provisioning/status passed");
