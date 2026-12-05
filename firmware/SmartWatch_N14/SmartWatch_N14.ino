#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include "MAX30105.h"
#include "heartRate.h"

// ================= HARDWARE CONFIG (ESP32-C3 SUPER MINI) =================
#define SDA_PIN          8
#define SCL_PIN          9
#define MOTOR_PIN        3      // Connects directly to 3-pin Vibration Module "IN" pin
#define MOTOR_ACTIVE_LOW false  // Set true if motor vibrates nonstop when idle (Active-LOW module)
#define IR_THRESHOLD     15000  // Finger/wrist contact threshold

// ================= WI-FI CONFIG (HOME WI-FI + OFFLINE FALLBACK) =================
// Enter your 2.4 GHz home Wi-Fi so your PC/phone keeps Internet while viewing the web UI.
// Leave HOME_PASS as "" if you only want offline SoftAP mode.
const char* HOME_SSID = "YOUR_2.4G_WIFI_SSID"; // Change to your 2.4 GHz Wi-Fi name
const char* HOME_PASS = "";                    // Put your Wi-Fi password here (leave blank for SoftAP-only)

// Offline backup hotspot (always available for class demo with no Internet)
const char* AP_SSID = "SmartWatch_N14";
const char* AP_PASS = "12345678";

MAX30105 particleSensor;
WebServer server(80);

// ================= HEART RATE & HRV (RMSSD) VARIABLES =================
const byte RATE_SIZE = 4;
byte rates[RATE_SIZE];
byte rateSpot  = 0;
byte rateCount = 0;
long lastBeat  = 0;
long prevRawDelta = 0;

const byte IBI_SIZE = 10;
float ibiBuf[IBI_SIZE];
byte ibiIndex = 0;
byte ibiCount = 0;

long  currentIR  = 0;
float instantBPM = 0;
int   beatAvg    = 0;
float lastIBI    = 0;
float hrvRMSSD   = 0;
int   baseBPM    = 75;  // Resting baseline BPM (calibratable from Web UI)

String sleepStage  = "No Finger";
String alarmReason = "Standby";

// ================= SMART ALARM, PAUSE & HAPTIC MOTOR =================
bool isPaused       = false;
bool alarmArmed     = false;
bool alarmTriggered = false;
bool manualMotor    = false;

unsigned long alarmStartMs     = 0;
unsigned long targetDurationMs = 120000UL; // Default demo: 2 minutes
unsigned long windowDurationMs = 60000UL;  // Smart wake window: last 1 minute

int motorPwm = 0;
unsigned long lastRampMs   = 0;
unsigned long lastLogMs    = 0;
unsigned long noFingerMs   = 0;

void setMotorPwm(int pwm) {
  motorPwm = constrain(pwm, 0, 255);
  int outVal = MOTOR_ACTIVE_LOW ? (255 - motorPwm) : motorPwm;
  analogWrite(MOTOR_PIN, outVal);
}

// ================= LOCAL WEB DASHBOARD (192.168.4.1) =================
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>SmartWatch N14 - Bio Monitor</title>
<style>
  body{font-family:Arial,sans-serif;background:#0f172a;color:#f1f5f9;margin:0;padding:16px}
  .card{background:#1e293b;border-radius:12px;padding:14px;margin-bottom:12px;box-shadow:0 2px 6px rgba(0,0,0,.3)}
  h2{margin:0 0 12px;font-size:18px;color:#38bdf8;text-align:center}
  .grid{display:grid;grid-template-columns:1fr 1fr;gap:10px}
  .box{background:#0f172a;border-radius:8px;padding:10px;text-align:center}
  .lbl{font-size:12px;color:#94a3b8}
  .val{font-size:22px;font-weight:bold;margin-top:4px;color:#f8fafc}
  .stage{font-size:20px;font-weight:bold;color:#4ade80;text-align:center;margin:6px 0}
  label{display:block;font-size:13px;color:#cbd5e1;margin-top:8px}
  input{width:100%;box-sizing:border-box;padding:8px;margin-top:4px;border-radius:6px;border:1px solid #334155;background:#0f172a;color:#fff}
  .btns{display:flex;gap:8px;margin-top:12px;flex-wrap:wrap}
  button{flex:1;padding:10px;border:none;border-radius:8px;font-weight:bold;cursor:pointer;color:#fff;min-width:110px}
  .b-arm{background:#0284c7} .b-stop{background:#dc2626} .b-cal{background:#16a34a} .b-test{background:#d97706} .b-pause{background:#7c3aed}
  .status{font-size:13px;color:#fbbf24;text-align:center;margin-top:8px}
</style>
</head>
<body>
  <h2>BIO-SENSING SMARTWATCH (GROUP 14)</h2>
  <div class="card">
    <div class="lbl" style="text-align:center">TRANG THAI GIAC NGU</div>
    <div class="stage" id="stage">--</div>
    <div class="grid">
      <div class="box"><div class="lbl">Avg BPM</div><div class="val" id="bpm">0</div></div>
      <div class="box"><div class="lbl">HRV (RMSSD ms)</div><div class="val" id="hrv">0.0</div></div>
      <div class="box"><div class="lbl">IR Raw</div><div class="val" id="ir">0</div></div>
      <div class="box"><div class="lbl">Motor PWM</div><div class="val" id="pwm">0</div></div>
    </div>
    <div class="status" id="alarmInfo">Bao thuc: Chua bat</div>
  </div>

  <div class="card">
    <label>Nhip tim nen luc nghi (Base BPM):</label>
    <input type="number" id="baseBpm" value="75" min="45" max="120">
    <label>Tong thoi gian hen gio (phut - dung 1~5p de demo):</label>
    <input type="number" id="totalMin" value="2" min="1" max="600">
    <label>Cua so danh thuc thong minh (phut cuoi):</label>
    <input type="number" id="winMin" value="1" min="1" max="60">
    <div class="btns">
      <button class="b-arm" onclick="armAlarm()">BAT BAO THUC</button>
      <button class="b-stop" onclick="cmd('/stop')">TAT / HUY</button>
      <button class="b-cal" onclick="cmd('/calibrate')">LAY BPM NEN</button>
      <button class="b-test" onclick="cmd('/test')">TEST RUNG</button>
      <button class="b-pause" id="btnPause" onclick="cmd('/pause')">TAM DUNG (PAUSE)</button>
    </div>
  </div>

<script>
  async function refresh(){
    try{
      const r = await fetch('/data');
      const d = await r.json();
      document.getElementById('stage').innerText = d.paused ? (d.stage + ' [PAUSED]') : d.stage;
      document.getElementById('bpm').innerText = d.avgBpm;
      document.getElementById('hrv').innerText = d.hrv.toFixed(1);
      document.getElementById('ir').innerText = d.ir;
      document.getElementById('pwm').innerText = d.pwm;
      document.getElementById('btnPause').innerText = d.paused ? 'TIEP TUC (RESUME)' : 'TAM DUNG (PAUSE)';
      document.getElementById('alarmInfo').innerText =
        'Base: ' + d.baseBpm + ' BPM | Con lai: ' + d.remSec + 's | ' + d.reason;
    }catch(e){}
  }
  async function cmd(url){ await fetch(url); refresh(); }
  async function armAlarm(){
    const b = document.getElementById('baseBpm').value;
    const t = document.getElementById('totalMin').value;
    const w = document.getElementById('winMin').value;
    await fetch(`/arm?base=${b}&total=${t}&win=${w}`);
    refresh();
  }
  setInterval(refresh, 1000);
  refresh();
</script>
</body>
</html>
)rawliteral";

// ================= HRV (RMSSD) CALCULATION =================
float computeRMSSD() {
  if (ibiCount < 2) return 0.0f;
  float sumSq = 0.0f;
  int start = (ibiCount < IBI_SIZE) ? 0 : ibiIndex;
  for (int k = 1; k < ibiCount; k++) {
    int prevIdx = (start + k - 1) % IBI_SIZE;
    int currIdx = (start + k) % IBI_SIZE;
    float diff = ibiBuf[currIdx] - ibiBuf[prevIdx];
    sumSq += diff * diff;
  }
  return sqrt(sumSq / (ibiCount - 1));
}

// ================= SLEEP STAGE CLASSIFIER =================
void classifySleepStage() {
  if (currentIR < IR_THRESHOLD) {
    sleepStage = "No Finger";
    return;
  }
  if (beatAvg == 0) {
    sleepStage = "Measuring...";
    return;
  }

  float ratio = (float)beatAvg / (float)baseBPM;

  // Deep Sleep (N3): Lowest HR (< 88% baseline) and low HRV variance
  if (ratio < 0.88f && hrvRMSSD < 50.0f) {
    sleepStage = "Deep (N3)";
  }
  // Light Sleep (N1/N2): Moderately lowered HR (88% - 96% baseline)
  else if (ratio < 0.96f) {
    sleepStage = "Light (N1/N2)";
  }
  // REM / Wake: Elevated HR near/above baseline or high HRV surge
  else {
    sleepStage = "REM / Wake";
  }
}

// ================= WEB SERVER ROUTES =================
void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleData() {
  unsigned long remSec = 0;
  if (alarmArmed && !alarmTriggered) {
    unsigned long elapsed = millis() - alarmStartMs;
    remSec = (elapsed >= targetDurationMs) ? 0 : (targetDurationMs - elapsed) / 1000;
  }

  String json = "{";
  json += "\"ir\":" + String(currentIR) + ",";
  json += "\"bpm\":" + String(instantBPM, 1) + ",";
  json += "\"avgBpm\":" + String(beatAvg) + ",";
  json += "\"hrv\":" + String(hrvRMSSD, 1) + ",";
  json += "\"baseBpm\":" + String(baseBPM) + ",";
  json += "\"stage\":\"" + sleepStage + "\",";
  json += "\"pwm\":" + String(motorPwm) + ",";
  json += "\"remSec\":" + String(remSec) + ",";
  json += "\"paused\":" + String(isPaused ? "true" : "false") + ",";
  json += "\"reason\":\"" + alarmReason + "\"";
  json += "}";
  server.send(200, "application/json", json);
}

void handleArm() {
  if (server.hasArg("base")) {
    baseBPM = constrain(server.arg("base").toInt(), 45, 120);
  }
  if (server.hasArg("total")) {
    long totalMin = server.arg("total").toInt();
    if (totalMin < 1) totalMin = 1;
    targetDurationMs = (unsigned long)totalMin * 60000UL;
  }
  if (server.hasArg("win")) {
    long winMin = server.arg("win").toInt();
    if (winMin < 1) winMin = 1;
    windowDurationMs = (unsigned long)winMin * 60000UL;
  }
  if (windowDurationMs > targetDurationMs) {
    windowDurationMs = targetDurationMs;
  }

  alarmArmed     = true;
  alarmTriggered = false;
  manualMotor    = false;
  isPaused       = false;
  alarmStartMs   = millis();
  setMotorPwm(0);
  alarmReason    = "Armed (Waiting)";
  server.send(200, "text/plain", "OK");
}

void handleStop() {
  alarmArmed     = false;
  alarmTriggered = false;
  manualMotor    = false;
  setMotorPwm(0);
  alarmReason    = "Stopped";
  server.send(200, "text/plain", "OK");
}

void handleCalibrate() {
  if (beatAvg >= 45 && beatAvg <= 120) {
    baseBPM = beatAvg;
    alarmReason = "Calibrated Base=" + String(baseBPM);
  } else {
    alarmReason = "Calibrate failed (no BPM)";
  }
  server.send(200, "text/plain", "OK");
}

void handleTest() {
  manualMotor = !manualMotor;
  if (manualMotor) {
    setMotorPwm(200);
    alarmReason = "Manual Motor Test ON";
  } else {
    setMotorPwm(0);
    alarmReason = "Manual Motor Test OFF";
  }
  server.send(200, "text/plain", "OK");
}

void togglePause() {
  isPaused = !isPaused;
  if (isPaused) {
    Serial.println("# === PAUSED (Type 'p' or click RESUME to continue) ===");
  } else {
    lastBeat = millis();
    Serial.println("# === RESUMED ===");
  }
}

void handlePause() {
  togglePause();
  server.send(200, "text/plain", isPaused ? "PAUSED" : "RESUMED");
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);
  delay(1500); // Wait for USB CDC Serial to enumerate

  pinMode(MOTOR_PIN, OUTPUT);
  setMotorPwm(0);

  // 1. Initialize ESP32-C3 I2C (GPIO 8 = SDA, GPIO 9 = SCL) at 100 kHz
  Wire.begin(SDA_PIN, SCL_PIN);
  if (!particleSensor.begin(Wire, I2C_SPEED_STANDARD)) {
    while (1) {
      Serial.println("LOI: Khong tim thay MAX30102! Kiem tra day GPIO8(SDA)/GPIO9(SCL).");
      delay(2000);
    }
  }

  // Optimized MAX30102 DSP Config for heartRate.h (25 Hz averaged, Red+IR only, stronger IR LED)
  byte ledBrightness = 0x32; // ~10 mA for strong AC PPG pulse without saturation
  byte sampleAverage = 4;    // 4-sample hardware averaging
  byte ledMode       = 2;    // Red + IR only (MAX30102 has no Green LED)
  int  sampleRate    = 100;  // 100 Hz / 4 = 25 Hz effective output
  int  pulseWidth    = 411;  // 18-bit ADC resolution
  int  adcRange      = 4096;
  particleSensor.setup(ledBrightness, sampleAverage, ledMode, sampleRate, pulseWidth, adcRange);
  particleSensor.setPulseAmplitudeRed(0x0A);
  particleSensor.setPulseAmplitudeIR(0x32);

  // 2. Dual Mode Wi-Fi: Join Home 2.4 GHz Wi-Fi (keeps Internet!) + Offline SoftAP backup
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASS);
  WiFi.setTxPower(WIFI_POWER_8_5dBm); // ESP32-C3 Super Mini ceramic antenna fix

  if (strlen(HOME_SSID) > 0 && strlen(HOME_PASS) > 0) {
    Serial.print("# Dang ket noi Wi-Fi nha: "); Serial.println(HOME_SSID);
    WiFi.begin(HOME_SSID, HOME_PASS);
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 10000) {
      delay(250);
      Serial.print(".");
    }
    Serial.println();
    if (WiFi.status() == WL_CONNECTED) {
      Serial.print("# [CO INTERNET] Mo trinh duyet vao: http://");
      Serial.println(WiFi.localIP());
    } else {
      Serial.println("# Khong ket noi duoc Wi-Fi nha -> Dung SoftAP offline ben duoi.");
    }
  }

  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.on("/arm", handleArm);
  server.on("/stop", handleStop);
  server.on("/calibrate", handleCalibrate);
  server.on("/test", handleTest);
  server.on("/pause", handlePause);
  server.begin();

  Serial.println("# === HE THONG DA SAN SANG ===");
  Serial.print("# [OFFLINE AP] Wi-Fi: "); Serial.print(AP_SSID);
  Serial.print(" | Pass: "); Serial.println(AP_PASS);
  Serial.print("# [OFFLINE AP] URL: http://"); Serial.println(WiFi.softAPIP());
  Serial.println("# Gui phim 'p' trong Serial Monitor de TAM DUNG / TIEP TUC.");
  Serial.println("Time_s,IR_Raw,Instant_BPM,Avg_BPM,IBI_ms,HRV_RMSSD,Sleep_Stage,Alarm_Armed,Motor_PWM");
}

// ================= PROCESS ONE PPG SAMPLE =================
void processPpgSample(long irValue) {
  currentIR = irValue;

  if (currentIR >= IR_THRESHOLD) {
    noFingerMs = 0;

    if (checkForBeat(currentIR)) {
      long now = millis();
      long delta = now - lastBeat;
      lastBeat = now;

      // Accept physiologically valid beats: 44 - 182 BPM (IBI: 330 - 1350 ms)
      if (delta >= 330 && delta <= 1350) {
        bool acceptBeat = false;
        if (beatAvg == 0) {
          acceptBeat = true;
        } else {
          float expectedIBI = 60000.0f / (float)beatAvg;
          float pctDiff = fabs((float)delta - expectedIBI) / expectedIBI;
          // Accept within +/-30% of current average OR if 2 consecutive beats confirm a new rate
          if (pctDiff <= 0.30f || labs(delta - prevRawDelta) <= 120) {
            acceptBeat = true;
          }
        }
        prevRawDelta = delta;

        if (acceptBeat) {
          lastIBI = (float)delta;
          instantBPM = 60000.0f / lastIBI;

          // Moving average of up to 4 valid beats
          rates[rateSpot++] = (byte)instantBPM;
          rateSpot %= RATE_SIZE;
          if (rateCount < RATE_SIZE) rateCount++;
          int sum = 0;
          for (byte i = 0; i < rateCount; i++) sum += rates[i];
          beatAvg = sum / rateCount;

          // Store clean IBI ring buffer for HRV (RMSSD)
          ibiBuf[ibiIndex] = lastIBI;
          ibiIndex = (ibiIndex + 1) % IBI_SIZE;
          if (ibiCount < IBI_SIZE) ibiCount++;
          hrvRMSSD = computeRMSSD();
        }
      }
    }
  } else {
    // Reset stale metrics if finger/wrist removed for > 2 seconds
    if (noFingerMs == 0) noFingerMs = millis();
    if (millis() - noFingerMs > 2000) {
      instantBPM   = 0;
      beatAvg      = 0;
      lastIBI      = 0;
      hrvRMSSD     = 0;
      rateSpot     = 0;
      rateCount    = 0;
      ibiIndex     = 0;
      ibiCount     = 0;
      prevRawDelta = 0;
      for (byte i = 0; i < RATE_SIZE; i++) rates[i] = 0;
    }
  }
}

// ================= LOOP (NON-BLOCKING) =================
void loop() {
  server.handleClient();

  // Check Serial Monitor command: type 'p' + Enter to Pause/Resume
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'p' || c == 'P') {
      togglePause();
    }
  }

  // Always drain MAX30102 FIFO so samples never overflow
  particleSensor.check();
  while (particleSensor.available()) {
    long sample = particleSensor.getFIFOIR();
    particleSensor.nextSample();
    if (!isPaused) {
      processPpgSample(sample);
    }
  }

  if (isPaused) {
    return; // Freeze readings, alarm timer checks, and CSV output while paused
  }

  // 2. Smart Wake-Up Window Logic
  if (alarmArmed && !alarmTriggered) {
    unsigned long elapsed = millis() - alarmStartMs;
    unsigned long remMs = (elapsed >= targetDurationMs) ? 0 : (targetDurationMs - elapsed);

    if (remMs == 0) {
      alarmTriggered = true;
      alarmReason    = "WAKE: Hard Limit Reached!";
      setMotorPwm(100);
    } else if (remMs <= windowDurationMs) {
      if (sleepStage == "Light (N1/N2)" || sleepStage == "REM / Wake") {
        alarmTriggered = true;
        alarmReason    = "WAKE: Optimal " + sleepStage;
        setMotorPwm(100);
      } else if (sleepStage == "Deep (N3)") {
        alarmReason = "In Window: HOLD (Deep Sleep)";
      } else {
        alarmReason = "In Window: Waiting Signal";
      }
    } else {
      alarmReason = "Armed (Before Window)";
    }
  }

  // 3. Gradual PWM Haptic Ramp (100 -> 255) when alarm triggers
  if (alarmTriggered && !manualMotor) {
    if (millis() - lastRampMs >= 150) {
      lastRampMs = millis();
      if (motorPwm < 255) {
        setMotorPwm(motorPwm + 10);
      }
    }
  }

  // 4. Classify sleep stage & log 1 CSV row per second
  if (millis() - lastLogMs >= 1000) {
    lastLogMs = millis();
    classifySleepStage();

    Serial.print(millis() / 1000);      Serial.print(",");
    Serial.print(currentIR);            Serial.print(",");
    Serial.print(instantBPM, 1);        Serial.print(",");
    Serial.print(beatAvg);              Serial.print(",");
    Serial.print(lastIBI, 0);           Serial.print(",");
    Serial.print(hrvRMSSD, 1);          Serial.print(",");
    Serial.print(sleepStage);           Serial.print(",");
    Serial.print(alarmArmed ? 1 : 0);   Serial.print(",");
    Serial.println(motorPwm);
  }
}
