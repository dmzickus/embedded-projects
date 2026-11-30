const int keypad_pin = 13;
const int yellow_pin = 12;
const int red_pin = 14;
const int green_pin = 27;
const int buzzer_pin = 26;
const int door_pin = 25;

const char symbols[16] = {'1', '2', '3', 'A', '4', '5', '6', 'B', '7', '8', '9', 'C', '*', '0', '#', 'D'};
const int values[16] = {4097, 2700, 1910, 1400, 950, 770, 680, 580, 470, 410, 370, 340, 290, 260, 240, 220}; // voltages which the symbols are ALWAYS less than

bool armed = false;
bool alarming = false;
bool door_opened = false; // assume door starts closed
bool door_closed = true;
const char* pin = "1234";
String typed = "";
unsigned int last_time = millis();
unsigned int wait_time = 10000;

void setup() {
  pinMode(keypad_pin, INPUT);
  pinMode(yellow_pin, OUTPUT);
  pinMode(red_pin, OUTPUT);
  pinMode(green_pin, OUTPUT);
  pinMode(buzzer_pin, OUTPUT);
  pinMode(door_pin, INPUT_PULLUP);

  Serial.begin(9600);
}

void disarm_sound() {
  tone(buzzer_pin, 1200, 80);
  delay(90);
  tone(buzzer_pin, 1800, 120);
}

void disarm() {
  armed = false;
  alarming = false;
  digitalWrite(yellow_pin, LOW);
  digitalWrite(green_pin, HIGH);
  disarm_sound();
  digitalWrite(green_pin, LOW);
}

void wrong_pin_sound() {
  tone(buzzer_pin, 400, 120);
  delay(150);
  tone(buzzer_pin, 400, 200);
}

void wrong_pin() {
  digitalWrite(red_pin, HIGH);
  wrong_pin_sound();
  digitalWrite(red_pin, LOW);
}

void enter() {
  if (strcmp(typed.c_str(), pin) == 0) {
    disarm();
  } else {
    wrong_pin();
  }
  typed = "";
}

void arm_sound() {
  tone(buzzer_pin, 800, 80);
  delay(100);
  tone(buzzer_pin, 1200, 80);
  delay(100);
  tone(buzzer_pin, 1600, 120);
}

void arm() {
  armed = true;
  digitalWrite(yellow_pin, HIGH);
  arm_sound();
}

void digit_sound() {
  tone(buzzer_pin, 1200, 60);
}

void clear_sound() {
  tone(buzzer_pin, 1200, 60);
  delay(80);
  tone(buzzer_pin, 800, 60);
}

void alarm_sound() {
  digitalWrite(red_pin, HIGH);
  for (int i = 0; i < 60; i++) {
    tone(buzzer_pin, 3200, 80);
    delay(90);
    tone(buzzer_pin, 2600, 80);
    delay(90);
  }
  digitalWrite(red_pin, LOW);
}

void alarm() {
  if (armed) {
    alarming = true;
    alarm_sound();
  }
}

void readSymbol(char c) {
  if (c == 'B' || c == 'C') {
    // do nothing
  } else if(c == 'D') {
    //alarm();
  } else if (c == '#') {
    clear_sound();
    typed = "";
  } else if (c == '*') {
    enter();
  } else if (c == 'A') {
    if (!armed) {
      arm();
    }
  } else {
    // 0 - 9
    digit_sound();
    typed += c;
  }
}

void door_open_sound() {
  tone(buzzer_pin, 1600, 60);
  delay(80);
  tone(buzzer_pin, 1800, 60);
  delay(80);

  
  tone(buzzer_pin, 2000, 120);
}

void door_open() {
  door_opened = true;
  door_closed = false;
  door_open_sound();
}

void door_close_sound() {
  tone(buzzer_pin, 2000, 60);
  delay(80);
  tone(buzzer_pin, 1800, 60);
  delay(80);
  tone(buzzer_pin, 1600, 120);
}

void door_close() {
  door_opened = false;
  door_closed = true;
  door_close_sound();
}

void loop() {
  delay(50); // debounce
  int value = analogRead(keypad_pin);
  if (value != 0) {
    for (int i = 15; i >= 0; i--) {
      if (value < values[i]) {
        readSymbol(symbols[i]);
        value = 5000; // no break :(
      }
    }
    while(analogRead(keypad_pin) > 0);
  } else {
    if (((digitalRead(door_pin) == HIGH && armed) || alarming) && millis() - last_time > wait_time) {
      alarm();
      last_time = millis();
    } else if (digitalRead(door_pin) == HIGH && !armed && !door_opened) {
      door_open();
    } else if(digitalRead(door_pin) == LOW && !door_closed) {
      door_close();
    }
  }
}
