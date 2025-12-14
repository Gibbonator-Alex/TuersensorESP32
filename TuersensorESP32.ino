#include <WiFi.h>
#include <PubSubClient.h>
#include "secrets.h"
#include "driver/gpio.h"
#include "esp_sleep.h"

// ========================
// GPIO
// ======================== 
constexpr gpio_num_t sensorPin = GPIO_NUM_0;

// ========================
// CONSTANTS
// ========================
const int CONNECT_TIMEOUT = 5000;

// ========================
// WiFi & MQTT
// ========================
// definition in secrets.h
WiFiClient espClient;
PubSubClient client(espClient);

// ========================
// SETUP
// ========================
void setup() {
  delay(500);
  
  ensureWiFiConnected();
  client.setServer(mqtt_broker, mqtt_port);
  ensureMqttConnected();

  configTime(3600, 3600, "pool.ntp.org");

  pinMode(sensorPin, INPUT_PULLUP);
  int sensorState = digitalRead(sensorPin);

  char msg[128];
  createMsg(sensorState, msg, sizeof(msg));

  publish(TOPIC_OPEN_CLOSED, msg);

  delay(500);

  while(digitalRead(sensorPin) == HIGH) {
    delay(200);
  }

  createMsg(0, msg, sizeof(msg));
  publish(TOPIC_OPEN_CLOSED, msg);
  
  delay(500);
  
  esp_deep_sleep_enable_gpio_wakeup(1 << sensorPin, ESP_GPIO_WAKEUP_GPIO_HIGH);
  esp_deep_sleep_start();
}

// ========================
// LOOP
// ========================
void loop() {
  // put your main code here, to run repeatedly:
}

// ========================
// FUNCTIONS
// ========================
void ensureWiFiConnected(){
  if(WiFi.status() != WL_CONNECTED){
    WiFi.begin(ssid, password);
    unsigned long startAttemptTime = millis();
    while(WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < CONNECT_TIMEOUT){
      delay(250);
    }
  }
}

void ensureMqttConnected(){
  if(!client.connected()){
    String client_id = "esp32-client-" + String(WiFi.macAddress());
    
    unsigned long startAttemptTime = millis();
    while(!client.connect(client_id.c_str()) && millis() - startAttemptTime < CONNECT_TIMEOUT){
      delay(250); 
    }
  }
}

void publish(const char* topic, const char* msg)
{
  if (!client.connected()) return;
  
  client.publish(topic, msg);
}

void createMsg(int sensorState, char* out, size_t outSize)
{
  char timeStr[32];
  struct tm timeinfo;

  if (getLocalTime(&timeinfo)) {
    strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S", &timeinfo);

    snprintf(
      out,
      outSize,
      "open: %s, time: %s",
      (sensorState == HIGH) ? "true" : "false",
      timeStr
    );
  } else {
    snprintf(
      out,
      outSize,
      "open: %s, time: unknown",
      (sensorState == HIGH) ? "true" : "false"
    );
  }
}
