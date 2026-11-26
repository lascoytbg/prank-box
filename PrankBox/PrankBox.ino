/*
 * Prank Box - ESP32-C3
 * Battery-powered box with:
 * - Arcade button (armed only after motion)
 * - GY-521 MPU-6050 (motion wake + rest detection)
 * - DFPlayer Mini + SD card + speaker (random MP3)
 *
 * Behavior:
 * - ESP sleeps (deep sleep) when at rest for REST_TIMEOUT_MS
 * - Motion on MPU wakes ESP and arms the button
 * - Button press while armed plays a random track
 * - Button ignored while track is playing
 * - After rest, sleeps again
 *
 * Libraries required (Arduino Library Manager):
 * - DFRobotDFPlayerMini
 * - Adafruit MPU6050
 * - Adafruit Unified Sensor
 * - Adafruit BusIO
 *
 * Board: ESP32C3 Dev Module (or Super Mini)
 * Tools -> USB CDC On Boot = Enabled
 *
 * Pin assignments (adjust if needed for your board):
 * Button     : GPIO 3  (to GND, internal pull-up)
 * MPU SDA    : GPIO 6
 * MPU SCL    : GPIO 7
 * MPU INT    : GPIO 0  (active-low motion interrupt for deep-sleep wake)
 * DFPlayer RX: GPIO 10 (connect to DF TX? Wait: ESP TX -> DF RX)
 * DFPlayer TX: GPIO 4  (ESP RX <- DF TX)
 * DF BUSY    : GPIO 5  (optional but recommended, low while playing)
 */

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include "DFRobotDFPlayerMini.h"
#include "esp_sleep.h"

// ==================== PINS ====================
const int PIN_BUTTON     = 3;
const int PIN_MPU_SDA    = 6;
const int PIN_MPU_SCL    = 7;
const int PIN_MPU_INT    = 0;   // Must support deep-sleep wake
const int PIN_DF_TX      = 10;  // ESP TX  -> DFPlayer RX
const int PIN_DF_RX      = 4;   // ESP RX  <- DFPlayer TX
const int PIN_DF_BUSY    = 5;   // DF BUSY pin (LOW = playing)

// ==================== TIMING ====================
const unsigned long REST_TIMEOUT_MS   = 30000;  // 30 s of no motion -> sleep
const unsigned long MOTION_THRESHOLD  = 200;    // raw accel delta (tune)
const unsigned long DEBOUNCE_MS       = 50;

// ==================== OBJECTS ====================
Adafruit_MPU6050 mpu;
DFRobotDFPlayerMini myDFPlayer;
HardwareSerial DFSerial(1);

// ==================== STATE ====================
bool buttonArmed = false;
bool playing     = false;
unsigned long lastMotionTime = 0;
unsigned long lastButtonCheck = 0;
int totalFiles = 0;

// ==================== HELPERS ====================
void configureMPUMotionInterrupt() {
  // Basic motion detection so INT goes low on movement
  mpu.setMotionDetectionThreshold(2);   // sensitivity (lower = more sensitive)
  mpu.setMotionDetectionDuration(5);
  mpu.setInterruptPinLatch(true);
  mpu.setInterruptPinPolarity(true);    // active low
  mpu.setMotionInterrupt(true);
}

bool isMotionDetected() {
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  float mag = sqrt(a.acceleration.x * a.acceleration.x +
                   a.acceleration.y * a.acceleration.y +
                   a.acceleration.z * a.acceleration.z);
  // Simple threshold around 1g + noise
  return (fabs(mag - 9.8) > 1.5);
}

void goToSleep() {
  Serial.println("Rest detected – entering deep sleep");
  Serial.flush();

  // Arm MPU interrupt for wake
  configureMPUMotionInterrupt();
  delay(50);

  esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_MPU_INT, 0);  // wake on LOW
  esp_deep_sleep_start();
}

void playRandomTrack() {
  if (totalFiles < 1) return;
  int track = random(1, totalFiles + 1);
  Serial.print("Playing track ");
  Serial.println(track);
  myDFPlayer.play(track);
  playing = true;
  buttonArmed = false;  // disable until done
}

bool isPlaying() {
  // Prefer BUSY pin if wired
  if (digitalRead(PIN_DF_BUSY) == LOW) return true;
  // Fallback: check library messages
  if (myDFPlayer.available()) {
    uint8_t type = myDFPlayer.readType();
    if (type == DFPlayerPlayFinished) return false;
  }
  return playing;
}

// ==================== SETUP ====================
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== Prank Box awake ===");

  // Button
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_DF_BUSY, INPUT_PULLUP);

  // DFPlayer
  DFSerial.begin(9600, SERIAL_8N1, PIN_DF_RX, PIN_DF_TX);
  if (!myDFPlayer.begin(DFSerial, false, true)) {
    Serial.println("DFPlayer init failed – check wiring / SD card");
  } else {
    Serial.println("DFPlayer OK");
    myDFPlayer.volume(25);
    totalFiles = myDFPlayer.readFileCounts();
    Serial.print("Files on SD: ");
    Serial.println(totalFiles);
  }

  // MPU-6050
  Wire.begin(PIN_MPU_SDA, PIN_MPU_SCL);
  if (!mpu.begin(0x68, &Wire)) {
    Serial.println("MPU6050 not found");
  } else {
    Serial.println("MPU6050 OK");
    mpu.setAccelerometerRange(MPU6050_RANGE_4_G);
    configureMPUMotionInterrupt();
  }

  // On any wake (boot or interrupt) arm the button
  buttonArmed = true;
  lastMotionTime = millis();
  Serial.println("Button ARMED – press to play random track");
}

// ==================== LOOP ====================
void loop() {
  unsigned long now = millis();

  // --- Motion detection (keeps awake / resets timer) ---
  if (isMotionDetected()) {
    lastMotionTime = now;
    if (!buttonArmed && !playing) {
      buttonArmed = true;
      Serial.println("Motion – button re-armed");
    }
  }

  // --- Button handling ---
  if (buttonArmed && !playing && (now - lastButtonCheck > DEBOUNCE_MS)) {
    lastButtonCheck = now;
    if (digitalRead(PIN_BUTTON) == LOW) {
      playRandomTrack();
    }
  }

  // --- Track finished? ---
  if (playing && !isPlaying()) {
    playing = false;
    buttonArmed = true;  // re-arm after track ends
    Serial.println("Track finished – button re-armed");
    lastMotionTime = now;
  }

  // --- Rest timeout -> sleep ---
  if (!playing && (now - lastMotionTime > REST_TIMEOUT_MS)) {
    goToSleep();
  }

  delay(20);
}
