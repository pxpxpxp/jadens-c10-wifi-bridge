import {ESPLoader,Transport} from "./esptool-0.5.7.mjs";
import images from "./firmware.mjs";

const $=id=>document.getElementById(id);
const supported=isSecureContext && "serial" in navigator;
const ui={confirm:$("confirm"),flash:$("flash"),save:$("save"),status:$("status"),firmware:$("firmware"),ssid:$("ssid"),pass:$("pass")};
const encoder=new TextEncoder();
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
let busy=false;
function toggle() {
  ui.flash.disabled=!supported||busy||!ui.confirm.checked;
  ui.save.disabled=!supported||busy;
  ui.status.disabled=!supported||busy;
  ui.confirm.disabled=busy; ui.firmware.disabled=busy;
}
$("unsupported").hidden=supported;
ui.confirm.addEventListener("change",toggle);
toggle();
async function run(output,fn) {
  if(busy||!supported)return;
  busy=true;toggle();
  try { await fn(); }
  catch(e) {
    $(output).textContent=e?.name==="NotFoundError" ? "No USB port selected." : e instanceof SafeError ? e.message : "Could not communicate with the board. Check the USB data cable, close other serial apps, and try again.";
  } finally {busy=false;toggle();}
}
class SafeError extends Error {}
async function flashImage() {
  if(!ui.confirm.checked)return;
  const meta=images[ui.firmware.value];
  const port=await navigator.serial.requestPort();
  $("flash-log").textContent="";
  $("progress").value=0;
  $("flash-state").textContent="Checking the firmware and board…";
  const r=await fetch(new URL(meta.file,import.meta.url),{cache:"no-cache",credentials:"omit",redirect:"error"});
  if(!r.ok)throw new SafeError("Firmware download failed. No flash was written.");
  const bytes=new Uint8Array(await r.arrayBuffer());
  const sha=Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256",bytes)),x=>x.toString(16).padStart(2,"0")).join("");
  if(bytes.length!==meta.size||sha!==meta.sha)throw new SafeError("Firmware checksum failed. No flash was written.");
  let image="";
  for(let i=0;i<bytes.length;i+=8192)image+=String.fromCharCode(...bytes.subarray(i,i+8192));
  const transport=new Transport(port,false);
  const log=s=>{
    for(const line of String(s).split("\n")) {
      if(/^\s*MAC\s*:/iu.test(line))continue;
      $("flash-log").textContent=($("flash-log").textContent+line+"\n").slice(-12000);
    }
  };
  const loader=new ESPLoader({transport,baudrate:115200,romBaudrate:115200,terminal:{clean:()=>{},write:log,writeLine:log},debugLogging:false});
  try {
    await loader.main();
    if(loader.chip?.CHIP_NAME!=="ESP32-S3") throw new SafeError("Wrong chip. Only ESP32-S3 is supported; nothing was flashed.");
    if(await loader.getFlashSize()!==16384) throw new SafeError("Flash size is not confirmed as 16 MB. Nothing was flashed.");
    $("flash-state").textContent="ESP32-S3 / 16 MB confirmed. Writing firmware. Leave the cable connected.";
    await loader.writeFlash({
      fileArray:[{data:image,address:0}],flashSize:"keep",flashMode:"keep",flashFreq:"keep",eraseAll:false,compress:true,
      reportProgress:(_i,done,total)=>{$("progress").value=total ? Math.min(99,done/total*100) : 0;},
      calculateMD5Hash:actual=>{
        if(actual!==image)throw new SafeError("Firmware bytes changed before writing.");
        return meta.md5;
      }
    });
    $("progress").value=100;
    $("flash-state").textContent="Flash verified. Tap RESET to boot normally, then continue.";
  } finally {
    if(port.readable||port.writable) await transport.disconnect().catch(()=>{});
  }
}
ui.flash.addEventListener("click",()=>run("flash-state",flashImage));

function values() {
  const ssid=ui.ssid.value, pass=ui.pass.value;
  for(const [label,s,lo,hi] of [["Network name",ssid,1,32],["Password",pass,8,63]]) {
    if(encoder.encode(s).length<lo||encoder.encode(s).length>hi||/[\x00-\x1f\x7f]/u.test(s))
      throw new SafeError(label+" must be "+lo+"–"+hi+" UTF-8 bytes with no control characters.");
  }
  return {ssid,pass};
}
async function serialSession(port,fn) {
  await port.open({baudRate:115200});
  let reader,writer,pump;
  const lines=[];
  let fault=false, buffer="";
  try {
    await port.setSignals({dataTerminalReady:false,requestToSend:false}).catch(()=>{});
    reader=port.readable.getReader(); writer=port.writable.getWriter();
    pump=(async()=>{
      const dec=new TextDecoder();
      try {
        while(true) {
          const {value,done}=await reader.read();
          if(done)break;
          buffer+=dec.decode(value,{stream:true});
          let at;
          while((at=buffer.indexOf("\n"))>=0){
            lines.push(buffer.slice(0,at).trim()); buffer=buffer.slice(at+1);
            if(lines.length>200)lines.shift();
          }
          if(buffer.length>8192)buffer="";
        }
      } catch {fault=true;}
    })();
    const write=s=>writer.write(encoder.encode(s));
    const expect=async(predicate,message)=>{
      const deadline=performance.now()+5500;
      while(performance.now()<deadline&&!fault){
        const line=lines.shift();
        if(line!==undefined){if(predicate(line))return line;}
        else await sleep(35);
      }
      throw new SafeError(message);
    };
    await sleep(750);
    await fn(write,expect);
  } finally {
    if(reader){await reader.cancel().catch(()=>{});await pump;reader.releaseLock();}
    if(writer)writer.releaseLock();
    await port.close().catch(()=>{});
  }
}
$("wifi").addEventListener("submit",e=>{
  e.preventDefault();
  run("wifi-state",async()=>{
    const {ssid,pass}=values();
    ui.pass.value="";
    const port=await navigator.serial.requestPort();
    $("wifi-state").textContent="Checking that the bridge firmware is running…";
    await serialSession(port,async(write,expect)=>{
      await write("\nstatus\n");
      await expect(l=>l.includes("(bridge)"),"The Wi-Fi bridge did not answer. Boot normally, check the cable and choose the USB-UART port.");
      await write("ssid "+ssid+"\n");
      await expect(l=>l.includes("SSID staged"),"The board did not accept the network name.");
      await write("pass "+pass+"\n");
      await expect(l=>l.includes("Wi-Fi settings saved."),"The board did not confirm saving Wi-Fi. Check its serial status before retrying.");
    });
    $("wifi-state").textContent="Wi-Fi details saved. The board is rebooting; use Check the connection after it starts.";
  });
});
ui.status.addEventListener("click",()=>run("status-log",async()=>{
  const port=await navigator.serial.requestPort();
  $("status-log").textContent="Waiting for board status…";
  await serialSession(port,async(write,expect)=>{
    await write("\nstatus\n");
    const line=await expect(l=>/\((bridge|diagnostic)\) usb=(ready|unbound) Wi-Fi=(connected|offline) Bonjour=(active|inactive)/u.test(l),"No status received. Check USB-UART and press RESET without holding BOOT.");
    $("status-log").textContent=line;
    if(line.includes("Wi-Fi=connected")){
      const ip=await expect(l=>/^\d{1,3}(?:\.\d{1,3}){3}$/u.test(l),"").catch(()=>"");
      if(ip)$("status-log").textContent+="\nPrinter bridge IP: "+ip;
    }
  });
}));
