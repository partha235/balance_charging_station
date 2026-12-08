//  to check the dimming of led

#define PWM_PIN 9

void setup()
{
    pinMode(PWM_PIN, OUTPUT);
    Serial.begin(9600);
}

void loop()
{
    for (int pwm = 0; pwm <= 255; pwm=pwm+20)
    {
        analogWrite(PWM_PIN, pwm);

        Serial.print("PWM: ");
        Serial.print(pwm);
        Serial.print(" | Duty: ");
        Serial.print((pwm * 100.0) / 255);
        Serial.println("%");

        delay(200);
    }   
}