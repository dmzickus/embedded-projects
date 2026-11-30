const int stepPin = 14;
const int dirPin = 27;
const int stepsPerRevolution = 500;
const int revolutions = 10;
int stepDelay = 1000;

void setup() {
  // delcare pins as output
  pinMode(stepPin, OUTPUT);
  pinMode(dirPin, OUTPUT);
}

void loop() {
  // spin clockwise
  digitalWrite(dirPin, HIGH);

  // spin motor
  for (int x = 0; x < stepsPerRevolution * revolutions; x++) {
    //digitalWrite(stepPin, HIGH);
    delayMicroseconds(stepDelay);
    //digitalWrite(stepPin, LOW);
    delayMicroseconds(stepDelay);
  }
  delay(1000);  // wait a second

  // spin counter-clockwise
  digitalWrite(dirPin, LOW);

  // spin motor
  for (int x = 0; x < stepsPerRevolution * revolutions; x++) {
    digitalWrite(stepPin, HIGH);
    delayMicroseconds(stepDelay);
    digitalWrite(stepPin, LOW);
    delayMicroseconds(stepDelay);
  }
  delay(1000);  // wait a second
}
