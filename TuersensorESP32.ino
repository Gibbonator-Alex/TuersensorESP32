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
constexpr int STATUS_INTERVAL = 10800;
constexpr int CONNECT_TIMEOUT = 5000;
constexpr char* ntpServer = "pool.ntp.org";
constexpr long  gmtOffsetSec = 3600;
constexpr int   daylightOffsetSec = 3600;

RTC_DATA_ATTR time_t nextStatusTime = 0;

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
  pinMode(sensorPin, INPUT);

  esp_sleep_wakeup_cause_t wakeupReason = esp_sleep_get_wakeup_cause();

  ensureWiFiConnected();
  client.setServer(mqtt_broker, mqtt_port);
  ensureMqttConnected();

  configTime(gmtOffsetSec, daylightOffsetSec, ntpServer);
  delay(200);

  time_t now;
  time(&now);

  if (nextStatusTime == 0) {
    char statusMsg[128];
    createStatusMsg(statusMsg, sizeof(statusMsg));
    publish(PUB_TOPIC_STATE, statusMsg, true);
    
    nextStatusTime = now + STATUS_INTERVAL;
  }

  if(wakeupReason == ESP_SLEEP_WAKEUP_GPIO)
  {
    pinMode(sensorPin, INPUT_PULLUP);
    int sensorState = digitalRead(sensorPin); 
    
    char msg[128];
    createSensorMsg(sensorState, msg, sizeof(msg));
    publish(PUB_TOPIC_OPEN_CLOSED, msg, false);

    delay(500);

    while(digitalRead(sensorPin) == HIGH) {
      delay(200);
    }
    
    createSensorMsg(0, msg, sizeof(msg));
    publish(PUB_TOPIC_OPEN_CLOSED, msg, false);  
  }

  time(&now);
  if (now >= nextStatusTime) {
    char statusMsg[128];
    createStatusMsg(statusMsg, sizeof(statusMsg));
    publish(PUB_TOPIC_STATE, statusMsg, true);

    nextStatusTime = now + STATUS_INTERVAL;
  }

  client.disconnect();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  btStop();

  delay(500);
  
  esp_sleep_enable_timer_wakeup( STATUS_INTERVAL * 1000000ULL );
  esp_deep_sleep_enable_gpio_wakeup(1 << sensorPin, ESP_GPIO_WAKEUP_GPIO_HIGH);
  esp_deep_sleep_start();
}

// ========================
// LOOP
// ========================
void loop() {}

// ========================
// FUNCTIONS
// ========================
void ensureWiFiConnected() {
  if (WiFi.status() == WL_CONNECTED) return;

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(true);
  WiFi.begin(ssid, password);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < CONNECT_TIMEOUT) {
    delay(50);
  }
}

void ensureMqttConnected(){
  if(!client.connected()){
    String client_id = "esp32-doorSensor-client-" + String(WiFi.macAddress());
    
    unsigned long startAttemptTime = millis();
    while(!client.connect(client_id.c_str()) && millis() - startAttemptTime < CONNECT_TIMEOUT){
      delay(50); 
    }
  }
}

void publish(const char* topic, const char* msg, const bool &retain)
{
  if (!client.connected()) return;

  size_t length = strlen(msg);
  client.publish(topic, (const uint8_t*)msg, length, retain);
}

void createSensorMsg(int sensorState, char* out, size_t outSize)
{
  char timeStr[32];
  struct tm timeinfo;

  if (getLocalTime(&timeinfo)) {
    strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S", &timeinfo);

    snprintf(
      out,
      outSize,
      "{\"open\": %s, \"time\": \"%s\"}",
      (sensorState == HIGH) ? "true" : "false",
      timeStr
    );
  } else {
    snprintf(
      out,
      outSize,
      "{\"open\": %s, \"time\": \"unkown\"}",
      (sensorState == HIGH) ? "true" : "false"
    );
  }
}

void createStatusMsg(char *out, size_t outSize)
{
  char timeStr[32];
  struct tm timeinfo;

  if (!getLocalTime(&timeinfo)) return;

  time_t currentTime = mktime(&timeinfo);
  time_t nextUpdateTime = currentTime + STATUS_INTERVAL;
  struct tm nextTimeinfo;
  localtime_r(&nextUpdateTime, &nextTimeinfo);
  
  strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S", &nextTimeinfo);
  snprintf(
    out,
    outSize,
    "{ \"online\": true, \"nextUpdate\": \"%s\" }",
    timeStr
  );
}
