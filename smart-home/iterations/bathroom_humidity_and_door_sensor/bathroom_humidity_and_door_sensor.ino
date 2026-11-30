#include <DHT.h>
#define DHTPIN 2 // Pin connected to DATA, D4
#define DHTTYPE DHT11 // Define sensor type
DHT dht(DHTPIN, DHTTYPE);
#define DOORPIN 0 // Pin connected to Reed Sensor, which is grounded; D3
void setup() {
 pinMode(DOORPIN, INPUT_PULLUP);
 Serial.begin(9600);
 dht.begin();
}
void loop() {
 delay(2000); // Wait for sensor readings
 float humidity = dht.readHumidity();
 float temperatureC = dht.readTemperature();
 float temperatureF = dht.readTemperature(true);
 bool isOpen = digitalRead(DOORPIN);
 const char* state = isOpen ? "open" : "closed";
 if (isnan(humidity) || isnan(temperatureC) || isnan(temperatureF)) {
   Serial.println("Failed to read from DHT11 sensor!");
   return;
 }
 Serial.print("Humidity: ");
 Serial.print(humidity);
 Serial.print("% | Temperature: ");
 Serial.print(temperatureC);
 Serial.print("°C ~ ");
 Serial.print(temperatureF);
 Serial.println("°F");
 Serial.print("Door is ");
 Serial.println(state);
}