
#include <Wire.h>
#include "Adafruit_INA3221.h"
#include <LiquidCrystal_I2C.h>

#define LCD_ADDRESS 0x27

// Three independent MOSFET control outputs
const uint8_t pwmPins[3] = {9, 5, 3};

// Billing rate: Rs 5 per hour
#define BILLING_RATE 5.0

// Current thresholds in Amperes
#define START_CURRENT 0.08
#define STOP_CURRENT  0.04

// Initial PWM values
// Start at zero for safe testing.
// Change to 255 after verifying the power stages.
int pwm[3] = {0, 0, 0};

LiquidCrystal_I2C lcd(LCD_ADDRESS, 16, 2);
Adafruit_INA3221 ina3221;

// Sensor measurements
float voltage[3];
float current[3];

float totalCurrent = 0;

// Charging session management
unsigned long sessionStart[3] = {0, 0, 0};
unsigned long savedTime[3] = {0, 0, 0};

bool sessionRunning[3] = {false, false, false};

// LCD management
uint8_t displayPage = 0;

unsigned long lastDisplayChange = 0;

const unsigned long DISPLAY_INTERVAL = 3000;


// ------------------------------------------------
// LCD ROW PRINTING (16 CHARACTERS)
// ------------------------------------------------

void printRow(uint8_t row, String message)
{
    lcd.setCursor(0, row);

    if (message.length() > 16)
        message = message.substring(0, 16);

    lcd.print(message);

    for (int i = message.length(); i < 16; i++)
        lcd.print(" ");
}


// ------------------------------------------------
// SET PWM OUTPUTS
// ------------------------------------------------

void updatePWM()
{
    for (uint8_t i = 0; i < 3; i++)
    {
        analogWrite(pwmPins[i], pwm[i]);
    }
}


// ------------------------------------------------
// SETUP
// ------------------------------------------------

void setup()
{
    Serial.begin(115200);

    Wire.begin();

    lcd.init();
    lcd.backlight();

    // Initialize three PWM outputs
    for (uint8_t i = 0; i < 3; i++)
    {
        pinMode(pwmPins[i], OUTPUT);
        analogWrite(pwmPins[i], 0);
    }

    lcd.setCursor(0, 0);
    lcd.print("Smart EV Charger");

    lcd.setCursor(0, 1);
    lcd.print("Initializing...");

    Serial.println("Smart EV Charging System");

    // Initialize INA3221
    if (!ina3221.begin(0x40, &Wire))
    {
        Serial.println("INA3221 NOT FOUND!");

        lcd.clear();
        lcd.print("INA3221 ERROR");

        while (1);
    }

    Serial.println("INA3221 Found!");

    ina3221.setAveragingMode(INA3221_AVG_16_SAMPLES);

    // Configure three shunt resistors
    for (uint8_t i = 0; i < 3; i++)
    {
        ina3221.setShuntResistance(i, 0.05);
    }

    ina3221.setPowerValidLimits(3.0, 15.0);

    updatePWM();

    delay(1500);

    lcd.clear();
}


// ------------------------------------------------
// READ INA3221
// ------------------------------------------------

void readSensors()
{
    totalCurrent = 0;

    for (uint8_t i = 0; i < 3; i++)
    {
        voltage[i] = ina3221.getBusVoltage(i);

        current[i] =
            ina3221.getCurrentAmps(i) * 1000.0;

        totalCurrent += current[i];
    }
}


// ------------------------------------------------
// CHARGING SESSION MANAGEMENT
// ------------------------------------------------

void updateSessions()
{
    unsigned long now = millis();

    for (uint8_t i = 0; i < 3; i++)
    {
        float currentA = current[i] / 1000.0;

        // Charging started
        if (!sessionRunning[i] &&
            currentA >= START_CURRENT)
        {
            sessionRunning[i] = true;

            sessionStart[i] = now;

            Serial.print("C");
            Serial.print(i + 1);
            Serial.println(" STARTED");
        }

        // Charging stopped
        if (sessionRunning[i] &&
            currentA <= STOP_CURRENT)
        {
            savedTime[i] += now - sessionStart[i];

            sessionRunning[i] = false;

            Serial.print("C");
            Serial.print(i + 1);
            Serial.println(" STOPPED");
        }
    }
}


// ------------------------------------------------
// GET SESSION TIME
// ------------------------------------------------

unsigned long getSessionTime(uint8_t channel)
{
    unsigned long elapsed = savedTime[channel];

    if (sessionRunning[channel])
    {
        elapsed += millis() - sessionStart[channel];
    }

    return elapsed;
}


// ------------------------------------------------
// BILLING
// ------------------------------------------------

float calculateBill(uint8_t channel)
{
    float hours = getSessionTime(channel) / 3600000.0;

    return hours * BILLING_RATE;
}


// ------------------------------------------------
// MONITORING DISPLAY PAGE 1
// ------------------------------------------------

void showMonitoring1()
{
    printRow(0,
        "Total:" +
        String(totalCurrent / 1000.0, 2) + "A");

    printRow(1,
        "C1:" +
        String(current[0] / 1000.0, 2) +
        "A");
}


// ------------------------------------------------
// MONITORING DISPLAY PAGE 2
// ------------------------------------------------

void showMonitoring2()
{
    printRow(0,
        "C2:" +
        String(current[1] / 1000.0, 2) + "A");

    printRow(1,
        "C3:" +
        String(current[2] / 1000.0, 2) + "A");
}


// ------------------------------------------------
// BILLING DISPLAY
// ------------------------------------------------

void showBilling(uint8_t channel)
{
    unsigned long minutes =
        getSessionTime(channel) / 60000;

    printRow(0,
        "C" + String(channel + 1) +
        (sessionRunning[channel] ? " Charging" : " Stopped"));

    printRow(1,
        String(minutes) + " min Rs " +
        String(calculateBill(channel), 2));
}


// ------------------------------------------------
// SERIAL MONITOR
// ------------------------------------------------

void printSerialData()
{
    Serial.println("\n------------------------");

    Serial.print("Total Current: ");
    Serial.print(totalCurrent, 2);
    Serial.println(" mA");

    for (uint8_t i = 0; i < 3; i++)
    {
        Serial.print("CH");
        Serial.print(i + 1);

        Serial.print(" | Voltage: ");
        Serial.print(voltage[i], 2);

        Serial.print(" V | Current: ");
        Serial.print(current[i], 2);

        Serial.print(" mA | PWM: ");
        Serial.print(pwm[i]);

        Serial.print(" | Time: ");
        Serial.print(getSessionTime(i) / 60000);

        Serial.print(" min | Bill: Rs ");
        Serial.println(calculateBill(i), 2);
    }
}


// ------------------------------------------------
// MAIN LOOP
// ------------------------------------------------

void loop()
{
    readSensors();

    updateSessions();

    updatePWM();

    printSerialData();

    // Five display pages
    if (millis() - lastDisplayChange >= DISPLAY_INTERVAL)
    {
        lastDisplayChange = millis();

        displayPage++;

        if (displayPage > 4)
            displayPage = 0;

        lcd.clear();

        switch (displayPage)
        {
            case 0:
                showMonitoring1();
                break;

            case 1:
                showMonitoring2();
                break;

            case 2:
                showBilling(0);
                break;

            case 3:
                showBilling(1);
                break;

            case 4:
                showBilling(2);
                break;
        }
    }

    delay(200);
}
