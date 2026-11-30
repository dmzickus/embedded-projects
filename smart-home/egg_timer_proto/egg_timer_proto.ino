#include <Wire.h> // Required for I2C communication
#include <LiquidCrystal_I2C.h> // Library for I2C LCD control

// Create an LCD object with the I2C address, number of columns, and number of rows
// Common addresses are 0x27 or 0x3F. You might need to find the correct address for your module.
LiquidCrystal_I2C lcd(0x27, 16, 2); // For a 16x2 LCD with address 0x27

// Define the pins for the rotary encoder
const int CLK_PIN = 13; // Clock pin
const int DT_PIN = 12;  // DT pin (like delta rotation)
const int SW_PIN = 14;  // Switch pin
const int BZR_PIN = 33;

// Variables to store the encoder state
int encoderPos = 0;
int lastClkState;

// Variable for the switch
bool switchPressed = false;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50; // milliseconds

// Variables for the timer
int timer = 0;
bool started = false;
bool finished = true;
int minute_digits = 1;
int last_minute_digits = 1;
int hour_digits = 0;
int last_hour_digits = 0;
unsigned long last_time = millis();
unsigned long wait_time = 1000;
unsigned long held_time = 0;
unsigned long held_wait_time = 1000;

void printTime() {
  int hours = timer / 3600;
  int hours_digits_temp = hours == 0 ? 0 : String(hours).length();
  if (last_hour_digits > hours_digits_temp) lcd.clear();
  last_hour_digits = hours_digits_temp;
  int offset = 0;
  for (; offset < hour_digits - hours_digits_temp; offset++) {
    lcd.setCursor(offset,1);
    lcd.print(0);
  }
  if (offset > 0 && hours_digits_temp == 0) {
    lcd.setCursor(offset, 1);
    lcd.print(":");
    offset++;
  }
  if (hours_digits_temp > 0) {
    lcd.setCursor(offset,1);
    lcd.print(hours);
    offset += hours_digits_temp;
    lcd.setCursor(offset,1);
    lcd.print(":");
    offset++;
  }
  int minutes = (timer / 60) % 60;
  int minute_digits_temp = String(minutes).length();
  if (last_minute_digits > minute_digits_temp && hours_digits_temp == 0) lcd.clear();
  last_minute_digits = minute_digits_temp;
  lcd.setCursor(0,0);
  lcd.print("Time Left: ");
  for (; offset < minute_digits - minute_digits_temp; offset++) {
    lcd.setCursor(offset,1);
    lcd.print(0);
  }
  if (hours_digits_temp > 0 && minute_digits_temp < 2) {
    lcd.setCursor(offset, 1);
    lcd.print(0);
    offset++;
  }
  lcd.setCursor(offset, 1);
  lcd.print(minutes);
  offset += minute_digits_temp;
  lcd.setCursor(offset, 1);
  lcd.print(":");
  offset++;
  int seconds = timer % 60;
  int seconds_offset = String(seconds).length();
  lcd.setCursor(offset, 1);
  if (seconds < 10) {
    lcd.print(0);
    offset++;
    lcd.setCursor(offset, 1);
  }
  lcd.print(seconds);
}

void setup() {
  Serial.begin(9600); // Initialize serial communication for debugging

  // Set pin modes
  pinMode(CLK_PIN, INPUT_PULLUP); // Use internal pull-up resistors
  pinMode(DT_PIN, INPUT_PULLUP);
  pinMode(SW_PIN, INPUT_PULLUP);
  pinMode(BZR_PIN, INPUT);

  // Read the initial state of the CLK pin
  lastClkState = digitalRead(CLK_PIN);

  // Initialize the LCD
  lcd.init(); 
  // Turn on the LCD backlight
  lcd.backlight();

  lcd.setCursor(0,0);
  printTime();
}

void startSound() {
  tone(BZR_PIN, 1400, 60);
  delay(70);
  tone(BZR_PIN, 1800, 100);
}

void stopSound() {
  tone(BZR_PIN, 1600, 70);
  delay(80);
  tone(BZR_PIN, 1200, 120);
}

void printSwitch() {
  if(!started) {
    lcd.clear();
    started = true;
    finished = false;
    startSound();
  } else {
    lcd.setCursor(0,0);
    lcd.print("Timer Stopped!"); // works bc same length as above
    started = false;
    stopSound();
  }
}

void finishedSound() {
  tone(BZR_PIN, 1500, 120);
  delay(150);
  tone(BZR_PIN, 2000, 120);
  delay(150);
  tone(BZR_PIN, 1800, 200);
}

void incSound() {
  tone(BZR_PIN, 1700, 35);
}

void decSound() {
  tone(BZR_PIN, 1300, 35);
}

void resetSound() {
  tone(BZR_PIN, 1600, 80);
  delay(100);
  tone(BZR_PIN, 1400, 80);
  delay(100);
  tone(BZR_PIN, 1000, 180);
}

void loop() {
  // Read the current state of the CLK pin
  int currentClkState = digitalRead(CLK_PIN);

  // Check for rotation
  if (currentClkState != lastClkState && !started) { // If the CLK pin state has changed
    if (digitalRead(DT_PIN) != currentClkState) { // Check DT pin to determine direction
      timer += 30;
      incSound();
    } else {
      timer = timer == 0 ? 0 : timer - 30;
      decSound();
    }
    if (finished) { // still setting the timer
      minute_digits = String((timer / 60) % 60).length(); // yeah yeah yeah
      hour_digits = (timer / 3600) == 0 ? 0 : String((timer / 3600)).length();
    }
    printTime();
  }
  lastClkState = currentClkState; // Update the last CLK state

  // Check for switch press (with debouncing)
  int reading = digitalRead(SW_PIN);
  if (reading == LOW) { // If the switch is pressed (LOW because of pull-up)
    if ((millis() - lastDebounceTime) > debounceDelay) {
      if (!switchPressed) { // Only trigger once per press
        if (timer > 0) {
          printSwitch();
          switchPressed = true;
          held_time = millis();
        }
      } else {
        // Check for switch being held
        // Reset timer to 0, finished true, started false
        // Play cool sound
        if (held_time > 0 && millis() - held_time > held_wait_time) {
          held_time = 0;
          timer = 0;
          finished = true;
          started = false;
          minute_digits = 1;
          hour_digits = 0;
          lcd.clear();
          printTime();
          resetSound();
        }
      }
      lastDebounceTime = millis();
    }
  } else {
    // Reset switchPressed when the button is released
    if (switchPressed) {
      switchPressed = false;
    }
  }

  // Decrement timer
  if (millis() - last_time > wait_time && started) {
    timer--;
    printTime();
    last_time = millis();
    if (timer == 0) {
      started = false;
      finished = true;
      finishedSound();
    }
  }

  // Optional: Add a small delay to prevent excessive CPU usage, if not using interrupts
  delay(1);
}