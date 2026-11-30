#define READ A0

void setup() {
  pinMode(OUT, OUTPUT);
  Serial.begin(115200);
}

void loop() {
  Serial.println(analogRead(READ));
  delay(500);
  Serial.println(analogRead(READ));
  delay(500);
}
