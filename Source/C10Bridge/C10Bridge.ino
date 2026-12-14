#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <EspUsbHost.h>
#include <atomic>
#include <cerrno>
#include <lwip/sockets.h>
#include "C10Policy.h"

#ifndef C10_DIAGNOSTICS
#define C10_DIAGNOSTICS 0
#endif

// FNK0085: the onboard USB-UART bridge remains separate from the USB-OTG PHY.
static HardwareSerial &debug = Serial0;
static EspUsbHost usb;
static Preferences nvs;
static NetworkServer server(9100);
static NetworkClient peer;
static bool networkReady=false;
static bool browsing=false;
static char hostname[32];
static constexpr char PrinterName[] = "JADENS C10";
static constexpr char Service[] = "pdl-datastream";
static std::atomic<uint8_t> printerAddress{0};
static std::atomic<uint32_t> printerEpoch{0};
static uint32_t jobEpoch=0;
static uint32_t quarantineEpoch=0;
static uint8_t jobAddress=0;
static uint32_t lastInput=0;
static size_t received=0;
static uint8_t block[c10::Block];
static String pendingSsid;
static String configLine;
static bool discardLine=false;

static void readUsb(const EspUsbHostDeviceInfo &device) {
  // Do not log serial numbers or print payloads.
  debug.printf("USB vid=%04x pid=%04x deviceClass=%02x product=%s\n",
    device.vid,device.pid,device.deviceClass,device.product);
  EspUsbHostInterfaceInfo ifaces[12]{};
  EspUsbHostEndpointInfo endpoints[20]{};
  const size_t ni=usb.getInterfaces(device.address,ifaces,12);
  const size_t ne=usb.getEndpoints(device.address,endpoints,20);
  for (size_t i=0;i<ni;++i)
    debug.printf("  if=%u alt=%u class=%02x subclass=%02x protocol=%02x\n",
      ifaces[i].number,ifaces[i].alternate,ifaces[i].interfaceClass,
      ifaces[i].interfaceSubClass,ifaces[i].interfaceProtocol);
  for (size_t i=0;i<ne;++i)
    debug.printf("  ep=%02x if=%u attrs=%02x mps=%u\n",
      endpoints[i].address,endpoints[i].interfaceNumber,endpoints[i].attributes,
      endpoints[i].maxPacketSize);
  if (C10_DIAGNOSTICS) return;
  if (!c10::expectedDevice(device.vid, device.pid, device.product)) {
    debug.println("Not bound: USB device ID and product string don't identify a supported C10. Use the diagnostics build or 'status'.");
    return;
  }
  if (printerAddress.load()) return;
  for (size_t i=0;i<ni;++i) {
    const auto &iface=ifaces[i];
    if (!c10::printerInterface(iface.interfaceClass,iface.interfaceSubClass,
        iface.interfaceProtocol,iface.alternate)) continue;
    bool bulk=false;
    for (size_t j=0;j<ne;++j)
      if (endpoints[j].interfaceNumber==iface.number &&
          c10::bulkOut(endpoints[j].address,endpoints[j].attributes)) bulk=true;
    if (!bulk) continue;
    if (!usb.vendorOpen(device.address,iface.number,ESP_USB_HOST_VENDOR_READ_ON_DEMAND)) continue;
    if (!usb.vendorWriteQueueBegin(2,c10::Block,device.address)) {
      debug.println("Cannot allocate the printer's USB transfer queue."); return;
    }
    usb.vendorSetAutoZlp(true,device.address);
    printerEpoch.fetch_add(1);
    printerAddress.store(device.address);
    debug.println("C10 printer interface ready.");
    return;
  }
  debug.println("No supported USB Printer Class bulk interface. CDC/vendor variants are not forwarded by this build.");
}

static void configureWifi() {
  String ssid=nvs.getString("ssid","");
  if (!ssid.length() || C10_DIAGNOSTICS) return;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(hostname);
  WiFi.setAutoReconnect(true);
  const String pass=nvs.getString("password","");
  WiFi.begin(ssid.c_str(),pass.c_str());
}
static void handleLine(const String &line) {
  if (line=="status") {
    debug.printf("Freenove FNK0085B/C10 beta 0.1.2 (%s) usb=%s Wi-Fi=%s Bonjour=%s\n",
      C10_DIAGNOSTICS ? "diagnostic" : "bridge",
      printerAddress.load()?"ready":"unbound",
      WiFi.status()==WL_CONNECTED?"connected":"offline", browsing?"active":"inactive");
    if (networkReady) debug.println(WiFi.localIP());
    if (C10_DIAGNOSTICS) debug.println("This image does not join Wi-Fi or accept print jobs.");
    return;
  }
  if (C10_DIAGNOSTICS) return;
  if (line.startsWith("ssid ")) {
    pendingSsid=line.substring(5);
    if (!pendingSsid.length() || pendingSsid.length()>32) {
      pendingSsid=""; debug.println("Invalid SSID length."); return;
    }
    debug.println("SSID staged; send password separately over USB.");
    return;
  }
  if (line.startsWith("pass ") && pendingSsid.length()) {
    const String pass=line.substring(5);
    if (pass.length()<8 || pass.length()>63) {
      debug.println("Expected an 8–63 byte Wi-Fi password."); return;
    }
    if (nvs.putString("password",pass)!=pass.length() || nvs.putString("ssid",pendingSsid)!=pendingSsid.length()) {
      debug.println("Could not save credentials. Run 'forget', then try again."); return;
    }
    pendingSsid="";
    debug.println("Wi-Fi settings saved. Rebooting.");
    delay(200); ESP.restart();
    return;
  }
  if (line=="forget") {
    if (!nvs.clear()) {debug.println("Could not clear credentials."); return;}
    debug.println("Wi-Fi settings cleared. Rebooting.");
    delay(200); ESP.restart();
    return;
  }
  debug.println("Commands: status, ssid <network>, pass <password>, forget");
}

static void serialInput() {
  while (debug.available()) {
    const int c=debug.read();
    if (c=='\r' || c=='\n') {
      if (!discardLine && configLine.length()) handleLine(configLine);
      configLine=""; discardLine=false;
    } else if (!discardLine && c>=32) {
      if (configLine.length()<104) configLine+=char(c);
      else {configLine=""; discardLine=true;}
    }
  }
}
static void advertise() {
  if (!MDNS.begin(hostname)) return;
  MDNS.setInstanceName(PrinterName);
  MDNS.addService(Service,"tcp",9100);
  MDNS.addServiceTxt(Service,"tcp","txtvers","1");
  MDNS.addServiceTxt(Service,"tcp","ty",PrinterName);
  MDNS.addServiceTxt(Service,"tcp","usb_MFG","Beeprt");
  MDNS.addServiceTxt(Service,"tcp","usb_MDL","BY-C10");
  // No AirPrint/IPP or generic PDF capability is advertised.
  browsing=true;
}
static void finishJob(bool ok, const char *detail) {
  if (!ok && jobAddress && received && jobEpoch==printerEpoch.load()) {
    quarantineEpoch=jobEpoch;
    debug.println("Reconnect the printer USB cable before the next job. A partial job will not be retried here.");
  }
  if (!ok && peer.fd()>=0) {
    linger reset{1,0};
    setsockopt(peer.fd(),SOL_SOCKET,SO_LINGER,&reset,sizeof(reset));
  }
  peer.stop();
  debug.printf("Job %s: %u bytes accepted (%s).\n",ok?"forwarded":"aborted",(unsigned)received,detail);
  jobAddress=0; received=0;
}

static void networkStep() {
  const bool online=WiFi.status()==WL_CONNECTED;
  const uint8_t addr=(quarantineEpoch && quarantineEpoch==printerEpoch.load()) ? 0 : printerAddress.load();
  if (!online) {
    if (jobAddress) finishJob(false,"Wi-Fi disconnected");
    if (browsing) {MDNS.end(); browsing=false;}
    if (networkReady) {server.end(); networkReady=false;}
    return;
  }
  if (!networkReady) {
    server.begin();
    networkReady=true;
    debug.print("Wi-Fi address: "); debug.println(WiFi.localIP());
  }
  if (addr && !browsing) advertise();
  if (!addr && browsing) {MDNS.end(); browsing=false;}

  if (!jobAddress) {
    peer=server.accept();
    if (!peer) return;
    if (!addr || addr!=printerAddress.load()) {
      finishJob(false,"printer not present"); return;
    }
    jobAddress=addr; jobEpoch=printerEpoch.load(); lastInput=millis(); received=0;
    usb.vendorWriteStatsReset(jobAddress);
  }
  if (jobAddress!=printerAddress.load() || jobEpoch!=printerEpoch.load()) {
    finishJob(false,"USB printer disconnected"); return;
  }
  const int ready=peer.available();
  if (ready>0) {
    if (usb.vendorWriteQueueFree(jobAddress)==0) {
      if (c10::expired(millis(),lastInput)) finishJob(false,"USB printer stalled");
      return;
    }
    const int amount=peer.read(block,min(size_t(ready),sizeof(block)));
    if (amount<=0) return;
    if (!c10::jobFits(received,size_t(amount)) ||
        !usb.vendorWriteAsync(block,size_t(amount),jobAddress)) {
      finishJob(false,"USB write rejected or job too large"); return;
    }
    received+=size_t(amount); lastInput=millis();
    if (usb.vendorWriteStats(jobAddress).errors) finishJob(false,"USB transfer error");
    return;
  }
  uint8_t probe=0;
  const int probeResult=recv(peer.fd(),&probe,1,MSG_PEEK | MSG_DONTWAIT);
  const int probeError=errno;
  if (probeResult==0) {
    const bool drained=usb.vendorWriteFlush(10000,jobAddress);
    const auto stats=usb.vendorWriteStats(jobAddress);
    const bool ok=drained && received==stats.bytes && stats.errors==0 &&
                  jobAddress==printerAddress.load() && jobEpoch==printerEpoch.load();
    finishJob(ok,ok?"USB transfer complete; paper output not confirmed":"USB did not confirm all bytes");
    return;
  }
  if (probeResult<0 && probeError!=EAGAIN && probeError!=EWOULDBLOCK && probeError!=EINTR) {
    finishJob(false,"network socket error"); return;
  }
  if (c10::expired(millis(),lastInput)) finishJob(false,"network idle timeout");
}
void setup() {
  debug.begin(115200);
  delay(200);
  debug.printf("Freenove FNK0085B / C10 beta 0.1.2 [%s]\n",C10_DIAGNOSTICS?"USB scan":"Wi-Fi print bridge");
  usb.onDeviceConnected(readUsb);
  usb.onDeviceDisconnected([](const EspUsbHostDeviceInfo &d){
    if (printerAddress.load()==d.address) {
      printerAddress.store(0);
      printerEpoch.fetch_add(1);
      debug.println("C10 USB detached.");
    }
  });
  if (!usb.begin()) debug.println("USB host initialization failed. Check the build and OTG connection.");
  if (C10_DIAGNOSTICS) return;
  nvs.begin("c10bridge",false);
  snprintf(hostname,sizeof(hostname),"jadens-c10-%06lx",(unsigned long)(ESP.getEfuseMac() & 0xffffff));
  configureWifi();
  debug.println("Use 'status' or provision Wi-Fi over USB-UART.");
}
void loop() {
  serialInput();
  if (!C10_DIAGNOSTICS) networkStep();
  delay(2);
}
