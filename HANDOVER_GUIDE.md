# Group 14 Project Handover Report & Testing Guide

**Project:** Development of a Bio-Sensing Smartwatch for Sleep Stage Classification and Intelligent Alarm  
**Course:** ET2040E — Electronic Devices (Class `176181`, Instructor: TS. Hoàng Quang Huy)  
**Handover From:** Nguyễn Trung Ngọc Bảo (`202514642`)  
**Handover To:** Nguyễn Hồng Anh (`202514631`)  
**Status:** Hardware soldered, firmware flashed & verified end-to-end — **Ready for Empirical Measurements, Data Analysis & Final Report/Slide Sync.**

---

## Part 1 — Summary of Completed & Verified Work

### 1. Hardware Assembly (Soldered & Tested)
The circuit has been transitioned from the early bulky ESP32 DevKit breadboard prototype to the compact wearable **ESP32-C3 Super Mini** build and fully soldered:

| Module | Verified Connection | Status |
|---|---|---|
| **ESP32-C3 Super Mini** | Core RISC-V MCU (`22.5 × 18 mm`), `GPIO 8/9` I²C, `GPIO 3` PWM | Verified |
| **MAX30102 PPG Sensor** | `VIN → 3.3`, `GND → G`, `SDA → GPIO 8`, `SCL → GPIO 9` (`0x57` at 100 kHz) | Verified (IR `~550` idle, `>80,000` on finger) |
| **3-Pin Vibration Motor Module** | `VCC → Switched V_BAT`, `GND → G`, `IN → GPIO 3` (onboard SMD driver isolates 75 mA motor surge from 3.3V rail) | Verified (`TEST RUNG` works cleanly, no I²C freeze) |
| **400 mAh Li-Po + TP4056 + SPDT Switch** | `Li-Po +/- → B+/B-`, `OUT+ → Switch COM → ON → ESP32 5V & Motor VCC`, `OUT- → GND` | Verified |

> **Critical Hardware Difference vs. Earlier Slides:**  
> To keep the wearable compact, reliable, and well under budget, **no `MPU6050` IMU and no `SSD1306` OLED** are installed on this prototype (both are moved to *Future Work* in the report/slides). Sleep staging now runs purely on **MAX30102 Heart Rate (`BPM`) + Heart Rate Variability (`HRV RMSSD`)**.

### 2. Firmware & DSP (`firmware/SmartWatch_N14/SmartWatch_N14.ino`)
Because Blynk cloud connections proved unstable on the ESP32-C3 ceramic antenna, the firmware was upgraded to a **100% reliable local Web Server + USB CSV Logger**:
- **Dual-Mode Wi-Fi (`WIFI_AP_STA`):**
  - Offline hotspot **`SmartWatch_N14`** (password `12345678`) → open `http://192.168.4.1` (guaranteed to work during classroom defense with zero Internet).
  - Optional home 2.4 GHz router mode (`HOME_SSID` / `HOME_PASS`) so your laptop keeps Internet while viewing the dashboard via the LAN IP printed in Serial Monitor.
  - Includes `WiFi.setTxPower(WIFI_POWER_8_5dBm)` to fix ESP32-C3 Super Mini ceramic antenna self-interference.
- **Verified Web Dashboard Controls:**
  - Real-time Sleep Stage (`Deep (N3)`, `Light (N1/N2)`, `REM / Wake`), `Avg BPM`, `HRV (RMSSD ms)`, `IR Raw`, and `Motor PWM`.
  - **`BAT BAO THUC`** (Arm Smart Alarm), **`TAT / HUY`** (Stop), **`LAY BPM NEN`** (Calibrate Resting Baseline), **`TEST RUNG`** (Manual Motor Test), and **`TAM DUNG (PAUSE)`** (freezes readings & Serial CSV for clean screenshots/copying).
- **Verified Signal Processing:**
  - Non-blocking MAX30102 FIFO sampling (`100 Hz / 4 avg = 25 Hz`, Red+IR mode, `0x32` IR amplitude, `15,000` finger threshold).
  - Missed-beat outlier rejection (`±30%` IBI gate with 2-beat confirmation) to keep `HRV_RMSSD` realistic.
  - 1 Hz USB Serial CSV output (`115200` baud) ready for Excel graphing.

### 3. Ready-to-Use Presentation Diagrams
- [`docs/diagrams/SmartWatch_N14_Circuit_OptionA.png`](./docs/diagrams/SmartWatch_N14_Circuit_OptionA.png) — **Use this to replace the old Slide 8 wiring diagram** (16:9 HD, matches our exact soldered build).
- [`docs/diagrams/SmartWatch_N14_Circuit_2N3904.png`](./docs/diagrams/SmartWatch_N14_Circuit_2N3904.png) — Optional reference schematic showing the equivalent discrete `2N3904` NPN BJT switching topology for ET2040E theory slides.

---

## Part 2 — Safety Rules Before Powering On

1. **NEVER plug USB-C into the ESP32-C3 while the battery slide switch is ON.** Always flip the slide switch **OFF** before connecting USB-C to your laptop.
2. **To run portable on battery:** Unplug USB-C from the ESP32-C3, then flip the slide switch **ON**.
3. **To charge the 400 mAh Li-Po:** Plug USB-C into the **blue TP4056 board** (not the ESP32-C3). Red LED = charging, Blue/Green LED = full.
4. **Finger Placement Tip:** Rest the flat pad of your index finger **lightly and still** over the MAX30102 glass lens. Pressing too hard blocks capillary blood flow; wait **8–10 seconds** for `Avg BPM` and `HRV` to stabilize.

---

## Part 3 — Step-by-Step Guide for Remaining Work

### Step 1: Connect & Access the Live Dashboard
**Option A — Fastest (No code editing needed, works anywhere):**
1. Power the watch (either battery switch **ON** with no USB, OR USB-C into PC with battery switch **OFF**).
2. On your phone or laptop, connect to Wi-Fi **`SmartWatch_N14`** (password: **`12345678`**).
3. Open a browser and go to **`http://192.168.4.1`**.

**Option B — Viewing with Serial CSV Logging on PC (Recommended for data collection):**
1. Flip battery switch **OFF** and plug ESP32-C3 into PC via USB-C.
2. Open **Arduino IDE → Serial Monitor (`115200` baud)**.
3. *(Optional)* If you want to keep home Internet on your laptop, put your 2.4 GHz Wi-Fi name & password into `HOME_SSID` / `HOME_PASS` (lines 17–18 of `SmartWatch_N14.ino`), upload (`ESP32C3 Dev Module`, `USB CDC On Boot: Enabled`), tap **`RST`**, and open the `http://192.168.X.XX` IP printed in Serial Monitor.
4. To freeze the CSV stream at any time: click **`TAM DUNG (PAUSE)`** on the webpage (or type **`p` + Enter** in Serial Monitor).

---

### Step 2: Collect the 3 Required Empirical Datasets (for Report Section IV)

#### Experiment 1 — BPM Accuracy Benchmark (`ΔBPM` Table)
Compare the watch's **`Avg BPM`** simultaneously against a reference device (commercial smartwatch, clip-on finger oximeter, or manual 30-second wrist pulse count × 2) across **3 physiological states** (record 5 samples per state, ~30 s each):
1. **Resting / Sitting still**
2. **Slow deep breathing** (lowers heart rate)
3. **Right after 15 s of light movement / standing up** (raises heart rate)

Calculate the mean absolute error `ΔBPM = |Avg_BPM_watch - BPM_reference|` (target: `±3–5 BPM` at rest). Fill into `data/measurement_log_template.csv`.

#### Experiment 2 — Smart Alarm 3-Scenario Verification (CSV + Screenshots)
Clear Serial Monitor output before starting so you get a clean CSV log to plot in Excel:

1. **Scenario 1 — HOLD in Deep Sleep (Prevents Sleep Inertia):**
   - Check your calm resting `Avg BPM` (e.g., `72 BPM`).
   - Type a slightly higher `Base BPM` in the box (e.g., **`88`**, so `72 / 88 = 0.82 < 0.88`).
   - Set **Total time = `2` min**, **Smart wake window = `1` min**, and click **`BAT BAO THUC`**.
   - Sit still and breathe slowly so stage stays **`Deep (N3)`**.
   - When `Con lai` drops below **`60s`**, confirm the yellow status reads **`In Window: HOLD (Deep Sleep)`** and `Motor PWM = 0`. **Take a screenshot!**

2. **Scenario 2 — Optimal Early Wake (Light / REM Trigger):**
   - While still inside that `60s` window (holding in `Deep`), breathe faster or lightly tense your other arm for ~10 s so `Avg BPM` rises above `88%` of `Base BPM` (stage flips to **`Light (N1/N2)`** or **`REM / Wake`**).
   - Confirm status switches immediately to **`WAKE: Optimal ...`** and `Motor PWM` ramps smoothly **`100 → 255`** while the watch vibrates!
   - **Take a screenshot**, click **`TAT / HUY`**, click **`TAM DUNG (PAUSE)`**, and copy all Serial Monitor CSV lines (`Time_s,IR_Raw,...`) into a `.csv` file (e.g. `data/smart_alarm_run.csv`) to plot **BPM + HRV + Motor PWM vs. Time** in Excel.

3. **Scenario 3 — Hard Limit Failsafe (`T_target = 0s`):**
   - Repeat Scenario 1, keeping stage in **`Deep (N3)`** all the way until `Con lai: 0s`.
   - Confirm status switches to **`WAKE: Hard Limit Reached!`** and forces vibration ON so the user cannot oversleep. **Take a screenshot!**

#### Experiment 3 — Electronic Circuit Measurements with Multimeter / VOM (ET2040E Core Grading)
Power the watch from the **400 mAh Li-Po** (USB-C unplugged, slide switch ON) and measure:
1. **Voltage Rail Stability:**
   - Measure ESP32-C3 **`5V`** pin (battery rail) and **`3.3`** pin (LDO rail) while **Idle** vs. while **`TEST RUNG`** is **ON**.
   - *Goal:* Prove that `3.3V` remains rock-steady (`~3.30 V`, drop `< 0.05 V`) during motor vibration, preventing MAX30102 brownout/I²C lockup.
2. **Actual Supply Current (`I_avg`) & Battery Runtime:**
   - Put the VOM in `mA` (DC current) mode in series with `TP4056 OUT+` (or across the open slide switch pins with switch OFF):
     - Measure `I_idle_wifi` (tracking BPM with Web UI active).
     - Measure `I_motor_peak` (when **`TEST RUNG`** is ON).
   - Compute verified runtime on the 400 mAh Li-Po:
     $$T_{\text{runtime}} = \frac{400\text{ mAh} \times 0.85}{I_{\text{avg}}\text{ (mA)}}\text{ (hours)}$$

---

### Step 3: Final Sync of Report (`.docx`) & Presentation Slides (`.pptx`)
Before submission/defense with TS. Hoàng Quang Huy, align all outdated items from earlier drafts so the **slides, report, and live hardware match 100%**:

- [ ] **Replace Slide 8 wiring image** with `docs/diagrams/SmartWatch_N14_Circuit_OptionA.png`.
- [ ] **Remove `MPU6050` IMU, `SSD1306` OLED, and `18650` shield** from the *Implemented Hardware* slides/tables and list them strictly under **Future Development** (just like the report).
- [ ] **Replace `Blynk IoT (V0–V4)`** in both the `.docx` report and slides with **Standalone Dual-Mode Wi-Fi Web Server (`SmartWatch_N14` SoftAP + LAN STA) + 1 Hz USB Serial CSV**.
- [ ] **Update Sleep Staging Logic description** from `PPG + IMU` to **`MAX30102 HR Ratio (BPM / Base BPM) + HRV (RMSSD)`**.
- [ ] **Update BOM & Battery Runtime** to match the actual **3.7V 400 mAh Li-Po (`582728`)** and **3-Pin Haptic Module (Onboard SMD Driver)** + insert your real VOM current & voltage numbers from Experiment 3.
- [ ] **Insert Real Evidence into Report Section IV & Slides:**
  - Photo of the actual soldered prototype.
  - Web Dashboard screenshots of **HOLD (Deep Sleep)** and **WAKE (Optimal Light/REM)**.
  - Excel plot of **Avg BPM, HRV (RMSSD), and Motor PWM vs. Time** from the Serial CSV log.
  - Completed `ΔBPM` accuracy table and VOM rail/current table.
