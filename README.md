# Bio-Sensing Smartwatch for Sleep Stage Classification & Intelligent Alarm

**Hanoi University of Science and Technology (HUST)** — School of Electrical & Electronic Engineering (SEEE)  
**Course:** ET2040E — Electronic Devices (Class `176181`)  
**Instructor:** TS. Hoàng Quang Huy  
**Group 14 (N14):**
- **Nguyễn Hồng Anh** (`202514631`, ET-E4 02) — Hardware, Empirical Testing & Documentation
- **Nguyễn Trung Ngọc Bảo** (`202514642`, ET-E4 01) — Circuit Assembly, Firmware & DSP

---

## Project Overview

A compact, low-cost (`< 300,000 VND`) wearable bio-sensing smartwatch built around the **ESP32-C3 Super Mini** and **MAX30102** optical PPG sensor. It tracks real-time heart rate (`BPM`) and heart rate variability (`HRV RMSSD`), classifies nocturnal sleep stages (`Deep N3`, `Light N1/N2`, `REM / Wake`), and triggers a silent PWM-ramped haptic alarm inside a configurable smart wake-up window to prevent sleep inertia.

> **For partner handover & remaining test instructions, see [`HANDOVER_GUIDE.md`](./HANDOVER_GUIDE.md).**

---

## Circuit & Hardware Architecture (Verified Soldered Build)

![SmartWatch N14 Circuit Illustration](./docs/diagrams/SmartWatch_N14_Circuit_OptionA.png)

### Actual Hardware Bill of Materials (BOM)
| Subsystem | Component | Key Pins / Notes |
|---|---|---|
| **MCU** | ESP32-C3 Super Mini (`22.5 × 18 mm`) | RISC-V 160 MHz, `GPIO 8` (SDA), `GPIO 9` (SCL), `GPIO 3` (PWM) |
| **Optical PPG** | MAX30102 Pulse Oximeter (`0x57`) | `VIN → 3.3`, `GND → G`, `SDA → 8`, `SCL → 9` (100 kHz I²C) |
| **Haptic Alert** | 3-Pin Coin Vibration Motor Module | Onboard SMD transistor driver + flyback diode (`VCC → Switched V_BAT`, `GND → G`, `IN → 3`) |
| **Power & Charge** | 3.7V 400 mAh Li-Po (`582728`) + TP4056 Type-C | Protected TP4056 (`DW01A`), `B+/B-` to Li-Po, `OUT+` via SPDT slide switch to `5V` |
| **Power Control** | Mini SPDT Slide Switch | Isolates battery during USB-C flashing (`COM ← OUT+`, `ON → 5V`) |

*(A reference discrete `2N3904` NPN BJT switching schematic for ET2040E theory is also stored in [`docs/diagrams/SmartWatch_N14_Circuit_2N3904.png`](./docs/diagrams/SmartWatch_N14_Circuit_2N3904.png).)*

---

## Key Firmware Features (`firmware/SmartWatch_N14/SmartWatch_N14.ino`)

- **100% Standalone Local Web Dashboard (No Blynk/Cloud Required):**
  - **Dual-Mode Wi-Fi (`WIFI_AP_STA`):** Connects to a 2.4 GHz router (so your PC/phone keeps Internet) **and** hosts a built-in offline hotspot (`SmartWatch_N14` / `12345678` at `http://192.168.4.1`) for reliable classroom demos.
  - Controls: **`BAT BAO THUC`** (Arm Smart Alarm), **`TAT / HUY`** (Stop/Cancel), **`LAY BPM NEN`** (Calibrate Resting Baseline), **`TEST RUNG`** (Manual Motor Test), and **`TAM DUNG (PAUSE)`**.
- **Non-Blocking PPG & HRV DSP:**
  - Hardware-averaged MAX30102 FIFO sampling (`100 Hz / 4 = 25 Hz`, Red+IR mode, IR threshold `15,000`).
  - Rolling 4-beat average BPM + 10-beat IBI ring buffer with ±30% missed-beat outlier rejection for stable `HRV (RMSSD)`.
- **Smart Wake-Up Window Logic:**
  - **Hold in Deep Sleep (`N3`):** Defers alarm when `BPM < 88%` of `Base BPM` and `RMSSD < 50 ms`.
  - **Optimal Early Wake (`Light N1/N2` or `REM / Wake`):** Triggers smooth PWM ramp (`100 → 255`) inside the wake window.
  - **Hard Limit Failsafe (`T_target`):** Forces wake-up at `0 s` remaining so the user never oversleeps.
- **1 Hz USB Serial CSV Telemetry:**
  - Outputs `Time_s,IR_Raw,Instant_BPM,Avg_BPM,IBI_ms,HRV_RMSSD,Sleep_Stage,Alarm_Armed,Motor_PWM` ready for direct Excel plotting.

---

## Repository Structure

```text
SmartWatch_N14/
├── README.md                                  # Project overview & quick start
├── HANDOVER_GUIDE.md                          # Completed work report & step-by-step partner guide
├── firmware/
│   └── SmartWatch_N14/
│       └── SmartWatch_N14.ino                 # Verified ESP32-C3 Arduino firmware
├── docs/
│   └── diagrams/
│       ├── SmartWatch_N14_Circuit_OptionA.png # Final soldered circuit diagram (for slides/report)
│       └── SmartWatch_N14_Circuit_2N3904.png  # Reference discrete 2N3904 BJT schematic
└── data/
    ├── README.md                              # Measurement & CSV logging guide
    └── measurement_log_template.csv           # Template for empirical test results
```

---

## Quick Start (Arduino IDE 2.x)

1. **Flip the battery slide switch OFF** before plugging USB-C into the ESP32-C3.
2. Open `firmware/SmartWatch_N14/SmartWatch_N14.ino` in Arduino IDE.
3. Install library: **SparkFun MAX3010x Pulse and Proximity Sensor Library**.
4. Configure board settings:
   - **Tools → Board → esp32 → `ESP32C3 Dev Module`**
   - **Tools → `USB CDC On Boot` → `Enabled`**
5. Optional: Enter your 2.4 GHz Wi-Fi name/password in `HOME_SSID` / `HOME_PASS` (lines 17–18), or leave `HOME_PASS` blank to use offline `SmartWatch_N14` (`192.168.4.1`).
6. Upload and open **Serial Monitor (`115200` baud)**.
