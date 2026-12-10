#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

// ================= PIN DEFINITIONS =================
// 1. Relay Switch (Powers your Pump)
#define RELAY_PIN       23

// 2. Servo Motor (Moves when Relay is ON)
#define SERVO_PIN       21

// 3. Motors (L298N / Dual H-Bridge)
// Left Motor
#define MOTOR_L_PWM     25   // ENA
#define MOTOR_L_IN1     26   // IN1
#define MOTOR_L_IN2     27   // IN2

// Right Motor
#define MOTOR_R_PWM     18   // ENB
#define MOTOR_R_IN3     32   // IN3
#define MOTOR_R_IN4     33   // IN4

// ================= WI-FI ACCESS POINT =================
const char* AP_SSID = "ESP32-Dashboard";
const char* AP_PASS = "12345678";

WebServer server(80);
Servo myServo;

// States
bool relayState = false;      // false = OFF, true = ON
int motorSpeed = 200;         // 0 to 255 (default 200 gives plenty of starting torque)
String currentMove = "STOP";

// Dynamic Servo Sweep Variables
int servoAngle = 90;
int servoMin = 20;
int servoMax = 160;
int servoStep = 2;            // Degrees per step
unsigned long lastServoMove = 0;
const int servoInterval = 20; // Step every 20ms (smooth non-blocking sweep)

// ================= MOTOR CONTROL =================
void moveMotors(String cmd) {
  currentMove = cmd;
  int spd = motorSpeed;

  if (cmd == "FORWARD") {
    digitalWrite(MOTOR_L_IN1, HIGH);
    digitalWrite(MOTOR_L_IN2, LOW);
    digitalWrite(MOTOR_R_IN3, HIGH);
    digitalWrite(MOTOR_R_IN4, LOW);
    ledcWrite(MOTOR_L_PWM, spd);
    ledcWrite(MOTOR_R_PWM, spd);
  } 
  else if (cmd == "REVERSE") {
    digitalWrite(MOTOR_L_IN1, LOW);
    digitalWrite(MOTOR_L_IN2, HIGH);
    digitalWrite(MOTOR_R_IN3, LOW);
    digitalWrite(MOTOR_R_IN4, HIGH);
    ledcWrite(MOTOR_L_PWM, spd);
    ledcWrite(MOTOR_R_PWM, spd);
  } 
  else if (cmd == "LEFT") {
    digitalWrite(MOTOR_L_IN1, LOW);
    digitalWrite(MOTOR_L_IN2, HIGH);
    digitalWrite(MOTOR_R_IN3, HIGH);
    digitalWrite(MOTOR_R_IN4, LOW);
    ledcWrite(MOTOR_L_PWM, spd);
    ledcWrite(MOTOR_R_PWM, spd);
  } 
  else if (cmd == "RIGHT") {
    digitalWrite(MOTOR_L_IN1, HIGH);
    digitalWrite(MOTOR_L_IN2, LOW);
    digitalWrite(MOTOR_R_IN3, LOW);
    digitalWrite(MOTOR_R_IN4, HIGH);
    ledcWrite(MOTOR_L_PWM, spd);
    ledcWrite(MOTOR_R_PWM, spd);
  } 
  else { // STOP
    currentMove = "STOP";
    digitalWrite(MOTOR_L_IN1, LOW);
    digitalWrite(MOTOR_L_IN2, LOW);
    digitalWrite(MOTOR_R_IN3, LOW);
    digitalWrite(MOTOR_R_IN4, LOW);
    ledcWrite(MOTOR_L_PWM, 0);
    ledcWrite(MOTOR_R_PWM, 0);
  }
}

// ================= RELAY & SERVO CONTROL =================
void setRelay(bool on) {
  relayState = on;
  // Send HIGH signal to Arduino Pin 2 when ON, LOW when OFF
  digitalWrite(RELAY_PIN, relayState ? HIGH : LOW);

  if (relayState) {
    Serial.println("[RELAY] ON -> Arduino triggers 5V relay + Servo sweeps!");
  } else {
    Serial.println("[RELAY] OFF -> Arduino turns off relay + Servo centers");
    // When relay is OFF, return servo to center
    servoAngle = 90;
    myServo.write(servoAngle);
  }
}

// Update servo sweep in loop() while relay is ON
void updateServoWhileRelayOn() {
  if (relayState) {
    if (millis() - lastServoMove >= servoInterval) {
      lastServoMove = millis();
      servoAngle += servoStep;
      if (servoAngle >= servoMax) {
        servoAngle = servoMax;
        servoStep = -abs(servoStep);
      } else if (servoAngle <= servoMin) {
        servoAngle = servoMin;
        servoStep = abs(servoStep);
      }
      myServo.write(servoAngle);
    }
  }
}

// ================= CLEAN WEB UI =================
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>ESP32 Controller</title>
<style>
  :root {
    --bg: #0f172a; --card: #1e293b; --text: #f8fafc;
    --primary: #38bdf8; --success: #22c55e; --danger: #ef4444; --border: #334155;
  }
  * { box-sizing: border-box; margin: 0; padding: 0; font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif; }
  body { background: var(--bg); color: var(--text); padding: 14px; display: flex; justify-content: center; }
  .container { max-width: 420px; width: 100%; display: flex; flex-direction: column; gap: 14px; padding-bottom: 24px; }
  header { text-align: center; padding: 8px 0; border-bottom: 1px solid var(--border); }
  header h1 { font-size: 1.3rem; color: var(--primary); }
  
  .card { background: var(--card); border-radius: 12px; padding: 16px; border: 1px solid var(--border); box-shadow: 0 4px 6px -1px rgba(0,0,0,0.3); }
  .card-title { font-size: 1.05rem; font-weight: 600; display: flex; justify-content: space-between; align-items: center; margin-bottom: 10px; }
  .badge { font-size: 0.75rem; padding: 3px 8px; border-radius: 999px; background: #475569; }
  .badge.on { background: var(--success); font-weight: 700; }
  
  /* Toggle Switch */
  .switch-row { display: flex; align-items: center; justify-content: space-between; margin-bottom: 6px; }
  .switch { position: relative; display: inline-block; width: 56px; height: 30px; }
  .switch input { opacity: 0; width: 0; height: 0; }
  .slider-toggle { position: absolute; cursor: pointer; top: 0; left: 0; right: 0; bottom: 0; background-color: #475569; transition: .25s; border-radius: 30px; }
  .slider-toggle:before { position: absolute; content: ""; height: 22px; width: 22px; left: 4px; bottom: 4px; background-color: white; transition: .25s; border-radius: 50%; }
  input:checked + .slider-toggle { background-color: var(--success); }
  input:checked + .slider-toggle:before { transform: translateX(26px); }

  /* D-PAD MOTOR CONTROLS */
  .dpad { display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px; margin: 10px auto; max-width: 270px; }
  .btn-dir { padding: 14px 6px; font-size: 1.1rem; font-weight: 700; border: none; border-radius: 10px; background: #334155; color: white; cursor: pointer; transition: 0.15s; }
  .btn-dir:active, .btn-dir.active { background: var(--primary); color: #0f172a; }
  .btn-stop { background: var(--danger); font-size: 1rem; }
  .btn-stop:active { background: #b91c1c; }

  /* Speed slider */
  .slider { width: 100%; height: 8px; border-radius: 4px; background: #334155; outline: none; -webkit-appearance: none; margin: 8px 0; }
  .slider::-webkit-slider-thumb { -webkit-appearance: none; appearance: none; width: 22px; height: 22px; border-radius: 50%; background: var(--primary); cursor: pointer; }
  .val-display { font-size: 0.95rem; font-weight: 700; color: var(--primary); }
  .sub { font-size: 0.8rem; color: #94a3b8; }
</style>
</head>
<body>
<div class="container">
  <header>
    <h1>ESP32 Controller</h1>
  </header>

  <!-- SINGLE RELAY SWITCH CARD (Controls Pump & Moves Servo) -->
  <div class="card" style="border-color: #38bdf8;">
    <div class="card-title">
      <span>Relay Switch</span>
      <span class="badge" id="relayBadge">OFF</span>
    </div>
    <div class="switch-row">
      <span style="font-size:0.95rem;">Power Switch:</span>
      <label class="switch">
        <input type="checkbox" id="relayToggle" onchange="toggleRelay(this.checked)">
        <span class="slider-toggle"></span>
      </label>
    </div>
    <div style="font-size:0.8rem; color:#94a3b8; margin-top:4px;" id="servoStatus">
      Servo: Stationary at 90&deg;
    </div>
  </div>

  <!-- MOTOR CONTROLS -->
  <div class="card">
    <div class="card-title">
      <span>Motor Control (L298N)</span>
      <span class="badge on" id="stateBadge">STOP</span>
    </div>

    <!-- Direction D-Pad -->
    <div class="dpad">
      <div></div>
      <button class="btn-dir" id="btnFWD" onclick="sendMove('FORWARD')">&#9650;<br><span style="font-size:0.7rem;">FWD</span></button>
      <div></div>
      
      <button class="btn-dir" id="btnLEFT" onclick="sendMove('LEFT')">&#9664;<br><span style="font-size:0.7rem;">LEFT</span></button>
      <button class="btn-dir btn-stop" onclick="sendMove('STOP')">&#9632;<br><span style="font-size:0.7rem;">STOP</span></button>
      <button class="btn-dir" id="btnRIGHT" onclick="sendMove('RIGHT')">&#9654;<br><span style="font-size:0.7rem;">RIGHT</span></button>
      
      <div></div>
      <button class="btn-dir" id="btnREV" onclick="sendMove('REVERSE')">&#9660;<br><span style="font-size:0.7rem;">REV</span></button>
      <div></div>
    </div>

    <!-- Speed Slider -->
    <div style="display:flex; justify-content:space-between; align-items:center; margin-top:8px;">
      <span class="sub">Motor Speed (PWM):</span>
      <span class="val-display" id="speedVal">200 / 255</span>
    </div>
    <input type="range" min="60" max="255" value="200" class="slider" id="speedSlider" oninput="setSpeed(this.value)">
  </div>
</div>

<script>
let isToggling = false;

function toggleRelay(on) {
  isToggling = true;
  updateRelayUI(on);
  fetch('/api/relay?state=' + (on ? 1 : 0))
    .then(r => r.json())
    .then(data => {
      document.getElementById('relayToggle').checked = data.relay;
      updateRelayUI(data.relay);
      setTimeout(() => { isToggling = false; }, 800);
    })
    .catch(e => { isToggling = false; });
}

function updateRelayUI(on) {
  const b = document.getElementById('relayBadge');
  b.innerText = on ? 'ON' : 'OFF';
  b.className = 'badge ' + (on ? 'on' : '');
  document.getElementById('servoStatus').innerHTML = on ? 
    '<span style="color:#38bdf8; font-weight:600;">&#10227; Servo Sweeping Dynamically!</span>' : 
    'Servo: Stationary at 90&deg;';
}

function sendMove(dir) {
  document.getElementById('stateBadge').innerText = dir;
  fetch('/api/motor?move=' + dir);
}

function setSpeed(val) {
  document.getElementById('speedVal').innerText = val + ' / 255';
  fetch('/api/speed?val=' + val);
}

function fetchStatus() {
  if (isToggling) return; // Prevent overwriting while user is actively toggling
  fetch('/api/status').then(r => r.json()).then(data => {
    if (!isToggling) {
      document.getElementById('relayToggle').checked = data.relay;
      updateRelayUI(data.relay);
    }
    document.getElementById('stateBadge').innerText = data.move;
    document.getElementById('speedSlider').value = data.speed;
    document.getElementById('speedVal').innerText = data.speed + ' / 255';
  }).catch(e => {});
}

window.onload = () => {
  fetchStatus();
  setInterval(fetchStatus, 2000);
};
</script>
</body>
</html>
)rawliteral";

// ================= HTTP ROUTES =================
void handleRoot() {
  server.send(200, "text/html", INDEX_HTML);
}

void handleStatus() {
  String json = "{";
  json += "\"relay\":" + String(relayState ? "true" : "false") + ",";
  json += "\"servo\":" + String(servoAngle) + ",";
  json += "\"move\":\"" + currentMove + "\",";
  json += "\"speed\":" + String(motorSpeed);
  json += "}";
  server.send(200, "application/json", json);
}

void handleRelay() {
  if (server.hasArg("state")) {
    setRelay(server.arg("state").toInt() == 1);
  }
  handleStatus();
}

void handleMotor() {
  if (server.hasArg("move")) {
    moveMotors(server.arg("move"));
    Serial.printf("[MOTOR] %s at Speed %d/255\n", currentMove.c_str(), motorSpeed);
  }
  handleStatus();
}

void handleSpeed() {
  if (server.hasArg("val")) {
    motorSpeed = constrain(server.arg("val").toInt(), 0, 255);
    if (currentMove != "STOP") {
      moveMotors(currentMove);
    }
    Serial.printf("[MOTOR] Speed: %d/255\n", motorSpeed);
  }
  handleStatus();
}

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); // Disable brownout detector to prevent restart on relay/servo kick
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n==========================================");
  Serial.println(" ESP32 Relay Switch (Pump) + Servo + Motors");
  Serial.println("==========================================");

  // 1. Relay Trigger Signal to Arduino Pin 2 (GPIO 23)
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW); // Start strictly OFF
  relayState = false;

  // 2. Servo Setup (GPIO 21)
  // Allocate ONLY Timer 0 for Servo, leaving Timers 1, 2, 3 for Motor PWM!
  ESP32PWM::allocateTimer(0);
  myServo.setPeriodHertz(50);
  myServo.attach(SERVO_PIN, 500, 2400);
  servoAngle = 90;
  myServo.write(servoAngle); // Start centered

  // 3. Motors Setup (L298N)
  pinMode(MOTOR_L_IN1, OUTPUT);
  pinMode(MOTOR_L_IN2, OUTPUT);
  pinMode(MOTOR_R_IN3, OUTPUT);
  pinMode(MOTOR_R_IN4, OUTPUT);
  pinMode(MOTOR_L_PWM, OUTPUT);
  pinMode(MOTOR_R_PWM, OUTPUT);

  // 1000 Hz PWM for high torque and low switching loss on L298N
  ledcAttach(MOTOR_L_PWM, 1000, 8);
  ledcAttach(MOTOR_R_PWM, 1000, 8);
  moveMotors("STOP");

  // 4. Start Wi-Fi AP
  WiFi.softAP(AP_SSID, AP_PASS);
  IPAddress apIP = WiFi.softAPIP();

  Serial.println("\n[Wi-Fi Access Point]");
  Serial.printf("  SSID:     %s\n", AP_SSID);
  Serial.printf("  Password: %s\n", AP_PASS);
  Serial.print("  URL:      http://");
  Serial.println(apIP);

  // 5. Web Routes
  server.on("/", handleRoot);
  server.on("/api/status", handleStatus);
  server.on("/api/relay", handleRelay);
  server.on("/api/motor", handleMotor);
  server.on("/api/speed", handleSpeed);

  server.begin();
  Serial.println("Server Ready!\n");
}

void loop() {
  server.handleClient();

  // Dynamic Servo Sweep runs automatically whenever Relay is ON
  updateServoWhileRelayOn();

  delay(2);
}
