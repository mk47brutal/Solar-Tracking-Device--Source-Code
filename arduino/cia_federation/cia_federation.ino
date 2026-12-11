#include <WiFi.h>

const char* WIFI_NAME = "CIA Federation"; // network name you'll see on your phone
const char* WIFI_PASS = "change-me-please";      // at least 8 characters

const int LED_PIN = 2;                   // on-board blue LED on most ESP32 DevKits

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);

  WiFi.softAP(WIFI_NAME, WIFI_PASS);     // start the ESP32's own Wi-Fi hotspot

  Serial.println();
  Serial.println("ESP32 started!");
  Serial.print("Wi-Fi name: ");
  Serial.println(WIFI_NAME);
  Serial.print("IP address: ");
  Serial.println(WiFi.softAPIP());       // normally 192.168.4.1
}

void loop() {
  digitalWrite(LED_PIN, HIGH);
  delay(500);
  digitalWrite(LED_PIN, LOW);
  delay(500);

  Serial.print("Devices connected: ");
  Serial.println(WiFi.softAPgetStationNum());
}