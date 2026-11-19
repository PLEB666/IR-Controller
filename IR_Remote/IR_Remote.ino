/*
  IR_Remote - step 3 (everyday use): web remote for the light.

  A web page (phone/PC on the same Wi-Fi) is the remote: tap a button to send it. It has two
  layouts, "Simple" (On/Off, brightness, Red/Green/Blue/White, effects) and "Full remote" (all
  24 buttons as on the original). Each button sends the saved button with the same name.
  /tools lists all saved buttons (send, delete), learns new ones like IR_Learn, sends a NEC code
  typed by hand and shows the log. It uses the same storage as IR_Learn and IR_Transmit, so
  everything saved there shows up here.

  Hardware (full breadboard, see the guide):
    GPIO2  -> 1 kOhm -> 2N2222A base     (IR333-A + 47 Ohm from 5V on the collector)
    GPIO3  <- TSOP38238 OUT              (TSOP powered from 3V3 - NOT 5V)

  Wi-Fi: copy secrets_example.h to secrets.h (same folder) and enter your network there.
  secrets.h is in .gitignore, so the password never goes to GitHub. Without secrets.h the
  ESP32 makes its own Wi-Fi network (AP_SSID below).

  Board: "ESP32C6 Dev Module". Serial Monitor: 115200 baud.
*/

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <stdarg.h>
#include "ir_common.h"
#include "web_page.h"
#include "tools_page.h"

// ============================ User settings ============================
#if __has_include("secrets.h")
#include "secrets.h"           // WIFI_SSID and WIFI_PASS of your 2.4 GHz network
#endif
#ifndef WIFI_SSID
#define WIFI_SSID ""           // no secrets.h: use the access point below
#endif
#ifndef WIFI_PASS
#define WIFI_PASS ""
#endif
#define AP_SSID   "IR-Remote"  // own Wi-Fi network, used when WIFI_SSID is empty or unreachable
#define AP_PASS   "irremote"   // at least 8 characters
#define HOSTNAME  "irremote"   // -> http://irremote.local

// With your Wi-Fi the remote always uses this address, so the page stays at http://192.168.178.41/.
// No other device may use it: reserve it for the remote in the router, or pick one outside the
// router's DHCP range. false = the router hands out the address (DHCP).
constexpr bool USE_FIXED_IP = true;
const IPAddress FIXED_IP(192, 168, 178, 41);
const IPAddress ROUTER_IP(192, 168, 178, 1);  // gateway, also asked for names (DNS)
const IPAddress SUBNET_MASK(255, 255, 255, 0);
// =======================================================================

constexpr int LOG_LINES = 15;

WebServer server(80);
ir::Code lastCode;     // last code received from a remote (or typed on the web page)
uint32_t lastSeq = 0;  // increments on every new code, lets the page notice new codes
bool irReady = false;

String logLines[LOG_LINES];
int logHead = 0, logCount = 0;

// ------------------------------------------------------------------ helpers

void logMsg(const char *fmt, ...) {
  char msg[160];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof msg, fmt, ap);
  va_end(ap);
  char line[180];
  snprintf(line, sizeof line, "[%5lus] %s", (unsigned long)(millis() / 1000), msg);
  Serial.println(line);
  logLines[logHead] = line;
  logHead = (logHead + 1) % LOG_LINES;
  if (logCount < LOG_LINES) logCount++;
}

String jsonEscape(const char *s) {
  String out;
  out.reserve(strlen(s) + 8);
  for (; *s; s++) {
    char c = *s;
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if ((uint8_t)c < 0x20) {
      char esc[8];
      snprintf(esc, sizeof esc, "\\u%04x", (unsigned)c);
      out += esc;
    } else {
      out += c;
    }
  }
  return out;
}

const char *matchName(const ir::Code &c) {
  int slot = c.type == ir::CODE_NONE ? -1 : ir::findButton(c);
  return slot >= 0 ? ir::buttons[slot].name : "";
}

void processReception() {
  ir::Code c;
  switch (ir::poll(c)) {
    case ir::Rx::EchoMatch:
      logMsg("Loopback OK - the receiver saw our own signal");
      break;
    case ir::Rx::NewCode: {
      lastCode = c;
      lastSeq++;
      const char *match = matchName(c);
      logMsg("Received %s%s%s%s", ir::describe(c).c_str(), *match ? " (saved as \"" : "", match, *match ? "\")" : "");
      ir::printDetails(Serial, c);
      break;
    }
    default:
      break;
  }
}

// ------------------------------------------------------------------ web server

void sendJson(int status, const String &body) { server.send(status, "application/json", body); }

void replyOk() { sendJson(200, "{\"ok\":true}"); }

void replyError(int status, const char *msg) {
  sendJson(status, String("{\"ok\":false,\"msg\":\"") + jsonEscape(msg) + "\"}");
}

int buttonArg() {
  if (!server.hasArg("id")) {
    replyError(400, "Missing button id");
    return -1;
  }
  long i = server.arg("id").toInt();
  if (i < 0 || i >= ir::MAX_BUTTONS || !ir::used[i]) {
    replyError(404, "Unknown button");
    return -1;
  }
  return (int)i;
}

void handleState() {
  bool ap = WiFi.getMode() == WIFI_AP;
  String j;
  j.reserve(3072);
  j += "{\"mode\":\"";
  j += ap ? "Access point" : "Wi-Fi";
  j += "\",\"ip\":\"";
  j += (ap ? WiFi.softAPIP() : WiFi.localIP()).toString();
  j += "\",\"last\":{\"seq\":";
  j += (unsigned long)lastSeq;
  j += ",\"desc\":\"";
  j += jsonEscape(ir::describe(lastCode).c_str());
  j += "\",\"match\":\"";
  j += jsonEscape(matchName(lastCode));
  j += "\"},\"buttons\":[";
  bool first = true;
  for (int i = 0; i < ir::MAX_BUTTONS; i++) {
    if (!ir::used[i]) continue;
    if (!first) j += ',';
    first = false;
    j += "{\"id\":";
    j += i;
    j += ",\"name\":\"";
    j += jsonEscape(ir::buttons[i].name);
    j += "\",\"desc\":\"";
    j += jsonEscape(ir::describe(ir::buttons[i].code).c_str());
    j += "\"}";
  }
  j += "],\"log\":[";
  for (int k = 0; k < logCount; k++) {
    int idx = (logHead - logCount + k + LOG_LINES) % LOG_LINES;
    if (k) j += ',';
    j += '"';
    j += jsonEscape(logLines[idx].c_str());
    j += '"';
  }
  j += "]}";
  sendJson(200, j);
}

void handleSend() {
  int i = buttonArg();
  if (i < 0) return;
  if (!ir::send(ir::buttons[i].code)) return replyError(500, "IR transmit failed");
  logMsg("Sent \"%s\"", ir::buttons[i].name);
  replyOk();
}

void handleSave() {
  if (lastCode.type == ir::CODE_NONE) return replyError(400, "Nothing received yet - press a button on the remote first");
  if (server.hasArg("seq") && (uint32_t)server.arg("seq").toInt() != lastSeq)
    return replyError(409, "A newer code just arrived - check it and press Save again");
  int slot = ir::addButton(server.arg("name").c_str(), lastCode);
  if (slot == -1) return replyError(507, "All 40 button slots are used - delete one first");
  if (slot < 0) return replyError(507, "Flash storage is full - delete some buttons");
  logMsg("Saved \"%s\" (%s)", ir::buttons[slot].name, ir::describe(ir::buttons[slot].code).c_str());
  replyOk();
}

void handleDelete() {
  int i = buttonArg();
  if (i < 0) return;
  logMsg("Deleted \"%s\"", ir::buttons[i].name);
  ir::deleteButton(i);
  replyOk();
}

// Send a NEC code typed on the page: addr = 8-bit (00-FF) or extended 16-bit (0100-FFFF), cmd = 00-FF.
void handleNec() {
  String a = server.arg("addr"), c = server.arg("cmd");
  a.trim();
  c.trim();
  char *end;
  unsigned long addr = strtoul(a.c_str(), &end, 16);
  if (a.isEmpty() || *end || addr > 0xFFFF) return replyError(400, "Address must be hex: 00-FF (or 16-bit 0100-FFFF)");
  unsigned long cmd = strtoul(c.c_str(), &end, 16);
  if (c.isEmpty() || *end || cmd > 0xFF) return replyError(400, "Command must be hex: 00-FF");

  ir::Code code = ir::makeNEC(addr, cmd);
  if (!ir::send(code)) return replyError(500, "IR transmit failed");
  lastCode = code;  // so it can be saved under "Learn a button"
  lastSeq++;
  logMsg("Sent typed code %s", ir::describe(code).c_str());
  replyOk();
}

void startNetwork() {
  WiFi.setHostname(HOSTNAME);
  bool connected = false;
  if (strlen(WIFI_SSID) > 0) {
    WiFi.mode(WIFI_STA);
    if (USE_FIXED_IP && !WiFi.config(FIXED_IP, ROUTER_IP, SUBNET_MASK, ROUTER_IP))
      logMsg("The fixed address could not be set - the router gives one instead");
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.printf("Connecting to Wi-Fi \"%s\"", WIFI_SSID);
    for (uint32_t t0 = millis(); WiFi.status() != WL_CONNECTED && millis() - t0 < 20000;) {
      delay(250);
      Serial.print('.');
    }
    Serial.println();
    connected = WiFi.status() == WL_CONNECTED;
    if (connected) {
      logMsg("Wi-Fi connected - open http://%s  or  http://%s.local", WiFi.localIP().toString().c_str(), HOSTNAME);
    } else {
      logMsg("Wi-Fi \"%s\" not reachable - starting own access point", WIFI_SSID);
      WiFi.disconnect(true);
    }
  }
  if (!connected) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
    logMsg("Join Wi-Fi \"%s\" (password \"%s\") and open http://%s", AP_SSID, AP_PASS,
           WiFi.softAPIP().toString().c_str());
  }
  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);

  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/tools", HTTP_GET, [] { server.send_P(200, "text/html", TOOLS_HTML); });
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/send", HTTP_POST, handleSend);
  server.on("/api/save", HTTP_POST, handleSave);
  server.on("/api/delete", HTTP_POST, handleDelete);
  server.on("/api/nec", HTTP_POST, handleNec);
  server.onNotFound([] { server.send(404, "text/plain", "Not found"); });
  server.begin();
}

// ------------------------------------------------------------------ main

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println("=== ESP32-C6 IR Remote (web) ===");
  Serial.printf("IR LED (via 2N2222A): GPIO%d    IR receiver (TSOP38238): GPIO%d\n", IR_TX_PIN, IR_RX_PIN);

  memset(&lastCode, 0, sizeof lastCode);
  if (!ir::storageBegin()) logMsg("ERROR: could not open flash storage");
  logMsg("Loaded %d saved button(s)", ir::loadButtons());

  bool rxOk = ir::beginReceiver(), txOk = ir::beginTransmitter();
  if (!rxOk) logMsg("ERROR: could not start the IR receiver on GPIO%d", IR_RX_PIN);
  if (!txOk) logMsg("ERROR: could not start the IR transmitter on GPIO%d", IR_TX_PIN);
  irReady = rxOk && txOk;
  if (irReady) logMsg("IR ready - press a button on the original remote to see its code");
  startNetwork();
}

void loop() {
  server.handleClient();
  if (irReady) processReception();
  delay(2);
}
