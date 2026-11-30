#include <Wire.h> // Required for I2C communication
#include <LiquidCrystal_I2C.h> // Library for I2C LCD control

// Create an LCD object with the I2C address, number of columns, and number of rows
// Common addresses are 0x27 or 0x3F. You might need to find the correct address for your module.
LiquidCrystal_I2C lcd(0x27, 16, 2); // For a 16x2 LCD with address 0x27

// Define the pins for the rotary encoder
const int CLK_PIN = 13; // Clock pin
const int DT_PIN = 12;  // Data pin
const int SW_PIN = 14;  // Switch pin

// Variables to store the encoder state
int encoderPos = 0;
int lastClkState;

// Variable for the switch
bool switchPressed = false;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50; // milliseconds

void setup() {
  Serial.begin(9600); // Initialize serial communication for debugging

  // Set pin modes
  pinMode(CLK_PIN, INPUT_PULLUP); // Use internal pull-up resistors
  pinMode(DT_PIN, INPUT_PULLUP);
  pinMode(SW_PIN, INPUT_PULLUP);

  // Read the initial state of the CLK pin
  lastClkState = digitalRead(CLK_PIN);

  // Initialize the LCD
  lcd.init(); 
  // Turn on the LCD backlight
  lcd.backlight();
}

void loop() {
  // Read the current state of the CLK pin
  int currentClkState = digitalRead(CLK_PIN);

  // Check for rotation
  if (currentClkState != lastClkState) { // If the CLK pin state has changed
    if (digitalRead(DT_PIN) != currentClkState) { // Check DT pin to determine direction
      encoderPos++; // Clockwise rotation
    } else {
      encoderPos--; // Counter-clockwise rotation
    }
    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print("Encoder Position: ");
    lcd.setCursor(0,1);
    lcd.print(encoderPos);
  }
  lastClkState = currentClkState; // Update the last CLK state

  // Check for switch press (with debouncing)
  int reading = digitalRead(SW_PIN);
  if (reading == LOW) { // If the switch is pressed (LOW because of pull-up)
    if ((millis() - lastDebounceTime) > debounceDelay) {
      if (!switchPressed) { // Only trigger once per press
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("Switch Pressed!");
        switchPressed = true;
        // Add your desired action for switch press here
      }
      lastDebounceTime = millis();
    }
  } else {
    // Reset switchPressed when the button is released
    if (switchPressed) {
      switchPressed = false;
    }
  }

  // Optional: Add a small delay to prevent excessive CPU usage, if not using interrupts
  delay(1);
}