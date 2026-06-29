#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DHTesp.h>
#include <ESPmDNS.h>
#include <PubSubClient.h>

#define DHT_PIN 21
#define LED 23
#define DHT_TYPE DHTesp::DHT11

DHTesp dht;

const char* ssid = "RedmiNote";
const char* password = "mocnehaslo";

const char* mqttServer = "test.mosquitto.org";
const char* clientId = "jakub_kijak_esp32";
const char* topicTemp = "student/jakub_kijak/dht/temperature";
const char* topicHum = "student/jakub_kijak/dht/humidity";
const char* topicLedStatus = "student/jakub_kijak/led/status";
const char* topicLedSet = "student/jakub_kijak/led/set";

WebServer server(80);

bool ledState = false;
float temperature = 0.0;
float humidity = 0.0;

WiFiClient espClient;
PubSubClient client(espClient);

unsigned long lastRead = 0;
const unsigned long readInterval = 2000;

String getLedText();
void updateSensorData();
String htmlPage();
void setLed(bool state);
void sendJsonStatus();
void handleRoot();
void handleLedOn();
void handleLedOff();
void handleApiLedOn();
void handleApiLedOff();
void handleApiLedPost();
void callback(char* topic, byte* payload, unsigned int length);
void reconnect();
void publish();

void setup() {
  Serial.begin(115200);

  dht.setup(DHT_PIN, DHT_TYPE);

  pinMode(LED, OUTPUT);
  digitalWrite(LED, false);

  WiFi.disconnect(true);
  delay(1000);

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  Serial.println("Laczenie z Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.println(".");
  }

  Serial.println("\nPolaczono!");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());

  if(MDNS.begin("esp32")) {
    Serial.println("mDNS:http://esp32.local/");
  }

  server.on("/", handleRoot);
  server.on("/led/on", HTTP_GET, handleLedOn);
  server.on("/led/off", HTTP_GET, handleLedOff);

  server.on("/api/status", HTTP_GET, sendJsonStatus);
  server.on("/api/sensor", HTTP_GET, sendJsonStatus);
  server.on("/api/led/on", HTTP_GET, handleApiLedOn);
  server.on("/api/led/off", HTTP_GET, handleApiLedOff);
  server.on("/api/led", HTTP_POST, handleApiLedPost);

  server.enableCORS(true);
  server.begin();
  Serial.println("Serwer HTTP uruchomiony na porcie 80");
  updateSensorData();

  client.setServer(mqttServer, 1883);
  client.setCallback(callback);
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }

  client.loop();
  server.handleClient();

  if(millis() - lastRead >= readInterval) {
    lastRead = millis();
    updateSensorData();
    publish();
  }
}

String getLedText() {
  return ledState ? "ON" : "OFF";
}

void updateSensorData() {
  float temp = dht.getTemperature();
  float hum = dht.getHumidity();

  if (!isnan(temp) && !isnan(hum)) {
    temperature = temp;
    humidity = hum;
  }
}

String htmlPage() {
  String html = "<!DOCTYPE html><html><head>";
  html += "<meta charset='UTF-8'>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
  html += "<meta http-equiv='refresh' content='5'>";
  html += "<title>ESP32 PROJEKT JAKUB KIJAK</title>";
  html += "<style>";
  html += "body{font-family:Arial,sans-serif;background:#f4f7fb;margin:0;padding:20px;}";
  html += ".card{max-width:460px;margin:auto;background:white;padding:20px;";
  html += "border-radius:14px;box-shadow:0 2px 12px rgba(0,0,0,0.12);}";
  html += "h1{font-size:24px;color:#184f90;text-align:center;}";
  html += ".value{font-size:20px;margin:12px 0;}";
  html += ".state{font-weight:bold;color:#b22222;}";
  html += ".btn{display:inline-block;margin:8px 6px;padding:12px 18px;";
  html += "text-decoration:none;color:white;border-radius:10px;font-weight:bold;}";
  html += ".on{background:#2e8b57;}.off{background:#c0392b;}.api{background:#184f90;}";
  html += "</style></head><body>";
  html += "<div class='card'>";
  html += "<h1>Panel sterowania ESP32</h1>";
  html += "<div class='value'>Temperatura: " + String(temperature, 1) + " °C</div>";
  html += "<div class='value'>Wilgotność: " + String(humidity, 1) + " %</div>";
  html += "<div class='value'>Stan LED: <span class='state'>" + getLedText() + "</span></div>";
  html += "<div style='text-align:center;'>";
  html += "<a class='btn on' href='/led/on'>LED ON</a>";
  html += "<a class='btn off' href='/led/off'>LED OFF</a>";
  html += "</div>";
  html += "<p><b>API status:</b> /api/status</p>";
  html += "<p><b>GET:</b> /api/led/on oraz /api/led/off</p>";
  html += "<p><b>POST:</b> /api/led z parametrem state=on lub state=off</p>";
  html += "</div></body></html>";
  return html;
}

void setLed(bool state) {
  ledState = state;
  digitalWrite(LED, ledState ? HIGH : LOW);
}

void sendJsonStatus() {
  String json = "{";
  json += "\"temperature\":" + String(temperature, 1) + ",";
  json += "\"humidity\":" + String(humidity, 1) + ",";
  json += "\"led\":\"" + getLedText() + "\"";
  json += "}";
  server.send(200, "application/json", json);
}

void sendSensorData() {
  String json = "{";
  json += "\"temperature\":" + String(temperature, 1) + ",";
  json += "\"humidity\":" + String(humidity, 1);
  json += "}";
  server.send(200, "application/json", json);
}

void handleRoot() {
  server.send(200, "text/html; charset=UTF-8", htmlPage());
}

void handleLedOn() {
  setLed(true);
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleLedOff() {
  setLed(false);
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleApiLedOn() {
  setLed(true);
  server.send(200, "application/json", "{\"led\":\"ON\"}");
}

void handleApiLedOff() {
  setLed(false);
  server.send(200, "application/json", "{\"led\":\"OFF\"}");
}

void handleApiLedPost() {
  String state = "";

  if (server.hasArg("state")) {
    state = server.arg("state");
  } else if (server.hasArg("plain")) {
    state = server.arg("plain");
  }

  state.trim();
  state.toLowerCase();

  if (state == "on" || state == "1" || state == "true" || state == "state=on") {
    setLed(true);
    server.send(200, "application/json", "{\"result\":\"ok\",\"led\":\"ON\"}");
  } else if (state == "off" || state == "0" || state == "false" || state == "state=off") {
    setLed(false);
    server.send(200, "application/json", "{\"result\":\"ok\",\"led\":\"OFF\"}");
  } else {
    server.send(400, "application/json",
                "{\"result\":\"error\",\"message\":\"Use state=on or state=off\"}");
  }
}

void callback(char* topic, byte* payload, unsigned int length) {
  String message = "";

  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  message.trim();

  if(String(topic) == topicLedSet) {
    if(message == "ON") {
      setLed(true);
      client.publish(topicLedStatus, "ON");
    } else if(message == "OFF") {
      setLed(false);
      client.publish(topicLedStatus, "OFF");
    }
  }
}

void reconnect() {
  while (!client.connected()){
    Serial.print("Laczenie z MQTT... ");
    if(client.connect(clientId)) {
      Serial.println("OK");

      if (client.subscribe(topicLedSet)) {
        Serial.print("Subskrypcja OK: ");
        Serial.println(topicLedSet);
      } else {
        Serial.println("Blad subsktypcji");
      }

      client.publish(topicLedStatus, "OFF");
    } else {
      Serial.print("Blad, rc=");
      Serial.print(client.state());
      Serial.println(" ponowna proba za 1s");
      delay(1000);
    }
  }
}

void publish() {
  client.publish(topicTemp, String(temperature, 1).c_str());
  client.publish(topicHum, String(humidity, 1).c_str());
  client.publish(topicLedStatus, ledState ? "ON" : "OFF");
}