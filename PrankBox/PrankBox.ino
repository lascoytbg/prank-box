/*
 * Prank Box - ESP32-C3
 * Battery-powered box with:
 * - Arcade button (armed only after motion)
 * - GY-61 ADXL335 analog accelerometer (motion detection by sampling)
 * - DFPlayer Mini + SD card + speaker (random MP3)
 *
 * Behavior:
 * - ESP deep-sleeps when at rest
 * - Wakes periodically (timer) to sample the ADXL335
 * - If motion is detected it stays awake and arms the button
 * - Button press while armed plays a random track
 * - Button ignored while track is playing
 * - After rest timeout, returns to deep sleep
 *
 * Note: GY-61 has no digital interrupt. True zero-current motion wake
 * requires an external comparator. This version uses short timer wakes
 * to poll the analog axes (low average power).
 *
 * Libraries required:
 * - DFRobotDFPlayerMini
 *
 * Board: ESP32C3 Dev Module (or Super Mini)
 * Tools -> USB CDC On Boot = Enabled
 *
 * Pin assignments (ESP32-C3 ADC1 pins preferred):
 * Button     : GPIO 3  (to GND, internal pull-up)
 * Accel X    : GPIO 0
 * Accel Y    : GPIO 1
 * Accel Z    : GPIO 2
 * DFPlayer TX: GPIO 10 (ESP TX -> DF RX)
 * DFPlayer RX: GPIO 4  (ESP RX <- DF TX)
 * DF BUSY    : GPIO 5  (optional, LOW while playing)
 */

#include <Arduino.h>
#include "DFRobotDFPlayerMini.h"
#include "esp_sleep.h"

// ==================== PINS ====================
const int PIN_BUTTON   = 3;
const int PIN_ACCEL_X  = 0;   // ADC1
const int PIN_ACCEL_Y  = 1;   // ADC1
const int PIN_ACCEL_Z  = 2;   // ADC1
const int PIN_DF_TX    = 10;  // ESP TX  -> DFPlayer RX
const int PIN_DF_RX    = 4;   // ESP RX  <- DFPlayer TX
const int PIN_DF_BUSY  = 5;

// ==================== TIMING / THRESHOLDS ====================
const unsigned long REST_TIMEOUT_MS   = 30000;   // no motion while awake -> sleep
const unsigned long WAKE_INTERVAL_MS  = 2000;    // timer wake while sleeping
const int           MOTION_THRESHOLD  = 80;      // ADC counts deviation (tune)
const unsigned long DEBOUNCE_MS       = 50;
const int           FALLBACK_TRACKS   = 10;      // used if file count fails

// ==================== OBJECTS ====================
DFRobotDFPlayerMini myDFPlayer;
HardwareSerial DFSerial(1);

// ==================== STATE (survives deep sleep) ====================
RTC_DATA_ATTR int baselineX = 0;
RTC_DATA_ATTR int baselineY = 0;
RTC_DATA_ATTR int baselineZ = 0;
RTC_DATA_ATTR bool baselineValid = false;

bool buttonArmed = false;
bool playing     = false;
unsigned long lastMotionTime = 0;
unsigned long lastButtonCheck = 0;
int totalFiles = 0;

// ==================== HELPERS ====================
void readAccel(int &x, int &y, int &z) {
  x = analogRead(PIN_ACCEL_X);
  y = analogRead(PIN_ACCEL_Y);
  z = analogRead(PIN_ACCEL_Z);
}

void updateBaseline() {
  int x, y, z;
  long sx = 0, sy = 0, sz = 0;
  const int samples = 8;
  for (int i = 0; i < samples; i++) {
    readAccel(x, y, z);
    sx += x; sy += y; sz += z;
    delay(5);
  }
  baselineX = sx / samples;
  baselineY = sy / samples;
  baselineZ = sz / samples;
  baselineValid = true;
}

bool isMotionDetected() {
  if (!baselineValid) {
    updateBaseline();
    return false;
  }
  int x, y, z;
  readAccel(x, y, z);
  int dx = abs(x - baselineX);
  int dy = abs(y - baselineY);
  int dz = abs(z - baselineZ);
  return (dx > MOTION_THRESHOLD || dy > MOTION_THRESHOLD || dz > MOTION_THRESHOLD);
}

void goToSleep() {
  Serial.println("Rest detected – entering deep sleep");
  Serial.flush();
  esp_sleep_enable_timer_wakeup(WAKE_INTERVAL_MS * 1000ULL);
  esp_deep_sleep_start();
}

void playRandomTrack() {
  if (totalFiles < 1) return;
  int track = random(1, totalFiles + 1);
  Serial.print("Playing track ");
  Serial.println(track);
  myDFPlayer.play(track);
  playing = true;
  buttonArmed = false;
}

bool isPlaying() {
  if (digitalRead(PIN_DF_BUSY) == LOW) return true;
  if (myDFPlayer.available()) {
    uint8_t type = myDFPlayer.readType();
    if (type == DFPlayerPlayFinished) return false;
  }
  return playing;
}

// ==================== SETUP ====================
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== Prank Box awake ===");

  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_DF_BUSY, INPUT_PULLUP);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  // DFPlayer
  DFSerial.begin(9600, SERIAL_8N1, PIN_DF_RX, PIN_DF_TX);
  delay(100);
  if (!myDFPlayer.begin(DFSerial, false, true)) {
    Serial.println("DFPlayer init failed – check wiring / SD card");
  } else {
    Serial.println("DFPlayer OK");
    delay(500);                          // let module finish init
    myDFPlayer.outputDevice(DFPLAYER_DEVICE_SD);
    delay(200);
    myDFPlayer.volume(25);

    totalFiles = myDFPlayer.readFileCounts();
    if (totalFiles < 1) {
      // retry once
      delay(300);
      totalFiles = myDFPlayer.readFileCounts();
    }
    if (totalFiles < 1) {
      totalFiles = FALLBACK_TRACKS;      // still try to play
      Serial.println("File count failed – using fallback");
    }
    Serial.print("Files on SD: ");
    Serial.println(totalFiles);
  }

  // Check why we woke
  esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  if (cause == ESP_SLEEP_WAKEUP_TIMER) {
    if (isMotionDetected()) {
      Serial.println("Motion detected – staying awake, button ARMED");
      buttonArmed = true;
      lastMotionTime = millis();
      updateBaseline();   // refresh rest baseline
    } else {
      Serial.println("No motion – back to sleep");
      goToSleep();
    }
  } else {
    // First boot or other
    Serial.println("Boot – calibrating baseline, button ARMED");
    updateBaseline();
    buttonArmed = true;
    lastMotionTime = millis();
  }
}

// ==================== LOOP ====================
void loop() {
  unsigned long now = millis();

  if (isMotionDetected()) {
    lastMotionTime = now;
    if (!buttonArmed && !playing) {
      buttonArmed = true;
      Serial.println("Motion – button re-armed");
    }
  }

  if (buttonArmed && !playing && (now - lastButtonCheck > DEBOUNCE_MS)) {
    lastButtonCheck = now;
    if (digitalRead(PIN_BUTTON) == LOW) {
      playRandomTrack();
    }
  }

  if (playing && !isPlaying()) {
    playing = false;
    buttonArmed = true;
    Serial.println("Track finished – button re-armed");
    lastMotionTime = now;
    updateBaseline();
  }

  if (!playing && (now - lastMotionTime > REST_TIMEOUT_MS)) {
    goToSleep();
  }

  delay(20);
}
