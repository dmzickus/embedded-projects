const int keypad_pin = 13;
const char symbols[16] = {'1', '2', '3', 'A', '4', '5', '6', 'B', '7', '8', '9', 'C', '*', '0', '#', 'D'};
const int values[16] = {4097, 2700, 1910, 1400, 950, 770, 680, 580, 470, 410, 370, 340, 290, 260, 240, 220}; // voltages which the symbols are ALWAYS less than

void setup() {
  pinMode(keypad_pin, INPUT);
  Serial.begin(9600);
}

void loop() {
  int value = analogRead(keypad_pin);
  if (value != 0) {
    for (int i = 15; i >= 0; i--) {
      if (value < values[i]) {
        Serial.println(symbols[i]);
        value = 5000; // no break :(
      }
    }
    while(analogRead(keypad_pin) > 0);
  }
}
