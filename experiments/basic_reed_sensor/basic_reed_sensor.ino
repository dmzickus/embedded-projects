const int sensor = 13;
unsigned int waiter;
unsigned int lastTime;

void setup() {
  pinMode(sensor, INPUT_PULLUP);
  Serial.begin(115200);
  waiter = 100;
}

void loop() {
  if (millis() - lastTime >= waiter) {
    Serial.println(digitalRead(sensor));
    lastTime = millis();
  }
}
