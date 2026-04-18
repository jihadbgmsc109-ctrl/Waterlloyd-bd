/*
 * WATERLLOYD ESP32 Water Quality Monitoring Firmware
 * Logic for pH, TDS, Turbidity, and Temperature.
 * Direct Firestore REST API Integration.
 */

#include <WiFi.h>
#include <HTTPClient.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <time.h>
#include <math.h>

// WiFi Configuration
const char* ssid = "oplus";
const char* password = "begg5857";

// Firestore Configuration
const char* serverUrl = "https://firestore.googleapis.com/v1/projects/gen-lang-client-0924639114/databases/ai-studio-2d39c84a-dd9c-44b5-9884-bbedcee305d4/documents/waterReadings";

// Device Settings
const char* deviceUsername = "Demo 121";
const double deviceLat = 23.790528;
const double deviceLon = 90.388361;

// Pin Definitions
#define ONE_WIRE_BUS 4
#define PH_PIN 32
#define TDS_PIN 33
#define TURBIDITY_PIN 34

OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

void setup() {
  Serial.begin(115200);
  
  // Initialize Sensors
  sensors.begin();
  
  // Connect to WiFi
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Connecting to WiFi...");
  }
  Serial.println("Connected to WiFi");
  
  // Sync Time
  configTime(0, 0, "pool.ntp.org");
}

String getISOTime() {
  time_t now;
  time(&now);
  struct tm timeinfo;
  gmtime_r(&now, &timeinfo);
  char buf[25];
  strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &timeinfo);
  return String(buf);
}

void loop() {
  // Wait for 2 minutes (120,000ms)
  Serial.println("Delaying for 2 minutes before next scan...");
  delay(120000);
  
  // Take 60 samples (1 per second)
  Serial.println("Taking 60 samples...");
  
  double totalPH = 0, totalTDS = 0, totalTurb = 0, totalTemp = 0;
  
  for(int i = 0; i < 60; i++) {
    // Temperature
    sensors.requestTemperatures();
    totalTemp += sensors.getTempCByIndex(0);
    
    // pH
    int phRaw = analogRead(PH_PIN);
    double phVolts = (phRaw * (3.3/4095.0)) * 2.0;
    totalPH += (-5.70 * phVolts + 21.34);
    
    // TDS
    int tdsRaw = analogRead(TDS_PIN);
    double tdsVolts = tdsRaw * (3.3/4095.0);
    totalTDS += (133.42 * pow(tdsVolts, 3) - 255.86 * pow(tdsVolts, 2) + 857.39 * tdsVolts) * 0.5;
    
    // Turbidity
    int turbRaw = analogRead(TURBIDITY_PIN);
    double turbVolts = (turbRaw * (3.3/4095.0)) * 2.0;
    totalTurb += (-1120.4 * (turbVolts * turbVolts) + 5742.3 * turbVolts - 4352.9);
    
    delay(1000);
    if(i % 10 == 0) Serial.print(".");
  }
  Serial.println();
  
  // Averages
  double avgPH = totalPH / 60.0;
  double avgTDS = totalTDS / 60.0;
  double avgTurb = totalTurb / 60.0;
  double avgTemp = totalTemp / 60.0;
  
  // Simple Quality Score logic
  // PH (ideal 7.0), TDS (ideal < 300), Turbidity (ideal < 5)
  double score = 100.0;
  score -= abs(7.0 - avgPH) * 10;
  score -= (avgTDS > 300 ? (avgTDS - 300) * 0.1 : 0);
  score -= (avgTurb > 5 ? (avgTurb - 5) * 5 : 0);
  if(score < 0) score = 0;
  if(score > 100) score = 100;
  
  // Construct Firestore JSON
  String payload = "{ \"fields\": {";
  payload += "\"username\": { \"stringValue\": \"" + String(deviceUsername) + "\" },";
  payload += "\"lat\": { \"doubleValue\": " + String(deviceLat, 6) + " },";
  payload += "\"lon\": { \"doubleValue\": " + String(deviceLon, 6) + " },";
  payload += "\"ph\": { \"doubleValue\": " + String(avgPH, 2) + " },";
  payload += "\"tds\": { \"doubleValue\": " + String(avgTDS, 2) + " },";
  payload += "\"turbidity\": { \"doubleValue\": " + String(avgTurb, 2) + " },";
  payload += "\"temperature\": { \"doubleValue\": " + String(avgTemp, 2) + " },";
  payload += "\"qualityScore\": { \"doubleValue\": " + String(score, 2) + " },";
  payload += "\"visibility\": { \"stringValue\": \"public\" },";
  payload += "\"createdAt\": { \"stringValue\": \"" + getISOTime() + "\" }";
  payload += "} }";

  // Send HTTP POST
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(serverUrl);
    http.addHeader("Content-Type", "application/json");
    
    int httpResponseCode = http.POST(payload);
    
    if (httpResponseCode > 0) {
      String response = http.getString();
      Serial.println("Response Code: " + String(httpResponseCode));
      Serial.println("Payload: " + payload);
    } else {
      Serial.print("Error on sending POST: ");
      Serial.println(httpResponseCode);
    }
    http.end();
  }
}
