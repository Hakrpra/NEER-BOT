// NEER BOT - phone control for ESP32 + two L298N motor drivers
// Status: UNTESTED on hardware.

#include <WiFi.h>
#include <WebServer.h>

const char* WIFI_NAME = "NEER_BOT";
const char* WIFI_PASS = "change1234";   // at least 8 characters

// Driver 1: paddle wheels
const int L_EN = 14, L_IN1 = 27, L_IN2 = 26;
const int R_EN = 32, R_IN1 = 25, R_IN2 = 33;
// Driver 2: conveyor
const int C_EN = 13, C_IN1 = 16, C_IN2 = 17;

const unsigned long TIMEOUT_MS = 800;   // stop if the phone goes silent

WebServer server(80);
unsigned long lastCommand = 0;

// dir: 1 = forward, -1 = reverse, 0 = stop
void setMotor(int en, int in1, int in2, int dir, int speed) {
  digitalWrite(in1, dir > 0 ? HIGH : LOW);
  digitalWrite(in2, dir < 0 ? HIGH : LOW);
  analogWrite(en, dir == 0 ? 0 : speed);
}

void drive(int left, int right, int speed) {
  setMotor(L_EN, L_IN1, L_IN2, left, speed);
  setMotor(R_EN, R_IN1, R_IN2, right, speed);
}

void conveyor(bool on, int speed) {
  setMotor(C_EN, C_IN1, C_IN2, on ? 1 : 0, speed);
}

void stopAll() {
  drive(0, 0, 0);
  conveyor(false, 0);
}

const char PAGE[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head>
<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
<title>NEER BOT</title>
<style>
body{font-family:sans-serif;text-align:center;background:#073d36;color:#fff;
     user-select:none;-webkit-user-select:none}
button{font-size:22px;width:105px;height:70px;margin:4px;border:0;border-radius:12px;touch-action:none}
input{width:80%}
#belt{width:220px}
</style></head><body>
<h2>NEER BOT</h2>
<div><button data-d="F">Forward</button></div>
<div><button data-d="L">Left</button><button data-d="S">Stop</button><button data-d="R">Right</button></div>
<div><button data-d="B">Back</button></div>
<p>Wheel speed</p><input id="ws" type="range" min="100" max="255" value="180">
<p>Belt speed</p><input id="bs" type="range" min="100" max="255" value="150">
<p><button id="belt">Belt: OFF</button></p>
<p id="st">Connecting...</p>
<script>
let d='S', belt=0, busy=false;
const $=id=>document.getElementById(id);
function setBelt(v){belt=v;$('belt').textContent='Belt: '+(v?'ON':'OFF');}
async function send(){
  if(busy)return;
  busy=true;
  const a=new AbortController(), t=setTimeout(()=>a.abort(),600);
  try{
    await fetch(`/c?d=${d}&c=${belt}&ws=${$('ws').value}&bs=${$('bs').value}`,{signal:a.signal});
    $('st').textContent='Connected';
  }catch(e){$('st').textContent='Connection lost';d='S';setBelt(0);}
  clearTimeout(t);busy=false;
}
document.querySelectorAll('[data-d]').forEach(b=>{
  b.onpointerdown=()=>{d=b.dataset.d;if(d==='S')setBelt(0);send();};
  b.onpointerup=b.onpointercancel=b.onpointerleave=()=>{d='S';send();};
});
$('belt').onclick=()=>{setBelt(belt?0:1);send();};
document.addEventListener('visibilitychange',()=>{if(document.hidden){d='S';setBelt(0);send();}});
setInterval(send,200);
</script></body></html>
)HTML";

void handleRoot() {
  server.send_P(200, "text/html", PAGE);
}

void handleCommand() {
  char d = server.arg("d")[0];
  int ws = constrain(server.arg("ws").toInt(), 0, 255);
  int bs = constrain(server.arg("bs").toInt(), 0, 255);

  switch (d) {
    case 'F': drive( 1,  1, ws); break;
    case 'B': drive(-1, -1, ws); break;
    case 'L': drive(-1,  1, ws); break;
    case 'R': drive( 1, -1, ws); break;
    default:  drive( 0,  0, 0);
  }
  conveyor(server.arg("c") == "1", bs);

  lastCommand = millis();
  server.send(200, "text/plain", "OK");
}

void setup() {
  Serial.begin(115200);
  const int pins[] = {L_EN, L_IN1, L_IN2, R_EN, R_IN1, R_IN2, C_EN, C_IN1, C_IN2};
  for (int p : pins) {
    pinMode(p, OUTPUT);
    digitalWrite(p, LOW);
  }

  WiFi.softAP(WIFI_NAME, WIFI_PASS);
  server.on("/", handleRoot);
  server.on("/c", handleCommand);
  server.begin();

  Serial.print("Open http://");
  Serial.println(WiFi.softAPIP());
}

void loop() {
  server.handleClient();
  if (millis() - lastCommand > TIMEOUT_MS) stopAll();
}
