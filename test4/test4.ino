
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

#define LCD_ADDRESS 0x27

LiquidCrystal_I2C lcd(LCD_ADDRESS, 20, 4);

bool lcdFound = false;

void i2cScanner()
{
  byte error;
  int devices = 0;

  Serial.println("\n---------------------------");
  Serial.println("       I2C SCANNER");
  Serial.println("---------------------------");

  for (byte address = 1; address < 127; address++)
  {
    Wire.beginTransmission(address);
    error = Wire.endTransmission();

    if (error == 0)
    {
      Serial.print("I2C device found at: 0x");

      if (address < 16)
        Serial.print("0");

      Serial.println(address, HEX);

      devices++;

      if (address == LCD_ADDRESS)
        lcdFound = true;
    }
  }

  Serial.println("---------------------------");

  if (devices == 0)
  {
    Serial.println("No I2C devices found!");
  }
  else
  {
    Serial.print("Total devices found: ");
    Serial.println(devices);
  }

  Serial.println("---------------------------\n");
}

void setup()
{
  Serial.begin(9600);
  Wire.begin();

  delay(500);

  Serial.println("\nATmega328P I2C LCD TEST");

  i2cScanner();

  if (lcdFound)
  {
    Serial.println("LCD detected. Initializing...");

    lcd.init();
    lcd.backlight();

    lcd.setCursor(3, 0);
    lcd.print("Hello, world!");

    lcd.setCursor(2, 1);
    lcd.print("Ywrobot Arduino!");

    lcd.setCursor(0, 2);
    lcd.print("Arduino LCM IIC 2004");

    lcd.setCursor(2, 3);
    lcd.print("Power By Ec-yuan!");

    Serial.println("LCD initialized successfully.");
  }
  else
  {
    Serial.println("LCD not detected at 0x27.");
  }
}

void loop()
{
}
