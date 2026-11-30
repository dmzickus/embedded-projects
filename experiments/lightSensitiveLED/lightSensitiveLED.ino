#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 20, 4);  // Set the LCD address to 0x27 (check your LCD's datasheet)

int ldrPin = A0;  // Photoresistor connected to analog pin A0
int pwmPin = 9;    // PWM pin connected to the base of the transistor

void setup() {
  lcd.begin(20, 4);   // Initialize the LCD
  lcd.clear();        // Clear the screen
  //lcd.backlight();
  pinMode(pwmPin, OUTPUT);  // Set PWM pin as output
  Serial.begin(9600); // Start Serial Monitor to see LDR values
}

void loop() {
  // Read the value from the photoresistor (voltage divider)
  int ldrValue = analogRead(ldrPin);

  // Map the LDR value (0-1023) to a PWM range (255-0) for inverse control
  int brightness = map(ldrValue, 0, 1023, 0, 255);  // Inverse mapping

  // Send raw LDR value to the Serial Monitor for debugging
  Serial.print("LDR Value: ");
  Serial.print(ldrValue);
  Serial.print("  Mapped Brightness: ");
  Serial.println(brightness);

  // Control the backlight brightness with PWM
  analogWrite(pwmPin, brightness);

  // Display the current brightness level on the LCD
  lcd.setCursor(0, 0);
  lcd.print("LDR Value: ");
  lcd.print(ldrValue);
  lcd.print("   ");
  lcd.setCursor(0, 1);
  lcd.print("Brightness: ");
  lcd.print(brightness);
  lcd.print("   ");

  delay(100);  // Small delay for stability
}
