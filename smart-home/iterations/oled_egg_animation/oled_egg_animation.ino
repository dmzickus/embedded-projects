#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128 // OLED display width, in pixels
#define SCREEN_HEIGHT 64 // OLED display height, in pixels

#define OLED_RESET     -1 // Reset pin # (or -1 if sharing Arduino reset pin)
#define SCREEN_ADDRESS 0x3C
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

#define BUZZER_PIN 15
#define CLK_PIN 16
#define DT_PIN 14
#define SW_PIN 12

// Variables to store the encoder state
int encoderPos = 0;
int lastClkState;

// Variable for the switch
bool switchPressed = false;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50; // milliseconds

int seconds = 0;
int minutes = 0;
int hours = 0;
int increment = 30; // seconds
int total_seconds = 0;

void setup() {
  Serial.begin(9600);

  // Set pin modes
  pinMode(CLK_PIN, INPUT_PULLUP); // Use internal pull-up resistors
  pinMode(DT_PIN, INPUT_PULLUP);
  pinMode(SW_PIN, INPUT_PULLUP);

  // Read the initial state of the CLK pin
  lastClkState = digitalRead(CLK_PIN);

  // Wait for display
  delay(500);

  // SSD1306_SWITCHCAPVCC = generate display voltage from 3.3V internally
  if(!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println(F("SSD1306 allocation failed"));
    for(;;); // Don't proceed, loop forever
  }

  eggDanceWithSound(1800);

}

void beep(int freq, int ms) {
  tone(BUZZER_PIN, freq, ms);
  delay(ms);
  noTone(BUZZER_PIN);
}

void drawEgg(int x, int y, bool step) {
  // Egg body
  display.fillEllipse(x, y, 14, 18, SSD1306_WHITE);

  // Eyes
  display.fillCircle(x - 4, y - 3, 1, SSD1306_BLACK);
  display.fillCircle(x + 4, y - 3, 1, SSD1306_BLACK);

  // Smile
  display.drawLine(x - 3, y + 2, x + 3, y + 2, SSD1306_BLACK);

  // Arms
  if (step) {
    display.drawLine(x - 14, y, x - 22, y - 6, SSD1306_WHITE);
    display.drawLine(x + 14, y, x + 22, y - 2, SSD1306_WHITE);
  } else {
    display.drawLine(x - 14, y, x - 22, y - 2, SSD1306_WHITE);
    display.drawLine(x + 14, y, x + 22, y - 6, SSD1306_WHITE);
  }

  // Legs
  if (step) {
    display.drawLine(x - 6, y + 18, x - 10, y + 26, SSD1306_WHITE);
    display.drawLine(x + 6, y + 18, x + 10, y + 22, SSD1306_WHITE);
  } else {
    display.drawLine(x - 6, y + 18, x - 10, y + 22, SSD1306_WHITE);
    display.drawLine(x + 6, y + 18, x + 10, y + 26, SSD1306_WHITE);
  }
}

void eggDanceWithSound(uint16_t durationMs) {
  uint32_t start = millis();
  bool step = false;

  while (millis() - start < durationMs) {
    display.clearDisplay();

    int x = 64 + (step ? -4 : 4);
    int y = 32;

    drawEgg(x, y, step);
    display.display();

    // happy clicky sounds
    tone(BUZZER_PIN, step ? 1200 : 900, 120);
    delay(160);
    noTone(BUZZER_PIN);

    step = !step;
  }
}

void drawCrackedEgg(int x, int y, int stage) {

  // left shell
  if (stage < 4) {
    display.fillEllipse(x - stage * 2, y, 14, 18, SSD1306_WHITE);
  }

  // right shell
  if (stage < 4) {
    display.fillEllipse(x + stage * 2, y, 14, 18, SSD1306_WHITE);
  }

  // crack line
  if (stage >= 1) {
    display.drawLine(x - 6, y - 10, x - 2, y - 2, SSD1306_BLACK);
    display.drawLine(x - 2, y - 2, x + 4, y + 2, SSD1306_BLACK);
    display.drawLine(x + 4, y + 2, x + 1, y + 10, SSD1306_BLACK);
  }

  // falling shell effect
  if (stage >= 4) {
    display.fillEllipse(x - 16, y + 18 + stage * 2, 10, 12, SSD1306_WHITE);
    display.fillEllipse(x + 16, y + 18 + stage * 2, 10, 12, SSD1306_WHITE);
  }
}

void eggCrackAnimation() {

  for (int stage = 0; stage < 7; stage++) {
    display.clearDisplay();

    drawCrackedEgg(64, 32, stage);
    display.display();

    // crack sounds
    if (stage < 3) {
      beep(1400 - stage * 200, 60);
    } else {
      beep(600 - stage * 50, 90);
    }

    delay(140);
  }

  // finished jingle
  beep(1200, 120);
  beep(1600, 120);
  beep(2000, 200);
}

void update_timer(int update) {
  if (total_seconds + update >= 0) {  // no negative times; also protects from overflows
    total_seconds += update;
    seconds += update;
    minutes += seconds / 60; // capture seconds overflow
    seconds %= 60; // just the seconds part
    hours += minutes / 60; // capture minutes overflow
    minutes %= 60;  // just the minutes part
  }
}

void loop() {
  eggDanceWithSound(1800);  // start
  delay(3000);
  eggCrackAnimation();      // end
  delay(3000);
}