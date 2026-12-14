
#include <Wire.h>
#include "Adafruit_INA3221.h"
#include <LiquidCrystal_I2C.h>

#define LCD_ADDRESS 0x27
#define PWM_PIN 9

LiquidCrystal_I2C lcd(LCD_ADDRESS, 20, 4);
Adafruit_INA3221 ina3221;

int pwm = 0;

void setup()
{
    pinMode(PWM_PIN, OUTPUT);

    Serial.begin(115200);
    Wire.begin();

    lcd.init();
    lcd.backlight();

    lcd.setCursor(0, 0);
    lcd.print("PWM + INA3221");

    Serial.println("PWM + INA3221 Monitoring");

    // Initialize INA3221
    if (!ina3221.begin(0x40, &Wire))
    {
        Serial.println("INA3221 not found!");

        lcd.setCursor(0, 1);
        lcd.print("INA3221 NOT FOUND");

        while (1);
    }

    Serial.println("INA3221 Found!");

    lcd.setCursor(0, 1);
    lcd.print("INA3221 Found!");

    // Configure averaging
    ina3221.setAveragingMode(INA3221_AVG_16_SAMPLES);

    // Configure shunt resistance
    for (uint8_t i = 0; i < 3; i++)
    {
        ina3221.setShuntResistance(i, 0.05);
    }

    // Power valid limits
    ina3221.setPowerValidLimits(3.0, 15.0);

    delay(1000);
    lcd.clear();
}

void loop()
{
    analogWrite(PWM_PIN, pwm);

    float voltage[3];
    float current[3];

    Serial.println("\n---------------------------");

    Serial.print("PWM: ");
    Serial.print(pwm);

    Serial.print(" | Duty: ");
    Serial.print((pwm * 100.0) / 255);
    Serial.println("%");

    // Read INA3221 channels
    for (uint8_t i = 0; i < 3; i++)
    {
        voltage[i] = ina3221.getBusVoltage(i);
        current[i] = ina3221.getCurrentAmps(i) * 1000;

        Serial.print("Channel ");
        Serial.print(i + 1);

        Serial.print(" | Voltage: ");
        Serial.print(voltage[i], 2);
        Serial.print(" V");

        Serial.print(" | Current: ");
        Serial.print(current[i], 2);
        Serial.println(" mA");
    }

    // LCD display
    lcd.setCursor(0, 0);
    lcd.print("PWM:");
    lcd.print(pwm);
    lcd.print(" Duty:");
    lcd.print((pwm * 100) / 255);
    lcd.print("%   ");

    for (uint8_t i = 0; i < 3; i++)
    {
        lcd.setCursor(0, i + 1);

        lcd.print("CH");
        lcd.print(i + 1);
        lcd.print(" V:");
        lcd.print(voltage[i], 2);
        lcd.print(" I:");
        lcd.print(current[i], 1);
        lcd.print("mA ");
    }

    // Increase PWM
    pwm += 20;

    if (pwm > 255)
    {
        pwm = 0;
    }

    delay(200);
}
