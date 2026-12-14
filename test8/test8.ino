
#include <Wire.h>
#include "Adafruit_INA3221.h"
#include <LiquidCrystal_I2C.h>

// ---------------- HARDWARE ----------------

#define LCD_ADDRESS 0x27

const byte pwmPins[3] = {9, 5, 3};
byte lowCurrentCount[3] = {0, 0, 0};
const byte DISCONNECT_CONFIRM_COUNT = 3;

LiquidCrystal_I2C lcd(LCD_ADDRESS, 16, 2);
Adafruit_INA3221 ina3221;

// ---------------- SETTINGS ----------------

const float SHUNT_OHMS = 0.05;

const float CONNECT_THRESHOLD_A = 0.08;
const float DISCONNECT_THRESHOLD_A = 0.04;

const int PWM_ZERO_INPUT   = 0;
const int PWM_ONE_INPUT    = 255;
const int PWM_TWO_INPUTS   = 150;
const int PWM_THREE_INPUTS = 50;

const unsigned long STARTUP_SETTLE_MS = 1000;
const unsigned long DETECTION_INTERVAL_MS = 1000;

// Periodic detection when no loads are connected
const unsigned long PROBE_INTERVAL_MS = 2000;
const unsigned long PROBE_DURATION_MS = 1000;

const byte SAMPLE_COUNT = 5;

const float RATE_PER_HOUR = 5.0;

// ---------------- SESSION DATA ----------------

bool connected[3] = {false, false, false};

unsigned long sessionStart[3] = {0, 0, 0};
unsigned long sessionElapsed[3] = {0, 0, 0};

float currentA[3] = {0, 0, 0};

unsigned long lastDetectionTime = 0;
unsigned long lastLCDTime = 0;
unsigned long lastSerialTime = 0;
unsigned long lastProbeTime = 0;

bool probing = false;
unsigned long probeStartTime = 0;

byte lcdPage = 0;
int currentPWM = 0;

// ---------------- PWM CONTROL ----------------

void setAllPWM(int value) {
  currentPWM = value;

  for (byte i = 0; i < 3; i++) {
    analogWrite(pwmPins[i], value);
  }
}

// ---------------- INA3221 ----------------

float readCurrent(byte channel) {
  float total = 0;

  for (byte i = 0; i < SAMPLE_COUNT; i++) {
    total += ina3221.getCurrentAmps(channel);
    delay(10);
  }

  return total / SAMPLE_COUNT;
}

void readAllCurrents() {
  for (byte i = 0; i < 3; i++) {
    currentA[i] = readCurrent(i);
  }
}

// ---------------- CONNECTION COUNT ----------------

byte countConnected() {
  byte count = 0;

  for (byte i = 0; i < 3; i++) {
    if (connected[i]) {
      count++;
    }
  }

  return count;
}

// ---------------- PWM ALLOCATION ----------------

void applyPWMAllocation() {
  byte count = countConnected();

  if (count == 0) {
    setAllPWM(PWM_ZERO_INPUT);
  }
  else if (count == 1) {
    setAllPWM(PWM_ONE_INPUT);
  }
  else if (count == 2) {
    setAllPWM(PWM_TWO_INPUTS);
  }
  else {
    setAllPWM(PWM_THREE_INPUTS);
  }

  Serial.print("Connected inputs: ");
  Serial.println(count);

  Serial.print("Common PWM: ");
  Serial.println(currentPWM);
}

// ---------------- STARTUP DETECTION ----------------

void detectStartupLoads() {
  Serial.println("\nStartup detection...");

  setAllPWM(255);
  delay(STARTUP_SETTLE_MS);

  readAllCurrents();

  Serial.println("--- STARTUP CURRENT TEST ---");

  for (byte i = 0; i < 3; i++) {
    Serial.print("Channel ");
    Serial.print(i + 1);
    Serial.print(" Current: ");
    Serial.print(currentA[i] * 1000.0, 2);
    Serial.println(" mA");

    connected[i] =
      (currentA[i] >= CONNECT_THRESHOLD_A);

    if (connected[i]) {
      sessionStart[i] = millis();

      Serial.print("Input ");
      Serial.print(i + 1);
      Serial.println(" detected");
    }
    else {
      Serial.print("Input ");
      Serial.print(i + 1);
      Serial.println(" not detected");
    }
  }

  applyPWMAllocation();

  lastProbeTime = millis();
}

// ---------------- PERIODIC LOAD DETECTION ----------------

void detectConnections() {

  // Finish an active detection pulse
  if (probing) {

    if (millis() - probeStartTime >= PROBE_DURATION_MS) {

      readAllCurrents();

      Serial.println("--- PROBE CURRENT TEST ---");

      bool changed = false;

      for (byte i = 0; i < 3; i++) {

        Serial.print("Channel ");
        Serial.print(i + 1);
        Serial.print(": ");
        Serial.print(currentA[i] * 1000.0, 2);
        Serial.println(" mA");

        if (!connected[i] &&
            currentA[i] >= CONNECT_THRESHOLD_A) {

          connected[i] = true;
          sessionStart[i] = millis();

          Serial.print("New input connected: ");
          Serial.println(i + 1);

          changed = true;
        }
      }

      probing = false;

      if (changed) {
        applyPWMAllocation();
      }
      else {
        applyPWMAllocation();
      }

      return;
    }

    return;
  }

  // Normal current monitoring
  if (millis() - lastDetectionTime < DETECTION_INTERVAL_MS) {
    return;
  }

  lastDetectionTime = millis();

  readAllCurrents();

  bool changed = false;

  for (byte i = 0; i < 3; i++) {

    if (!connected[i]) {

      if (currentA[i] >= CONNECT_THRESHOLD_A) {

        connected[i] = true;
        sessionStart[i] = millis();

        Serial.print("New input connected: ");
        Serial.println(i + 1);

        changed = true;
      }
    }
    else {

        if (currentA[i] < DISCONNECT_THRESHOLD_A) {
            lowCurrentCount[i]++;
    
            if (lowCurrentCount[i] >= DISCONNECT_CONFIRM_COUNT) {
    
                sessionElapsed[i] += millis() - sessionStart[i];
                sessionStart[i] = 0;
                connected[i] = false;
                lowCurrentCount[i] = 0;
    
                Serial.print("Input disconnected: ");
                Serial.println(i + 1);
    
                changed = true;
            }
        }
        else {
            lowCurrentCount[i] = 0;
        }
    }
  }

  if (changed) {
    applyPWMAllocation();
  }

  // If all channels are empty, periodically test for new loads
  if (countConnected() == 0) {

    if (millis() - lastProbeTime >= PROBE_INTERVAL_MS) {

      Serial.println("Starting load detection pulse...");

      setAllPWM(255);

      probing = true;
      probeStartTime = millis();
      lastProbeTime = millis();
    }
  }
}

// ---------------- BILLING ----------------

unsigned long getSessionTime(byte channel) {

  if (connected[channel]) {
    return sessionElapsed[channel] +
           (millis() - sessionStart[channel]);
  }

  return sessionElapsed[channel];
}

float getBill(byte channel) {

  float hours = getSessionTime(channel) / 3600000.0;

  return hours * RATE_PER_HOUR;
}

// ---------------- LCD ----------------

void updateLCD() {

  if (millis() - lastLCDTime < 3000) {
    return;
  }

  lastLCDTime = millis();

  lcd.clear();

  switch (lcdPage) {

    case 0:

      lcd.setCursor(0, 0);
      lcd.print("Inputs:");
      lcd.print(countConnected());
      lcd.print("/3");

      lcd.setCursor(0, 1);
      lcd.print("Total:");
      lcd.print(currentA[0] + currentA[1] + currentA[2], 2);
      lcd.print("A");

      break;

    case 1:
    case 2:
    case 3: {

      byte ch = lcdPage - 1;

      lcd.setCursor(0, 0);
      lcd.print("Channel ");
      lcd.print(ch + 1);

      lcd.setCursor(0, 1);
      lcd.print(currentA[ch] * 1000.0, 0);
      lcd.print("mA ");
      lcd.print(connected[ch] ? "ON" : "OFF");

      break;
    }

    case 4:
    case 5:
    case 6: {

      byte ch = lcdPage - 4;

      lcd.setCursor(0, 0);
      lcd.print("C");
      lcd.print(ch + 1);
      lcd.print(" Rs:");
      lcd.print(getBill(ch), 2);

      lcd.setCursor(0, 1);
      lcd.print("Time:");
      lcd.print(getSessionTime(ch) / 60000);
      lcd.print(" min");

      break;
    }
  }

  lcdPage++;

  if (lcdPage > 6) {
    lcdPage = 0;
  }
}

// ---------------- SERIAL MONITOR ----------------

void printSerialData() {

  if (millis() - lastSerialTime < 1000) {
    return;
  }

  lastSerialTime = millis();

  Serial.println("-----------------------");

  Serial.print("Connected inputs: ");
  Serial.println(countConnected());

  Serial.print("Common PWM: ");
  Serial.println(currentPWM);

  for (byte i = 0; i < 3; i++) {

    Serial.print("C");
    Serial.print(i + 1);

    Serial.print(" | Current: ");
    Serial.print(currentA[i] * 1000.0, 1);
    Serial.print(" mA | ");

    Serial.print(connected[i] ? "CONNECTED" : "EMPTY");

    Serial.print(" | Bill: Rs ");
    Serial.println(getBill(i), 2);
  }
}

// ---------------- SETUP ----------------

void setup() {

  Serial.begin(9600);
  Wire.begin();

  for (byte i = 0; i < 3; i++) {
    pinMode(pwmPins[i], OUTPUT);
  }

  setAllPWM(0);

  lcd.init();
  lcd.backlight();

  lcd.setCursor(0, 0);
  lcd.print("Smart Charging");

  lcd.setCursor(0, 1);
  lcd.print("Initializing...");

  if (!ina3221.begin(0x40)) {

    setAllPWM(0);

    lcd.clear();
    lcd.print("INA3221 ERROR");

    Serial.println("INA3221 not found!");

    while (1) {
      delay(100);
    }
  }

  for (byte i = 0; i < 3; i++) {
    ina3221.setShuntResistance(i, SHUNT_OHMS);
  }

  ina3221.setAveragingMode(INA3221_AVG_16_SAMPLES);
  ina3221.setPowerValidLimits(3.0, 15.0);

  delay(500);

  detectStartupLoads();

  lastDetectionTime = millis();
  lastLCDTime = millis();
  lastSerialTime = millis();
}

// ---------------- MAIN LOOP ----------------

void loop() {

  detectConnections();

  readAllCurrents();

  updateLCD();

  printSerialData();
}
