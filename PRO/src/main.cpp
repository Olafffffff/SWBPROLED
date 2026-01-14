#include <WiFi.h>
#include <WebServer.h>
#include <Adafruit_NeoPixel.h>
#include <Preferences.h>

#define LED_PIN     4
#define LED_COUNT   8

const char* ssid = "ESP32_LED_AP";
const char* password = "12345678";

WebServer server(80);
Preferences prefs;
Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

bool systemRunning = true;

struct LedConfig {
  uint8_t r, g, b;
  uint16_t blinkSpeed;
  unsigned long lastToggle;
  bool state;
};

LedConfig leds[LED_COUNT];

const char webpage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<title>ESP32 LED</title>
<style>
body { font-family: Arial; background:#111; color:#fff; }
.card { background:#222; padding:10px; margin:10px; border-radius:8px; }
button { margin:5px; padding:10px; }
</style>
</head>
<body>

<h2>Sterowanie LED</h2>

<button onclick="start()"> START</button>
<button onclick="stop()"> STOP</button>
<button onclick="resetAll()"> RESET</button>

<div id="leds"></div>

<script>
for(let i=0;i<8;i++){
  document.getElementById("leds").innerHTML += `
  <div class="card">
    <h3>LED ${i+1}</h3>
    Kolor:
    <input type="color" onchange="setColor(${i}, this.value)">
    <br>
    Miganie (ms):
    <input type="range" min="0" max="2000" value="0"
      oninput="setBlink(${i}, this.value)">
  </div>`;
}

function setColor(id, color){
  let r = parseInt(color.substr(1,2),16);
  let g = parseInt(color.substr(3,2),16);
  let b = parseInt(color.substr(5,2),16);
  fetch(`/set?led=${id}&r=${r}&g=${g}&b=${b}`);
}

function setBlink(id, speed){
  fetch(`/blink?led=${id}&speed=${speed}`);
}

function start(){ fetch('/start'); }
function stop(){ fetch('/stop'); }
function resetAll(){ fetch('/reset').then(()=>location.reload()); }
</script>

</body>
</html>
)rawliteral";

void loadSettings() {
  prefs.begin("leds", true);
  systemRunning = prefs.getBool("run", true);
  for (int i = 0; i < LED_COUNT; i++) {
    leds[i].r = prefs.getUChar(("r"+String(i)).c_str(), 0);
    leds[i].g = prefs.getUChar(("g"+String(i)).c_str(), 0);
    leds[i].b = prefs.getUChar(("b"+String(i)).c_str(), 0);
    leds[i].blinkSpeed = prefs.getUInt(("s"+String(i)).c_str(), 0);
    leds[i].state = true;
    leds[i].lastToggle = 0;
  }
  prefs.end();
}

void resetSettings() {
  prefs.begin("leds", false);
  prefs.clear();
  prefs.end();

  systemRunning = true;
  for (int i = 0; i < LED_COUNT; i++)
    leds[i] = {0,0,0,0,0,true};
}

void handleRoot(){ server.send(200,"text/html",webpage); }

void handleSet(){
  int i = server.arg("led").toInt();
  leds[i].r = server.arg("r").toInt();
  leds[i].g = server.arg("g").toInt();
  leds[i].b = server.arg("b").toInt();
  server.send(200,"text/plain","OK");
}

void handleBlink(){
  leds[server.arg("led").toInt()].blinkSpeed = server.arg("speed").toInt();
  server.send(200,"text/plain","OK");
}

void handleStart(){
  systemRunning = true;
  server.send(200,"text/plain","START");
}

void handleStop(){
  systemRunning = false;
  strip.clear();
  strip.show();
  server.send(200,"text/plain","STOP");
}

void handleReset(){
  resetSettings();
  server.send(200,"text/plain","RESET");
}

void setup() {
  Serial.begin(115200);

  strip.begin();
  strip.show();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid, password);
  Serial.println(WiFi.softAPIP());

  server.on("/", handleRoot);
  server.on("/set", handleSet);
  server.on("/blink", handleBlink);
  server.on("/start", handleStart);
  server.on("/stop", handleStop);
  server.on("/reset", handleReset);
  server.begin();

  loadSettings();
}

void loop() {
  server.handleClient();
  if(!systemRunning) return;

  unsigned long now = millis();
  for(int i=0;i<LED_COUNT;i++){
    if(leds[i].blinkSpeed == 0){
      strip.setPixelColor(i,
        strip.Color(leds[i].r, leds[i].g, leds[i].b));
    } else if(now - leds[i].lastToggle > leds[i].blinkSpeed){
      leds[i].lastToggle = now;
      leds[i].state = !leds[i].state;
      strip.setPixelColor(i,
        leds[i].state ?
        strip.Color(leds[i].r, leds[i].g, leds[i].b) : 0);
    }
  }
  strip.show();
}
