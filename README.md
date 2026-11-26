# Prank Box

Battery-powered ESP32-C3 prank box.  
Motion (via GY-521 MPU-6050) wakes the board and arms an arcade button.  
Pressing the button while armed plays a random MP3 from a DFPlayer Mini SD card.  
The button is ignored until the track finishes. After a period of rest the board returns to deep sleep.

## Hardware

| Component              | Notes                                      |
|------------------------|--------------------------------------------|
| ESP32-C3               | Super Mini or similar                      |
| DFPlayer Mini          | + microSD with MP3 files + small speaker   |
| GY-521 MPU-6050        | Accelerometer / motion interrupt           |
| Arcade button          | Momentary, normally open to GND            |
| Battery                | LiPo / Li-ion + appropriate charger/protection |

### Suggested Pinout (ESP32-C3)

| Signal          | GPIO | Connection                     |
|-----------------|------|--------------------------------|
| Button          | 3    | Button to GND (internal pull-up) |
| MPU SDA         | 6    | MPU SDA                        |
| MPU SCL         | 7    | MPU SCL                        |
| MPU INT         | 0    | MPU INT (active-low wake)      |
| DFPlayer TX     | 10   | ESP TX → DF RX                 |
| DFPlayer RX     | 4    | ESP RX ← DF TX                 |
| DF BUSY         | 5    | Optional (LOW while playing)   |
| Power / GND     | —    | Common 3.3 V / GND             |

Adjust the constants at the top of the sketch if your board layout differs.

## SD Card

- Format FAT32
- Place MP3 files in the root (or `mp3/` folder)
- Files are numbered by the DFPlayer (order depends on copy sequence)
- The sketch uses `readFileCounts()` and `play(random)`

## Libraries

Install via Arduino Library Manager:

- **DFRobotDFPlayerMini**
- **Adafruit MPU6050**
- **Adafruit Unified Sensor**
- **Adafruit BusIO**

## Board Settings

- Board: **ESP32C3 Dev Module**
- USB CDC On Boot: **Enabled**

## Operation

1. Power on → button is armed.
2. Shake / move the box → stays awake and armed.
3. Press button → random track plays, button disabled.
4. Track ends → button re-armed.
5. No motion for 30 s (configurable) → deep sleep.
6. Motion on MPU INT → wake and re-arm.

## Files

```
prank-box/
└── PrankBox/
    └── PrankBox.ino
```

Open the `PrankBox` folder in the Arduino IDE and upload.

## License

MIT
