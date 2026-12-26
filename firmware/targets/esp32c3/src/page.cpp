#include "page.h"
#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>
#include "profiles_gen.h"
#include "storage.h"
using namespace sanket;
namespace page {
namespace {
WebServer web(80);
Sanket* box = nullptr;
ChipHal* chip = nullptr;
bool on = false, handlers = false;
uint32_t until = 0;

void home() {
  const auto& s = storage::settings();
  String h = F("<!doctype html><meta name=viewport content='width=device-width'><title>SANKET</title><style>body{font:18px sans-serif;margin:16px;max-width:30em}"
               "select,input,button{font-size:18px;padding:10px;width:100%;margin:6px 0;box-sizing:border-box}li{margin:6px 0}</style><h1>SANKET fitting</h1><form method=post action=/save><label>Vehicle type<select name=v>");
  for (int i = 0; i < kProfileCount; i++) h += "<option value=" + String(i) + (i == s.vehicle ? " selected>" : ">") + kProfiles[i].name + "</option>";
  h += F("</select></label><label>Vehicle number<input name=n maxlength=15 pattern='[A-Za-z0-9 ]*' value='");
  h += s.number;
  h += F("'></label><label>Language<select name=l><option value=hi>Hindi</option></select></label><button>Save and restart</button></form><h2>Self-test</h2><p>Watch the lamps and listen.</p><button onclick=\"fetch('/test',{method:'POST'})\">Start the test</button><ul id=r></ul>"
         "<form method=post action=/seal><button id=s disabled>All good. Finish fitting</button></form><script>const N=['Left lamp','Right lamp','Sound','GPS','Radio'];setInterval(async()=>{const d=await(await fetch('/state')).json();"
         "r.innerHTML=N.map((n,i)=>'<li>'+n+': '+((d.passed>>i&1)?'OK':d.running?'...':'not passed')+'</li>').join('');s.disabled=d.passed!=31},1000)</script>");
  web.send(200, "text/html", h);
}
void save() {
  auto& s = storage::settings();
  const int v = web.arg("v").toInt();
  if (v < 0 || v >= kProfileCount) { web.send(400, "text/plain", "Unknown vehicle type"); return; }
  s.vehicle = uint8_t(v);
  size_t k = 0;
  for (char c : web.arg("n")) if ((isalnum(c) || c == ' ') && k < sizeof s.number - 1) s.number[k++] = c;       // letters and digits only
  s.number[k] = 0;
  storage::save();
  web.send(200, "text/html", F("<meta http-equiv=refresh content='6;url=/'>Saved. Restarting."));
  delay(300);
  ESP.restart();
}
}  // namespace

void open(Sanket& b, ChipHal& h) {
  box = &b; chip = &h;
  const String name = "SANKET-" + String(uint32_t(ESP.getEfuseMac() >> 24) & 0xFFFF, HEX);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(name.c_str(), storage::settings().wifiPass);
  if (!handlers) {
    handlers = true;
    web.on("/", home);
    web.on("/save", HTTP_POST, save);
    web.on("/test", HTTP_POST, [] { chip->calibrateLamps(); box->startSelfTest(); web.send(200, "text/plain", "ok"); });
    web.on("/state", [] { const Status& s = box->status(); web.send(200, "application/json", "{\"passed\":" + String(s.selfTestPassed) + ",\"running\":" + (s.selfTestRunning ? "true" : "false") + "}"); });
    web.on("/seal", HTTP_POST, [] {
      if (box->status().selfTestPassed != TEST_ALL) { web.send(409, "text/plain", "The self-test has not passed yet"); return; }
      storage::settings().fitted = true; storage::save();
      web.send(200, "text/plain", "Finished. This page will not open again by itself.");
      until = millis() + 5000;
    });
  }
  web.begin();
  on = true; until = millis() + 600000;
  Serial.printf("Wi-Fi %s password %s, open http://192.168.4.1 (10 minutes)\n", name.c_str(), storage::settings().wifiPass);
}
void serve() {
  if (!on) return;
  web.handleClient();
  if (int32_t(millis() - until) > 0) { on = false; web.stop(); WiFi.softAPdisconnect(true); WiFi.mode(WIFI_OFF); Serial.println("Wi-Fi closed"); }
}
bool isOpen() { return on; }
}  // namespace page
