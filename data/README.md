# Empirical Measurement & CSV Data Guide

Store your captured lab CSV files and Excel charts in this folder:

1. `smart_alarm_run.csv` — Copy directly from Arduino IDE Serial Monitor (`115200` baud) starting from the header line:
   ```text
   Time_s,IR_Raw,Instant_BPM,Avg_BPM,IBI_ms,HRV_RMSSD,Sleep_Stage,Alarm_Armed,Motor_PWM
   ```
2. `measurement_log_template.csv` — Fill in your `ΔBPM` accuracy comparisons (watch vs. reference) and VOM electrical measurements (`5V` rail, `3.3V` rail, `I_avg`, `I_peak`) for Report Section IV.

See [`../HANDOVER_GUIDE.md`](../HANDOVER_GUIDE.md) for the exact step-by-step test procedures.
