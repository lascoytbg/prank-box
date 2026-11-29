# Prank Box

Battery-powered ESP32-C3 prank box.  
Motion (via GY-61 ADXL335 analog accelerometer) keeps the board awake and arms an arcade button.  
Pressing the button while armed plays a random MP3 from a DFPlayer Mini SD card.  
The button is ignored until the track finishes. After a period of rest the board returns to deep sleep.

**Note:** The GY-61 has analog outputs only (no digital interrupt). The sketch uses short timer wakes to poll the axes. True zero-current motion wake needs an external comparator circuit.

## Hardware

| Component              | Notes                                      |
|------------------------|--------------------------------------------|
| ESP32-C3               | Super Mini or similar                      |
| DFPlayer Mini          | + microSD with MP3 files + small speaker   |
| GY-61 (ADXL335)        | Analog 3-axis accelerometer                |
| Arcade button          | Momentary, normally open to GND            |
| Battery                | LiPo / Li-ion + appropriate charger/protection |

### Suggested Pinout (ESP32-C3)

| Signal          | GPIO | Connection                     |
|-----------------|------|--------------------------------|
| Button          | 3    | Button to GND (internal pull-up) |
| Accel X         | 0    | GY-61 XOUT (ADC1)              |
| Accel Y         | 1    | GY-61 YOUT (ADC1)              |
| Accel Z         | 2    | GY-61 ZOUT (ADC1)              |
| DFPlayer TX     | 10   | ESP TX → DF RX                 |
| DFPlayer RX     | 4    | ESP RX ← DF TX                 |
| DF BUSY         | 5    | Optional (LOW while playing)   |
| Power / GND     | —    | Common 3.3 V / GND             |

Adjust the constants at the top of the sketch if your board layout differs.  
Prefer ADC1 pins (GPIO 0–4) for the accelerometer.

## SD Card

- Format FAT32
- Place MP3 files in the root (or `mp3/` folder)
- Files are numbered by the DFPlayer (order depends on copy sequence)
- The sketch uses `readFileCounts()` and `play(random)`

## Libraries

Install via Arduino Library Manager:

- **DFRobotDFPlayerMini**

## Board Settings

- Board: **ESP32C3 Dev Module**
- USB CDC On Boot: **Enabled**

## Operation

1. Power on → baseline calibrated, button armed.
2. Move / shake the box → stays awake and armed.
3. Press button → random track plays, button disabled.
4. Track ends → button re-armed.
5. No motion for 30 s (configurable) → deep sleep.
6. Every 2 s the board wakes briefly, samples the GY-61; motion keeps it awake, rest returns to sleep.

Tune `MOTION_THRESHOLD` and `WAKE_INTERVAL_MS` in the sketch for sensitivity vs battery life.

## Files

```
prank-box/
└── PrankBox/
    └── PrankBox.ino
```

Open the `PrankBox` folder in the Arduino IDE and upload.

## License

MIT
