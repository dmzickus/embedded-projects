const int r = 15;
const int g = 12;
const int b = 13;

void setup() {
  pinMode(r, OUTPUT);
  pinMode(g, OUTPUT);
  pinMode(b, OUTPUT);
}

void loop() {
  for (int i = 0; i <= 255; i++) {
    analogWrite(r,i);
    delay(20);
  }
  digitalWrite(r,HIGH); // FANCY PANTS
  for (int i = 0; i <= 255; i++) {
    analogWrite(g,i);
    delay(20);
  }
  digitalWrite(g,HIGH); // FANCY PANTS
  for (int i = 0; i <= 255; i++) {
    analogWrite(b,i);
    delay(20);
  }
  digitalWrite(b,HIGH); // FANCY PANTS
}
