#include <LiquidCrystal_I2C.h>

const int pinCLK = 15;   // Rotary encoder CLK
const int pinDT  = 14;   // Rotary encoder DT
const int pinSW  = 12;   // Rotary push button

const int size_x = 16;
const int size_y = 2;
LiquidCrystal_I2C lcd(0x27, size_x, size_y);

int lastCLK = HIGH;
 
void setup () 
{
  lcd.init(); //maybe important too
  lcd.backlight(); //very important to actually see the lcd

  Serial.begin(9600);
  pinMode(pinCLK, INPUT_PULLUP);
  pinMode(pinDT, INPUT_PULLUP);
  pinMode(pinSW, INPUT_PULLUP);
  
  lcd.setCursor(0, 0);
  lcd.print("Hello");
  lcd.setCursor(0, 1);
  lcd.print("World");
}
 
void loop () {
  // Rotary encoder
  int currentCLK = digitalRead(pinCLK);
  if (currentCLK != lastCLK && currentCLK == LOW) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Spin: ");
    Serial.print("Spin: ");
    lcd.setCursor(0, 1);
    if (digitalRead(pinDT) != LOW) {
      lcd.print("increase");
      Serial.println("increase");
    } else {
      Serial.println("decrease");
      lcd.print("decrease");
    }
  }
  lastCLK = currentCLK;

  // Push button
  if (digitalRead(pinSW) == LOW) {
    delay(50); // debounce
    if (digitalRead(pinSW) == LOW) {
      int count = 20;
      while (digitalRead(pinSW) == LOW && count > 0) { // press and hold
        delay(50);
        count--;
      }
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Button pressed: ");
      Serial.print("Button pressed: ");
      lcd.setCursor(0, 1);
      if (count > 0) {
        lcd.print("toggle");
        Serial.println("toggle");
      } else {
        lcd.print("reset");
        Serial.println("reset");
      }
      while(digitalRead(pinSW) == LOW); // wait for release
    }
  }
}