/*
 Connection:
 BH1750 -   ESP32-C6-DEV 
 ------------------
 VCC    -   3.3 V
 GND    -   GND
 SCL    -   SCL(Analog Pin 5)
 SDA    -   SDA(Analog Pin 4)
 ADD    -   NC (or GND)

 Connection: 
 DHT11  -  ESP32-C6-DEV
 -----------------------
 VCC    -   3.3V
 GND    -   GND
 GPIO       -   GPIO10
 Connection: 
 ML8511  -  ESP32-C6-DEV
 -----------------------
 VCC    -   3.3V
 GND    -   GND
 EN     -   3.3V
 OUT    -   ADC_CH2
DS3231 - ESP32-C6-DEV
------------------------
VCC   -   3.3V
GND   -   GND
SDA   -   SDA
SCL   -   SCL 
 */

#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <BH1750.h>
#include <RTClib.h>
#include <DHT.h>

// ---- Pins ----
#define SDA_PIN 6
#define SCL_PIN 7
#define DHTPIN 10
#define DHTTYPE DHT11
#define UV_PIN 2

// ---- Sensor Objects ----
BH1750 lightSensor;
RTC_DS3231 rtc;
DHT dht(DHTPIN, DHTTYPE);

// WiFi credentials
const char* ssid = "ESP32C6-Monitor";
const char* password = "12345678";

WebServer server(80);

// ---- Helpers ----
float readUV() {
  int raw = analogRead(UV_PIN);
  float voltage = raw * (3.3 / 4095.0);
  float uvIndex = (voltage - 1.0) * 10.0;
  if (uvIndex < 0) uvIndex = 0;
  return uvIndex;
}

String heatIndexStatus(float hi) {
  if (hi < 27) return "Comfortable";
  if (hi < 32) return "Caution";
  if (hi < 41) return "Extreme Caution";
  return "Danger";
}

String uvStatus(float uv) {
  if (uv < 3) return "Low";
  if (uv < 6) return "Moderate";
  if (uv < 8) return "High";
  if (uv < 11) return "Very High";
  return "Extreme";
}

String luxStatus(float lux) {
  if (lux < 50) return "Dark";
  if (lux < 1000) return "Indoor Light";
  if (lux < 15000) return "Outdoor Light";
  return "Strong Sunlight";
}

String timeStatus(int hour) {
  if (hour >= 6 && hour < 10) return "Morning Boost";
  if (hour >= 10 && hour < 18) return "Daytime Normal";
  if (hour >= 18) return "Night Mode";
  return "Night Mode";
}

// ---- JSON API ----
void handleJSON() {
  float temp = dht.readTemperature();
  float hum = dht.readHumidity();
  float hi = dht.computeHeatIndex(temp, hum, false);

  float lux = lightSensor.readLightLevel();
  float uv = readUV();

  DateTime now = rtc.now();

  String json = "{";
  json += "\"temperature\":" + String(temp) + ",";
  json += "\"humidity\":" + String(hum) + ",";
  json += "\"heatIndex\":" + String(hi) + ",";
  json += "\"uvIndex\":" + String(uv) + ",";
  json += "\"lux\":" + String(lux) + ",";
  json += "\"comfort\":\"" + heatIndexStatus(hi) + "\",";
  json += "\"uvRisk\":\"" + uvStatus(uv) + "\",";
  json += "\"light\":\"" + luxStatus(lux) + "\",";
  json += "\"time\":\"" + String(now.timestamp()) + "\",";
  json += "\"timeStatus\":\"" + timeStatus(now.hour()) + "\"";
  json += "}";

  server.send(200, "application/json", json);
}

// ---- Dashboard HTML ----
const char MAIN_page[] PROGMEM = R"====(
<!DOCTYPE html>
<html>
<head>
<title>Context Aware Monitor</title>
<meta name="viewport" content="width=device-width,initial-scale=1">
<style>
body { font-family: Arial; padding:12px; background:#f2f2f2; }
.card { background:white; padding:8px; margin:8px 0; border-radius:10px; }
h2 { margin-top:0; color:#333; }
.value { font-size:14px; font-weight:bold; }
.status { font-size:12px; color:#007BFF; }
</style>
</head>
<body>
<h3> Context-Aware Environment Dashboard</h3>
<h4> Electronic Wings IoT contest 2025 </h4>

<div id="content"></div>

<script>
function update() {
  fetch("/json")
    .then(r => r.json())
    .then(d => {
      document.getElementById("content").innerHTML = `
      <div class='card'>
        <h3>Temperature</h3>
        <div class='value'>${d.temperature} &deg C</div>
        <div class='status'>Heat Index: ${d.heatIndex} (${d.comfort})</div>
      </div>

      <div class='card'>
        <h3>Humidity</h3>
        <div class='value'>${d.humidity}%</div>
      </div>

      <div class='card'>
        <h3>UV Index</h3>
        <div class='value'>${d.uvIndex}</div>
        <div class='status'>Risk: ${d.uvRisk}</div>
      </div>

      <div class='card'>
        <h3>Light Level</h3>
        <div class='value'>${d.lux} lux</div>
        <div class='status'>${d.light}</div>
      </div>

      <div class='card'>
        <h3>Time</h3>
        <div class='value'>${d.time}</div>
        <div class='status'>Mode: ${d.timeStatus}</div>
      </div>`;
    });
}
setInterval(update, 2000);
update();
</script>
</body>
</html>
)====";

void handleRoot() {
  server.send(200, "text/html", MAIN_page);
}

void setup() {
  Serial.begin(115200);

  Wire.begin(SDA_PIN, SCL_PIN);
  dht.begin();
  lightSensor.begin();

  if (!rtc.begin()) Serial.println("RTC not found");

  WiFi.softAP(ssid, password);
  // Print ESP32 Local IP Address
  Serial.println(WiFi.localIP());

  Serial.println("WiFi Started");
 
  server.on("/", handleRoot);
  server.on("/json", handleJSON);
  server.begin();
}

void loop() {
  server.handleClient();
}
