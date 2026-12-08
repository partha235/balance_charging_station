
#include <Wire.h>
#include "Adafruit_INA3221.h"

#define PWM_PIN 9

Adafruit_INA3221 ina3221;

int pwm = 0;

void setup()
{
    pinMode(PWM_PIN, OUTPUT);

    Serial.begin(115200);
    Wire.begin();

    Serial.println("PWM + INA3221 Monitoring");

    // Initialize INA3221
    if (!ina3221.begin(0x40, &Wire))
    {
        Serial.println("INA3221 not found!");
        while (1);
    }

    Serial.println("INA3221 Found!");

    // Configure averaging
    ina3221.setAveragingMode(INA3221_AVG_16_SAMPLES);

    // Configure shunt resistance
    for (uint8_t i = 0; i < 3; i++)
    {
        ina3221.setShuntResistance(i, 0.05);
    }

    // Power valid limits
    ina3221.setPowerValidLimits(3.0, 15.0);
}

void loop()
{
    // Increase PWM
    analogWrite(PWM_PIN, pwm);

    Serial.println("\n---------------------------");

    Serial.print("PWM: ");
    Serial.print(pwm);

    Serial.print(" | Duty: ");
    Serial.print((pwm * 100.0) / 255);
    Serial.println("%");

    // Read all INA3221 channels
    for (uint8_t i = 0; i < 3; i++)
    {
        float voltage = ina3221.getBusVoltage(i);
        float current = ina3221.getCurrentAmps(i) * 1000;

        Serial.print("Channel ");
        Serial.print(i + 1);

        Serial.print(" | Voltage: ");
        Serial.print(voltage, 2);
        Serial.print(" V");

        Serial.print(" | Current: ");
        Serial.print(current, 2);
        Serial.println(" mA");
    }

    // Increase PWM by 20
    pwm += 20;

    // Reset PWM after maximum
    if (pwm > 255)
    {
        pwm = 0;
    }

    delay(200);
}
