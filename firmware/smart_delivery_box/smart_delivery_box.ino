/*
  Smart Delivery Box — ESP32 firmware
  -----------------------------------
  - Creates its own Wi-Fi network (Access Point): SmartLock_AP / 12345678
  - Serves the control page at http://192.168.4.1
  - GET /unlock  -> servo to 90°, latch opens,  sends "UNLOCK" to the laptop
  - GET /lock    -> servo to 0°,  latch closes, sends "LOCK"   to the laptop
  - GET /status  -> JSON: {"locked":true,"face":"NOFACE","clients":1,"uptime":123}
  - Reads "FACE" / "NOFACE" from the laptop (design.py) over USB serial

  Board:   ESP32 Dev Module (Arduino IDE, "esp32 by Espressif Systems")
  Library: ESP32Servo (Kevin Harrington)
  Wiring:  servo signal -> GPIO 13, servo red -> 5V/VIN, servo brown -> GND
           (see hardware/WIRING.md)

  Serial (115200 baud) is shared: commands for the laptop are sent on their
  own line (UNLOCK / LOCK). Every other line starts with "# " so design.py
  ignores it, and it still shows up in the Arduino Serial Monitor.
*/

#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>

// ---------- settings ----------
const char *AP_SSID = "SmartLock_AP";
const char *AP_PASSWORD = "12345678";   // at least 8 characters; change before real use

const int SERVO_PIN = 13;
const int LOCKED_ANGLE = 0;
const int UNLOCKED_ANGLE = 90;

// ---------- state ----------
WebServer server(80);
Servo latch;
bool isLocked = true;
String faceStatus = "UNKNOWN";   // FACE, NOFACE, or UNKNOWN until the laptop reports
String serialBuffer;

// ---------- control page (same look as the original phone page) ----------
const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Smart Delivery Lock</title>
<style>
  body { margin: 0; min-height: 100vh; background: #0f172a; color: #e2e8f0;
         font-family: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
         display: flex; flex-direction: column; align-items: center; padding: 48px 20px; box-sizing: border-box; }
  h1 { color: #38bdf8; text-align: center; font-size: 2rem; line-height: 1.2; margin: 0 0 36px; }
  button { width: min(320px, 90vw); padding: 22px; margin: 12px 0; border: 0; border-radius: 14px;
           font-size: 1.7rem; color: #fff; cursor: pointer; }
  button:active { transform: scale(0.98); }
  button:disabled { opacity: .6; }
  .lock { background: #ef4444; }
  .unlock { background: #22c55e; }
  #status { color: #facc15; font-size: 1.3rem; margin: 28px 0 8px; text-align: center; }
  #face { color: #94a3b8; margin-bottom: 24px; text-align: center; }
  #logs { width: min(380px, 92vw); height: 220px; overflow-y: auto; background: #1e293b;
          border-radius: 12px; padding: 14px 16px; box-sizing: border-box; font-size: .95rem; line-height: 1.45; }
  #logs strong { display: block; margin-bottom: 6px; color: #cbd5e1; }
</style>
</head>
<body>
  <h1>&#x1F6AA; Smart Delivery Lock System</h1>
  <button class="lock" onclick="send('lock')">Lock &#x1F512;</button>
  <button class="unlock" onclick="send('unlock')">Unlock &#x1F513;</button>
  <div id="status">Checking lock&hellip;</div>
  <div id="face"></div>
  <div id="logs"><strong>System Logs:</strong><div id="lines"></div></div>
<script>
  function stamp() { return new Date().toLocaleTimeString([], { hour12: false }); }
  function log(msg) {
    var d = document.createElement('div');
    d.textContent = '[' + stamp() + '] ' + msg;
    var lines = document.getElementById('lines');
    lines.insertBefore(d, lines.firstChild);
  }
  function show(locked) {
    document.getElementById('status').textContent =
      'Lock is currently ' + (locked ? 'Locked \u{1F512}' : 'Unlocked \u{1F513}');
  }
  function showFace(face) {
    var text = { FACE: '\u{1F464} Someone is at the box', NOFACE: 'No one at the box', UNKNOWN: '' };
    document.getElementById('face').textContent = text[face] || '';
  }
  function setBusy(b) { document.querySelectorAll('button').forEach(function (x) { x.disabled = b; }); }

  function send(cmd) {
    log('\u{1F6F0}\u{FE0F} Sending ' + cmd.toUpperCase() + ' command...');
    setBusy(true);
    fetch('/' + cmd)
      .then(function (r) { if (!r.ok) throw new Error('HTTP ' + r.status); return r.json(); })
      .then(function (s) {
        show(s.locked);
        showFace(s.face);
        log('\u{1F4E1} Device responded: ' + (s.locked ? 'Locked \u{1F512}' : 'Unlocked \u{1F513}'));
      })
      .catch(function (e) { log('\u{26A0}\u{FE0F} No response from the box (' + e.message + ')'); })
      .finally(function () { setBusy(false); });
  }

  var lastFace = null;
  function poll() {
    fetch('/status').then(function (r) { return r.json(); }).then(function (s) {
      show(s.locked);
      showFace(s.face);
      if (lastFace !== null && s.face !== lastFace && s.face !== 'UNKNOWN') {
        log(s.face === 'FACE' ? '\u{1F464} Face detected at the box' : 'Face left the camera view');
      }
      lastFace = s.face;
    }).catch(function () { document.getElementById('status').textContent = 'Box not reachable'; });
  }
  poll();
  setInterval(poll, 2000);
</script>
</body>
</html>
)rawliteral";

// ---------- helpers ----------
void logLine(const String &msg) {
  Serial.print("# ");   // design.py ignores lines that aren't exactly UNLOCK / LOCK
  Serial.println(msg);
}

String statusJson() {
  String json = "{\"locked\":";
  json += isLocked ? "true" : "false";
  json += ",\"face\":\"" + faceStatus + "\"";
  json += ",\"clients\":" + String(WiFi.softAPgetStationNum());
  json += ",\"uptime\":" + String(millis() / 1000);
  json += "}";
  return json;
}

void sendJson(int code, const String &body) {
  server.sendHeader("Access-Control-Allow-Origin", "*");   // lets smart.html call the box too
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", body);
}

void setLock(bool lock) {
  isLocked = lock;
  latch.write(lock ? LOCKED_ANGLE : UNLOCKED_ANGLE);
  Serial.println(lock ? "LOCK" : "UNLOCK");     // command for the laptop (design.py)
  if (lock) faceStatus = "UNKNOWN";             // camera stops when the box locks
  logLine(lock ? "Latch closed (0 deg)" : "Latch open (90 deg)");
}

// ---------- HTTP handlers ----------
void handleRoot() { server.send_P(200, "text/html", PAGE); }
void handleUnlock() { setLock(false); sendJson(200, statusJson()); }
void handleLock() { setLock(true); sendJson(200, statusJson()); }
void handleStatus() { sendJson(200, statusJson()); }
void handleNotFound() { sendJson(404, "{\"error\":\"not found\"}"); }

// ---------- messages from the laptop ----------
void readSerial() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      serialBuffer.trim();
      serialBuffer.toUpperCase();
      if (serialBuffer == "FACE" || serialBuffer == "NOFACE") {
        faceStatus = serialBuffer;
        logLine("Camera reports " + faceStatus);
      }
      serialBuffer = "";
    } else if (serialBuffer.length() < 32) {
      serialBuffer += c;
    }
  }
}

// ---------- setup and loop ----------
void setup() {
  Serial.begin(115200);
  delay(200);

  // Servo: 50 Hz, pulse range for SG90 / MG90
  ESP32PWM::allocateTimer(0);
  latch.setPeriodHertz(50);
  latch.attach(SERVO_PIN, 500, 2400);
  latch.write(LOCKED_ANGLE);   // start locked

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  logLine("Wi-Fi network: " + String(AP_SSID));
  logLine("Open http://" + WiFi.softAPIP().toString());

  server.on("/", HTTP_GET, handleRoot);
  server.on("/unlock", HTTP_GET, handleUnlock);
  server.on("/lock", HTTP_GET, handleLock);
  server.on("/status", HTTP_GET, handleStatus);
  server.onNotFound(handleNotFound);
  server.begin();
  logLine("Ready. Box is locked.");
}

void loop() {
  server.handleClient();
  readSerial();
}
