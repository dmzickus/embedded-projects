#include <Keypad.h>

// Pin definitions
const int GREEN_LED = 1;   // TX
const int RED_LED = 3;     // RX
const int YELLOW_LED = 16; // D0
const int BUZZER = 15;     // D8

// Keypad setup
const byte ROWS = 4;
const byte COLS = 3;
char keys[ROWS][COLS] = {
  {'1','2','3'},
  {'4','5','6'},
  {'7','8','9'},
  {'*','0','#'}
};
byte rowPins[ROWS] = {5, 4, 0, 2};    // D1, D2, D3, D4
byte colPins[COLS] = {14, 12, 13};     // D5, D6, D7

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// System variables
String correctPin = "1234";  // Change this to your desired PIN
String enteredPin = "";
bool systemArmed = false;
bool alarmTriggered = false;
unsigned long alarmStartTime = 0;
const unsigned long ALARM_DURATION = 5000; // 5 seconds

void setup() {
  Serial.begin(115200);
  
  // Initialize pins
  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  pinMode(YELLOW_LED, OUTPUT);
  pinMode(BUZZER, OUTPUT);
  
  // Turn off all LEDs
  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, LOW);
  digitalWrite(YELLOW_LED, LOW);
  digitalWrite(BUZZER, LOW);
  
  Serial.println("ESP8266 Alarm System Ready");
  Serial.println("Press # to arm");
  Serial.println("Enter PIN and press * to disarm");
}

void loop() {
  char key = keypad.getKey();
  
  if (key) {
    handleKeyPress(key);
  }
  
  // Handle alarm sequence
  if (alarmTriggered) {
    handleAlarm();
  }
}

// Beep function for passive buzzer
void beep(int duration) {
  unsigned long startTime = millis();
  while (millis() - startTime < duration) {
    digitalWrite(BUZZER, HIGH);
    delayMicroseconds(500);  // ~2kHz frequency
    digitalWrite(BUZZER, LOW);
    delayMicroseconds(500);
  }
}

// Alarm beep with different frequency
void alarmBeep(int duration) {
  unsigned long startTime = millis();
  while (millis() - startTime < duration) {
    digitalWrite(BUZZER, HIGH);
    delayMicroseconds(250);  // ~4kHz frequency (higher pitch for alarm)
    digitalWrite(BUZZER, LOW);
    delayMicroseconds(250);
  }
}

void handleKeyPress(char key) {
  Serial.print("Key pressed: ");
  Serial.println(key);
  
  // Beep for each key press (short beep)
  beep(100);
  
  if (key == '#') {
    // Arm the system (# replaces A)
    armSystem();
  }
  else if (key == '*') {
    // Submit PIN
    checkPin();
  }
  else if (key >= '0' && key <= '9') {
    // Add digit to entered PIN
    if (enteredPin.length() < 10) {  // Limit PIN length
      enteredPin += key;
      Serial.print("Entered PIN: ");
      for (int i = 0; i < enteredPin.length(); i++) {
        Serial.print("*");
      }
      Serial.println();
    }
  }
}

void armSystem() {
  if (!systemArmed) {
    systemArmed = true;
    enteredPin = "";
    
    // Turn on yellow LED
    digitalWrite(YELLOW_LED, HIGH);
    digitalWrite(GREEN_LED, LOW);
    digitalWrite(RED_LED, LOW);
    
    // Confirmation beeps
    beep(200);
    delay(100);
    beep(200);
    
    Serial.println("System ARMED");
  }
}

void checkPin() {
  Serial.print("Checking PIN: ");
  for (int i = 0; i < enteredPin.length(); i++) {
    Serial.print("*");
  }
  Serial.println();
  
  if (enteredPin == correctPin) {
    // Correct PIN
    correctPinEntered();
  } else {
    // Incorrect PIN
    incorrectPinEntered();
  }
  
  enteredPin = "";  // Clear entered PIN
}

void correctPinEntered() {
  systemArmed = false;
  
  // Turn on green LED
  digitalWrite(GREEN_LED, HIGH);
  digitalWrite(YELLOW_LED, LOW);
  digitalWrite(RED_LED, LOW);
  
  // Double beep for success
  beep(150);
  delay(100);
  beep(150);
  
  Serial.println("Correct PIN! System DISARMED");
  
  // Keep green LED on for 2 seconds
  delay(2000);
  digitalWrite(GREEN_LED, LOW);
}

void incorrectPinEntered() {
  // Turn on red LED
  digitalWrite(RED_LED, HIGH);
  digitalWrite(YELLOW_LED, LOW);
  digitalWrite(GREEN_LED, LOW);
  
  // Long beep for incorrect PIN
  beep(1000);
  
  Serial.println("Incorrect PIN!");
  
  // Keep red LED on for 2 seconds
  delay(2000);
  
  // Return to armed state if system was armed
  if (systemArmed) {
    digitalWrite(RED_LED, LOW);
    digitalWrite(YELLOW_LED, HIGH);
  } else {
    digitalWrite(RED_LED, LOW);
  }
}

void triggerAlarm() {
  alarmTriggered = true;
  alarmStartTime = millis();
  
  Serial.println("!! ALARM TRIGGERED !!");
}

void handleAlarm() {
  unsigned long currentTime = millis();
  unsigned long elapsedTime = currentTime - alarmStartTime;
  
  // Check if alarm duration has passed
  if (elapsedTime >= ALARM_DURATION) {
    // Stop alarm and return to previous state
    alarmTriggered = false;
    digitalWrite(RED_LED, LOW);
    
    if (systemArmed) {
      digitalWrite(YELLOW_LED, HIGH);
    }
    
    Serial.println("Alarm sequence ended");
    return;
  }
  
  // Flash red LED and sound alarm (repeat every 500ms)
  unsigned long cycleTime = elapsedTime % 500;
  
  if (cycleTime < 250) {
    digitalWrite(RED_LED, HIGH);
    digitalWrite(YELLOW_LED, LOW);
    digitalWrite(GREEN_LED, LOW);
    alarmBeep(50); // Short burst of alarm sound
  } else {
    digitalWrite(RED_LED, LOW);
  }
}