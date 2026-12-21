#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "DHT.h"
#include <esp_task_wdt.h>
#include <esp_err.h>
#include <math.h>
#include <ESP32Servo.h>

// =================================================
// 1. PIN CONFIGURATION
// =================================================

#define VOLTAGE_PIN 34
#define CURRENT_PIN 35
#define DHT_PIN 4
#define DHT_TYPE DHT22

#define LED_PIN 18
#define BUZZER_PIN 19
#define DOSAGE_PIN 32
#define CONFIRM_BUTTON_PIN 23

#define LOW_VOLTAGE_LIMIT 1000
#define HIGH_VOLTAGE_LIMIT 3000
#define HIGH_CURRENT_LIMIT 3000

#define HIGH_ROOM_TEMP 35.0
#define LOW_OXYGEN_LEVEL 19.5
#define HIGH_AQI 100

#define LOW_SPO2 95.0
#define LOW_HEART_RATE 60
#define HIGH_HEART_RATE 100
#define HIGH_BODY_TEMP 37.5

// Task 4: Bed elevation
#define SERVO_PIN 25
#define BUTTON_10_PIN 26
#define BUTTON_45_PIN 27
#define BUTTON_90_PIN 14
#define MODE_BUTTON_PIN 13

// Task 5: Dynamic sampling
#define SAMPLING_POT_PIN 36

// Task 6: Offline buffer
#define OFFLINE_BUFFER_SIZE 20

// Task 6: Network fault simulation buttons
#define WIFI_TEST_BUTTON 16
#define MQTT_TEST_BUTTON 17

volatile bool simulateWiFiFailure = false;
volatile bool simulateMQTTFailure = false;

int samplingInterval = 30;
volatile bool abnormalCondition = false;

Servo bedServo;
int currentBedAngle = 0;
volatile int targetBedAngle = 0;
volatile bool automaticMode = false;

void moveBedServo();
void bedControlTask(void *parameter);
void bedServoTask(void *parameter);

// =================================================
// 2. OLED CONFIGURATION
// =================================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
DHT dht(DHT_PIN, DHT_TYPE);

// =================================================
// 3. WIFI AND MQTT CONFIGURATION
// =================================================

const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

const char* MQTT_SERVER = "broker.hivemq.com";
const int MQTT_PORT = 1883;

WiFiClient espClient;
PubSubClient mqttClient(espClient);

char clientId[40];

char electricalTopic[100];
char environmentTopic[100];
char patientTopic[100];
char medicalTopic[100];
char facilityTopic[100];
char medicalSummaryTopic[100];
char facilitySummaryTopic[100];

// =================================================
// 4. TASK 6: CONNECTION STATUS AND OFFLINE BUFFER
// =================================================

enum ConnectionStatus {
  STATUS_OFFLINE,
  STATUS_DEGRADED,
  STATUS_ONLINE
};

volatile ConnectionStatus connectionStatus = STATUS_OFFLINE;

// Each buffered entry stores one MQTT topic and its JSON payload.
struct BufferedMessage {
  char topic[100];
  char payload[256];
};

BufferedMessage offlineBuffer[OFFLINE_BUFFER_SIZE];
int bufferHead = 0;
int bufferCount = 0;

// The MQTT task alone reads/writes the buffer and MQTT client.
unsigned long nextWiFiAttempt = 0;
unsigned long nextMQTTAttempt = 0;
unsigned long wifiRetryDelay = 1000;
unsigned long mqttRetryDelay = 1000;

const unsigned long MAX_RETRY_DELAY = 30000;
const unsigned long MQTT_PUBLISH_INTERVAL = 5000;

void updateConnectionStatus() {

  // Wi-Fi failure: system is OFFLINE
  if (simulateWiFiFailure || WiFi.status() != WL_CONNECTED) {
    connectionStatus = STATUS_OFFLINE;
  }

  // MQTT failure: system is DEGRADED
  else if (simulateMQTTFailure ||
           !mqttClient.connected() ||
           bufferCount > 0) {
    connectionStatus = STATUS_DEGRADED;
  }

  // Both connections are available
  else {
    connectionStatus = STATUS_ONLINE;
  }
}

const char* getConnectionStatusText() {
  if (connectionStatus == STATUS_ONLINE) return "ONLINE";
  if (connectionStatus == STATUS_DEGRADED) return "DEGRADED";
  return "OFFLINE";
}

void bufferMessage(const char* topic, const char* payload) {
  int insertIndex;

  // If full, discard the oldest entry so the newest readings are retained.
  if (bufferCount >= OFFLINE_BUFFER_SIZE) {
    bufferHead = (bufferHead + 1) % OFFLINE_BUFFER_SIZE;
    bufferCount--;
    Serial.println("[TASK 6] Offline buffer full; oldest message discarded.");
  }

  insertIndex = (bufferHead + bufferCount) % OFFLINE_BUFFER_SIZE;

  strncpy(offlineBuffer[insertIndex].topic, topic,
          sizeof(offlineBuffer[insertIndex].topic) - 1);
  offlineBuffer[insertIndex].topic[sizeof(offlineBuffer[insertIndex].topic) - 1] = '\0';

  strncpy(offlineBuffer[insertIndex].payload, payload,
          sizeof(offlineBuffer[insertIndex].payload) - 1);
  offlineBuffer[insertIndex].payload[sizeof(offlineBuffer[insertIndex].payload) - 1] = '\0';

  bufferCount++;
  Serial.printf("[TASK 6] Message buffered. Pending messages: %d\n", bufferCount);
}

void publishOrBuffer(const char* topic, const char* payload) {
  if (!simulateWiFiFailure &&
    !simulateMQTTFailure &&
    WiFi.status() == WL_CONNECTED &&
    mqttClient.connected()) {
    if (mqttClient.publish(topic, payload)) {
      return;
    }
    Serial.println("[TASK 6] Publish failed; saving message for retry.");
  }

  bufferMessage(topic, payload);
}

void synchroniseOfflineBuffer() {
  if (!mqttClient.connected() || bufferCount == 0) return;

  // Send a small number per pass so other FreeRTOS tasks can run.
  BufferedMessage &message = offlineBuffer[bufferHead];

  if (mqttClient.publish(message.topic, message.payload)) {
    Serial.printf("[TASK 6] Synced buffered message. Remaining: %d\n",
                  bufferCount - 1);
    bufferHead = (bufferHead + 1) % OFFLINE_BUFFER_SIZE;
    bufferCount--;
  } else {
    Serial.println("[TASK 6] Buffer sync paused; publish failed.");
  }
}

// =================================================
// 5. WATCHDOG
// =================================================

volatile bool watchdogReady = false;

void registerWatchdogTask() {
  if (watchdogReady) {
    esp_err_t result = esp_task_wdt_add(NULL);
    if (result != ESP_OK && result != ESP_ERR_INVALID_STATE) {
      Serial.print("Watchdog registration error: ");
      Serial.println((int)result);
    }
  }
}

void resetWatchdog() {
  if (watchdogReady) {
    esp_task_wdt_reset();
  }
}

// =================================================
// 6. DATA STRUCTURES
// =================================================

struct SensorData {
  int voltage;
  int current;
};

struct EnvironmentData {
  float temperature;
  float humidity;
  float oxygenLevel;
  int aqi;
};

struct PatientData {
  int ecgSample;
  int systolic;
  int diastolic;
  int heartRate;
  float spo2;
  float bodyTemperature;
};

struct DosageData {
  float selectedValue;
  float confirmedValue;
  bool isCritical;
};

// =================================================
// 7. FREERTOS QUEUES AND SEMAPHORES
// =================================================

QueueHandle_t sensorDisplayQueue;
QueueHandle_t environmentDisplayQueue;
QueueHandle_t patientDisplayQueue;

QueueHandle_t sensorAlertQueue;
QueueHandle_t environmentAlertQueue;
QueueHandle_t patientAlertQueue;

QueueHandle_t sensorMqttQueue;
QueueHandle_t environmentMqttQueue;
QueueHandle_t patientMqttQueue;

QueueHandle_t dosageDisplayQueue;
QueueHandle_t dosageAlertQueue;

SemaphoreHandle_t displayMutex;
SemaphoreHandle_t displaySemaphore;

// Task 3 variables
float selectedDosage = 0;
float confirmedDosage = 0;
bool dosageConfirmed = false;
unsigned long lastConfirmationTime = 0;
const unsigned long CONFIRM_INTERVAL = 1000;

// =================================================
// 8. TASK 4: BED ANGLE CONTROL
// =================================================

void bedControlTask(void *parameter) {
  static int lastAutoIndex = 0;
  static unsigned long lastAutoChange = 0;
  bool lastModeButtonState = HIGH;

  while (true) {
    bool modeButtonState = digitalRead(MODE_BUTTON_PIN);

    if (modeButtonState == LOW && lastModeButtonState == HIGH) {
      automaticMode = !automaticMode;

      if (automaticMode) {
        Serial.println("Mode Changed: AUTOMATIC");
        Serial.println("Automatic Adjustment Started");
        lastAutoChange = millis();
      } else {
        Serial.println("Mode Changed: MANUAL");
        Serial.println("Manual Control Enabled");
      }
    }
    lastModeButtonState = modeButtonState;

    if (automaticMode) {
      if (millis() - lastAutoChange >= 5000) {
        int angles[] = {10, 45, 90};
        targetBedAngle = angles[lastAutoIndex];
        Serial.printf("Automatic Target: %d\n", targetBedAngle);
        lastAutoIndex = (lastAutoIndex + 1) % 3;
        lastAutoChange = millis();
      }
    } else {
      if (digitalRead(BUTTON_10_PIN) == LOW) {
        targetBedAngle = 10;
      } else if (digitalRead(BUTTON_45_PIN) == LOW) {
        targetBedAngle = 45;
      } else if (digitalRead(BUTTON_90_PIN) == LOW) {
        targetBedAngle = 90;
      } else {
        int sensorValue = analogRead(33);
        targetBedAngle = map(sensorValue, 0, 4095, 0, 90);
      }
      targetBedAngle = constrain(targetBedAngle, 0, 90);
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

// =================================================
// 9. TASK 5: DYNAMIC SAMPLING RATE
// =================================================

void samplingRateTask(void *parameter) {
  while (true) {
    int potValue = analogRead(SAMPLING_POT_PIN);

    if (abnormalCondition) {
      samplingInterval = 5;
    } else {
      samplingInterval = map(potValue, 0, 4095, 5, 60);
    }

    Serial.printf("Sampling Interval: %d seconds\n", samplingInterval);
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

// =================================================
// 10. ELECTRICAL SENSOR TASK
// =================================================

void sensorTask(void *parameter) {
  registerWatchdogTask();

  while (true) {
    SensorData data;
    data.voltage = analogRead(VOLTAGE_PIN);
    data.current = analogRead(CURRENT_PIN);

    xQueueOverwrite(sensorDisplayQueue, &data);
    xQueueOverwrite(sensorAlertQueue, &data);
    xQueueOverwrite(sensorMqttQueue, &data);
    xSemaphoreGive(displaySemaphore);

    Serial.printf("[ELECTRICAL] Voltage ADC: %d | Current ADC: %d\n",
                  data.voltage, data.current);

    resetWatchdog();

    int waitTime = samplingInterval * 1000;
    int elapsedTime = 0;
    while (elapsedTime < waitTime) {
      vTaskDelay(pdMS_TO_TICKS(500));
      resetWatchdog();
      elapsedTime += 500;
    }
  }
}

// =================================================
// 11. ENVIRONMENTAL AND FACILITY TASK
// =================================================

void environmentalTask(void *parameter) {
  registerWatchdogTask();

  while (true) {
    EnvironmentData data;
    data.temperature = dht.readTemperature();
    data.humidity = dht.readHumidity();

    // Simulated facility readings
    data.oxygenLevel = random(205, 212) / 10.0;
    data.aqi = random(20, 81);

    xQueueOverwrite(environmentDisplayQueue, &data);
    xQueueOverwrite(environmentAlertQueue, &data);
    xQueueOverwrite(environmentMqttQueue, &data);
    xSemaphoreGive(displaySemaphore);

    Serial.printf("[FACILITY] Room Temp: %.1f C | Humidity: %.1f %% | Oxygen: %.1f %% | AQI: %d\n",
                  data.temperature, data.humidity, data.oxygenLevel, data.aqi);

    resetWatchdog();
    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

// =================================================
// 12. MEDICAL MONITORING TASK
// =================================================

void patientSimulationTask(void *parameter) {
  registerWatchdogTask();
  float phase = 0;

  while (true) {
    PatientData data;

    // Simulated ECG-like signal
    data.ecgSample = 512 + (int)(200 * sin(phase));
    phase += 0.4;
    if (phase >= 6.28318) phase = 0;

    // Simulated values for demonstration only
    data.systolic = random(110, 131);
    data.diastolic = random(70, 86);
    data.heartRate = random(65, 101);
    data.spo2 = random(950, 1001) / 10.0;
    data.bodyTemperature = random(362, 375) / 10.0;

    xQueueOverwrite(patientDisplayQueue, &data);
    xQueueOverwrite(patientAlertQueue, &data);
    xQueueOverwrite(patientMqttQueue, &data);
    xSemaphoreGive(displaySemaphore);

    Serial.printf("[MEDICAL] Heart Rate: %d BPM | SpO2: %.1f %% | Body Temp: %.1f C | ECG: %d | BP: %d/%d\n",
                  data.heartRate, data.spo2, data.bodyTemperature,
                  data.ecgSample, data.systolic, data.diastolic);

    resetWatchdog();
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

// =================================================
// 13. TASK 3: DOSAGE SIMULATION
// =================================================

void dosageTask(void *parameter) {
  registerWatchdogTask();

  int lastButtonState = HIGH;
  int stableButtonState = HIGH;
  unsigned long lastDebounceTime = 0;

  while (true) {
    int rawValue = analogRead(DOSAGE_PIN);
    selectedDosage = map(rawValue, 0, 4095, 0, 100);

    int buttonReading = digitalRead(CONFIRM_BUTTON_PIN);

    if (buttonReading != lastButtonState) {
      lastDebounceTime = millis();
    }

    if ((millis() - lastDebounceTime) > 50) {
      if (buttonReading != stableButtonState) {
        stableButtonState = buttonReading;

        if (stableButtonState == LOW) {
          if (millis() - lastConfirmationTime >= CONFIRM_INTERVAL) {
            confirmedDosage = selectedDosage;
            dosageConfirmed = true;

            Serial.println("\n--- TASK 3: DOSAGE SIMULATION ---");
            Serial.printf("Dosage Selected: %.1f mg/hr\n", selectedDosage);
            Serial.printf("Dosage Confirmed: %.1f mg/hr\n", confirmedDosage);

            if (confirmedDosage <= 60) Serial.println("Status: NORMAL");
            else if (confirmedDosage <= 80) Serial.println("Status: WARNING");
            else Serial.println("Status: CRITICAL");

            Serial.println("--------------------------------");
            lastConfirmationTime = millis();
          } else {
            Serial.println("[TASK 3] Please wait before confirming again.");
          }
        }
      }
    }

    lastButtonState = buttonReading;

    DosageData data;
    data.selectedValue = selectedDosage;
    data.confirmedValue = confirmedDosage;
    data.isCritical = dosageConfirmed && confirmedDosage > 80;

    xQueueOverwrite(dosageDisplayQueue, &data);
    xQueueOverwrite(dosageAlertQueue, &data);

    resetWatchdog();
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}
// =================================================
// 14. OLED DISPLAY TASK
// =================================================

void displayTask(void *parameter) {
  registerWatchdogTask();

  SensorData sensorData = {0, 0};
  EnvironmentData environmentData = {NAN, NAN, 0, 0};
  PatientData patientData = {0, 0, 0, 0, 0, 0};
  DosageData dosageData = {0, 0, false};

  int currentPage = 0;
  unsigned long lastPageChange = 0;

  while (true) {
    xSemaphoreTake(displaySemaphore, pdMS_TO_TICKS(500));

    xQueueReceive(sensorDisplayQueue, &sensorData, 0);
    xQueueReceive(environmentDisplayQueue, &environmentData, 0);
    xQueueReceive(patientDisplayQueue, &patientData, 0);
    xQueueReceive(dosageDisplayQueue, &dosageData, 0);

    // Six pages; change every four seconds.
    if (millis() - lastPageChange >= 4000) {
      currentPage++;
      if (currentPage > 5) currentPage = 0;
      lastPageChange = millis();
      Serial.printf("Current OLED Page: %d\n", currentPage);
    }

    if (xSemaphoreTake(displayMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
      display.clearDisplay();
      display.setTextSize(1);
      display.setTextColor(SSD1306_WHITE);
      display.setCursor(0, 0);

      if (currentPage == 0) {
        display.println("ELECTRICAL MONITOR");
        display.print("Voltage ADC: ");
        display.println(sensorData.voltage);
        display.print("Current ADC: ");
        display.println(sensorData.current);
        display.println("SYSTEM ACTIVE");
      }
      else if (currentPage == 1) {
        display.println("MEDICAL DASHBOARD");
        display.print("Heart Rate: ");
        display.print(patientData.heartRate);
        display.println(" BPM");
        display.print("SpO2: ");
        display.print(patientData.spo2, 1);
        display.println(" %");
        display.print("Body Temp: ");
        display.print(patientData.bodyTemperature, 1);
        display.println(" C");
        display.print("SIM ECG: ");
        display.println(patientData.ecgSample);
        display.print("SIM BP: ");
        display.print(patientData.systolic);
        display.print("/");
        display.println(patientData.diastolic);
      }
      else if (currentPage == 2) {
        display.println("FACILITY DASHBOARD");
        display.print("Room Temp: ");
        if (isnan(environmentData.temperature)) display.println("Error");
        else {
          display.print(environmentData.temperature, 1);
          display.println(" C");
        }
        display.print("Humidity: ");
        if (isnan(environmentData.humidity)) display.println("Error");
        else {
          display.print(environmentData.humidity, 1);
          display.println(" %");
        }
        display.print("Oxygen: ");
        display.print(environmentData.oxygenLevel, 1);
        display.println(" %");
        display.print("AQI: ");
        display.println(environmentData.aqi);
      }
      else if (currentPage == 3) {
        display.println("TASK 3: DOSAGE SIM");
        display.print("Selected: ");
        display.println(dosageData.selectedValue, 0);
        display.print("Confirmed: ");
        if (dosageConfirmed) display.println(dosageData.confirmedValue, 0);
        else display.println("Not confirmed");

        if (!dosageConfirmed) display.println("Press button to confirm");
        else if (dosageData.confirmedValue > 80) display.println("STATUS: CRITICAL");
        else if (dosageData.confirmedValue > 60) display.println("STATUS: WARNING");
        else display.println("STATUS: NORMAL");
      }
      else if (currentPage == 4) {
        display.println("BED ELEVATION");
        display.print("Target Angle: ");
        display.print(targetBedAngle);
        display.println(" deg");
        display.print("Current Angle: ");
        display.print(currentBedAngle);
        display.println(" deg");
        display.println(currentBedAngle == targetBedAngle ? "STATUS: REACHED" : "STATUS: MOVING");
        display.print("Mode: ");
        display.println(automaticMode ? "AUTOMATIC" : "MANUAL");
      }
      else if (currentPage == 5) {
        display.println("TASK 6: CONNECTION");
        display.print("Status: ");
        display.println(getConnectionStatusText());
        display.print("WiFi: ");
        display.println(WiFi.status() == WL_CONNECTED ? "CONNECTED" : "DISCONNECTED");
        display.print("MQTT: ");
        display.println(mqttClient.connected() ? "CONNECTED" : "DISCONNECTED");
        display.print("Buffered: ");
        display.println(bufferCount);
        if (connectionStatus == STATUS_OFFLINE) display.println("OFFLINE - DATA SAVED");
        else if (connectionStatus == STATUS_DEGRADED) display.println("RECONNECTING / SYNC");
        else display.println("ALL SYSTEMS ONLINE");
      }

      display.display();
      xSemaphoreGive(displayMutex);
    }

    resetWatchdog();
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

// =================================================
// 15. ALERT MONITORING TASK
// =================================================

void alertTask(void *parameter) {
  registerWatchdogTask();

  SensorData sensorData = {0, 0};
  EnvironmentData environmentData = {NAN, NAN, 0, 0};
  PatientData patientData = {0, 0, 0, 0, 0, 0};

  while (true) {
    if (xQueueReceive(sensorAlertQueue, &sensorData, pdMS_TO_TICKS(1000)) == pdTRUE) {
      xQueuePeek(environmentAlertQueue, &environmentData, 0);
      xQueuePeek(patientAlertQueue, &patientData, 0);

      DosageData dosageData = {0, 0, false};
      xQueuePeek(dosageAlertQueue, &dosageData, 0);

      bool abnormal = false;

      if (sensorData.voltage < LOW_VOLTAGE_LIMIT) {
        abnormal = true;
        Serial.println("ALERT: Undervoltage!");
      } else if (sensorData.voltage > HIGH_VOLTAGE_LIMIT) {
        abnormal = true;
        Serial.println("ALERT: Overvoltage!");
      }

      if (sensorData.current > HIGH_CURRENT_LIMIT) {
        abnormal = true;
        Serial.println("ALERT: Overcurrent!");
      }

      if (!isnan(environmentData.temperature) && environmentData.temperature > HIGH_ROOM_TEMP) {
        abnormal = true;
        Serial.println("FACILITY ALERT: Room temperature high!");
      }

      if (environmentData.oxygenLevel > 0 && environmentData.oxygenLevel < LOW_OXYGEN_LEVEL) {
        abnormal = true;
        Serial.println("FACILITY ALERT: Oxygen level low!");
      }

      if (environmentData.aqi > HIGH_AQI) {
        abnormal = true;
        Serial.println("FACILITY ALERT: AQI high!");
      }

      if (patientData.heartRate > 0 &&
          (patientData.heartRate < LOW_HEART_RATE || patientData.heartRate > HIGH_HEART_RATE)) {
        abnormal = true;
        Serial.println("MEDICAL ALERT: Heart rate outside demo range!");
      }

      if (patientData.spo2 > 0 && patientData.spo2 < LOW_SPO2) {
        abnormal = true;
        Serial.println("MEDICAL ALERT: Simulated SpO2 low!");
      }

      if (patientData.bodyTemperature > HIGH_BODY_TEMP) {
        abnormal = true;
        Serial.println("MEDICAL ALERT: Simulated body temperature high!");
      }

      if (dosageData.isCritical) {
        abnormal = true;
        Serial.println("TASK 3 ALERT: Critical simulated value!");
      }

      abnormalCondition = abnormal;

      if (abnormal) {
        digitalWrite(LED_PIN, HIGH);
        tone(BUZZER_PIN, 2000);
      } else {
        digitalWrite(LED_PIN, LOW);
        noTone(BUZZER_PIN);
      }
    }

    resetWatchdog();
  }
}

// =================================================
// 16. TASK 6: NON-BLOCKING WIFI RECONNECTION
// =================================================

void manageWiFiConnection() {
    // Simulated Wi-Fi failure
  if (simulateWiFiFailure) {
    if (mqttClient.connected()) {
      mqttClient.disconnect();
    }
    return;
  }
  if (WiFi.status() == WL_CONNECTED) {
    wifiRetryDelay = 1000;
    return;
  }

  if (millis() >= nextWiFiAttempt) {
    Serial.println("[TASK 6] WiFi disconnected. Starting/retrying connection...");
    WiFi.disconnect(false);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD, 6);

    nextWiFiAttempt = millis() + wifiRetryDelay;
    wifiRetryDelay = min(wifiRetryDelay * 2, MAX_RETRY_DELAY);
  }
}

// =================================================
// 17. TASK 6: MQTT RECONNECTION WITH BACKOFF
// =================================================

void manageMQTTConnection() {
    // Simulated network failure
  if (simulateWiFiFailure || simulateMQTTFailure) {
    if (mqttClient.connected()) {
      mqttClient.disconnect();
    }
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    if (mqttClient.connected()) mqttClient.disconnect();
    return;
  }

  if (mqttClient.connected()) {
    mqttRetryDelay = 1000;
    return;
  }

  if (millis() >= nextMQTTAttempt) {
    Serial.println("[TASK 6] Attempting MQTT reconnection...");

    if (mqttClient.connect(clientId)) {
      Serial.println("[TASK 6] MQTT reconnected successfully.");
      mqttRetryDelay = 1000;
    } else {
      Serial.printf("[TASK 6] MQTT reconnect failed. State: %d\n", mqttClient.state());
      nextMQTTAttempt = millis() + mqttRetryDelay;
      mqttRetryDelay = min(mqttRetryDelay * 2, MAX_RETRY_DELAY);
    }
  }
}
// =================================================
// 18. MQTT AND DATA AGGREGATION TASK
// =================================================

void mqttTask(void *parameter) {
  registerWatchdogTask();

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD, 6);

  mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
  mqttClient.setBufferSize(512);
  mqttClient.setKeepAlive(15);
  mqttClient.setSocketTimeout(2);

  unsigned long lastPublish = 0;
  unsigned long lastBufferSync = 0;

  SensorData sensorData = {0, 0};
  EnvironmentData environmentData = {NAN, NAN, 0, 0};
  PatientData patientData = {0, 0, 0, 0, 0, 0};

  float heartRateSum = 0;
  float spo2Sum = 0;
  float bodyTempSum = 0;

  float roomTempSum = 0;
  float humiditySum = 0;
  float oxygenSum = 0;
  float aqiSum = 0;

  int medicalCount = 0;
  int facilityCount = 0;

  nextWiFiAttempt = millis() + 1000;
  nextMQTTAttempt = millis() + 1000;
  // Button detection variables
bool lastWiFiReading = HIGH;
bool stableWiFiState = HIGH;
unsigned long wifiLastChange = 0;

bool lastMQTTReading = HIGH;
bool stableMQTTState = HIGH;
unsigned long mqttLastChange = 0;

const unsigned long debounceDelay = 50;

  while (true) {
   // ---------- WIFI BUTTON DETECTION ----------
bool wifiReading = digitalRead(WIFI_TEST_BUTTON);

if (wifiReading != lastWiFiReading) {
  wifiLastChange = millis();
}

if (millis() - wifiLastChange > debounceDelay) {
  if (wifiReading != stableWiFiState) {
    stableWiFiState = wifiReading;

    if (stableWiFiState == LOW) {
      simulateWiFiFailure = !simulateWiFiFailure;

      Serial.println(simulateWiFiFailure ?
                     "Wi-Fi failure simulation: ON" :
                     "Wi-Fi failure simulation: OFF");
    }
  }
}

lastWiFiReading = wifiReading;


// ---------- MQTT BUTTON DETECTION ----------
bool mqttReading = digitalRead(MQTT_TEST_BUTTON);

if (mqttReading != lastMQTTReading) {
  mqttLastChange = millis();
}

if (millis() - mqttLastChange > debounceDelay) {
  if (mqttReading != stableMQTTState) {
    stableMQTTState = mqttReading;

    if (stableMQTTState == LOW) {
      simulateMQTTFailure = !simulateMQTTFailure;

      Serial.println(simulateMQTTFailure ?
                     "MQTT failure simulation: ON" :
                     "MQTT failure simulation: OFF");
    }
  }
}

lastMQTTReading = mqttReading; 
    manageWiFiConnection();
    manageMQTTConnection();

    if (mqttClient.connected()) {
      mqttClient.loop();

      // Sync one stored message at a time.
      if (bufferCount > 0 && millis() - lastBufferSync >= 250) {
        synchroniseOfflineBuffer();
        lastBufferSync = millis();
      }
    }

    // Run the publish cycle even while disconnected. publishOrBuffer()
    // stores each reading during an outage for later synchronisation.
    if (millis() - lastPublish >= MQTT_PUBLISH_INTERVAL) {
        xQueuePeek(sensorMqttQueue, &sensorData, 0);
        xQueuePeek(environmentMqttQueue, &environmentData, 0);
        xQueuePeek(patientMqttQueue, &patientData, 0);

        char payload[256];

        // 1. Electrical data
        snprintf(payload, sizeof(payload),
                 "{\"voltage_adc\":%d,\"current_adc\":%d}",
                 sensorData.voltage, sensorData.current);
        publishOrBuffer(electricalTopic, payload);

        // 2. Environmental data
        if (isnan(environmentData.temperature) || isnan(environmentData.humidity)) {
          snprintf(payload, sizeof(payload),
                   "{\"temperature\":null,\"humidity\":null}");
        } else {
          snprintf(payload, sizeof(payload),
                   "{\"temperature\":%.1f,\"humidity\":%.1f}",
                   environmentData.temperature, environmentData.humidity);
        }
        publishOrBuffer(environmentTopic, payload);

        // 3. Patient simulation data
        snprintf(payload, sizeof(payload),
                 "{\"sim_ecg\":%d,\"sim_systolic\":%d,\"sim_diastolic\":%d}",
                 patientData.ecgSample, patientData.systolic, patientData.diastolic);
        publishOrBuffer(patientTopic, payload);

        // 4. Medical dashboard data
        snprintf(payload, sizeof(payload),
                 "{\"heart_rate\":%d,\"spo2\":%.1f,\"body_temperature\":%.1f}",
                 patientData.heartRate, patientData.spo2, patientData.bodyTemperature);
        publishOrBuffer(medicalTopic, payload);

        // 5. Facility dashboard data
        snprintf(payload, sizeof(payload),
                 "{\"room_temperature\":%.1f,\"humidity\":%.1f,\"oxygen_level\":%.1f,\"aqi\":%d}",
                 environmentData.temperature, environmentData.humidity,
                 environmentData.oxygenLevel, environmentData.aqi);
        publishOrBuffer(facilityTopic, payload);

        // Medical aggregation
        if (patientData.heartRate > 0 && patientData.spo2 > 0 &&
            patientData.bodyTemperature > 0) {
          heartRateSum += patientData.heartRate;
          spo2Sum += patientData.spo2;
          bodyTempSum += patientData.bodyTemperature;
          medicalCount++;
        }

        // Facility aggregation
        if (!isnan(environmentData.temperature) && !isnan(environmentData.humidity)) {
          roomTempSum += environmentData.temperature;
          humiditySum += environmentData.humidity;
          oxygenSum += environmentData.oxygenLevel;
          aqiSum += environmentData.aqi;
          facilityCount++;
        }

        if (medicalCount >= 12) {
          snprintf(payload, sizeof(payload),
                   "{\"average_heart_rate\":%.1f,\"average_spo2\":%.1f,\"average_body_temperature\":%.1f,\"samples\":%d}",
                   heartRateSum / medicalCount, spo2Sum / medicalCount,
                   bodyTempSum / medicalCount, medicalCount);
          publishOrBuffer(medicalSummaryTopic, payload);

          heartRateSum = spo2Sum = bodyTempSum = 0;
          medicalCount = 0;
        }

        if (facilityCount >= 12) {
          snprintf(payload, sizeof(payload),
                   "{\"average_room_temperature\":%.1f,\"average_humidity\":%.1f,\"average_oxygen\":%.1f,\"average_aqi\":%.1f,\"samples\":%d}",
                   roomTempSum / facilityCount, humiditySum / facilityCount,
                   oxygenSum / facilityCount, aqiSum / facilityCount, facilityCount);
          publishOrBuffer(facilitySummaryTopic, payload);

          roomTempSum = humiditySum = oxygenSum = aqiSum = 0;
          facilityCount = 0;
        }

      Serial.println("[MQTT] Publish cycle completed or messages buffered.");
      lastPublish = millis();
    }

    updateConnectionStatus();
    resetWatchdog();
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}
// =================================================
// 19. SETUP
// =================================================

void setup() {
  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(DOSAGE_PIN, INPUT);
  pinMode(CONFIRM_BUTTON_PIN, INPUT_PULLUP);
  pinMode(33, INPUT);
  pinMode(SAMPLING_POT_PIN, INPUT);

  pinMode(BUTTON_10_PIN, INPUT_PULLUP);
  pinMode(BUTTON_45_PIN, INPUT_PULLUP);
  pinMode(BUTTON_90_PIN, INPUT_PULLUP);
  pinMode(MODE_BUTTON_PIN, INPUT_PULLUP);
  pinMode(WIFI_TEST_BUTTON, INPUT_PULLUP);
pinMode(MQTT_TEST_BUTTON, INPUT_PULLUP);

  bedServo.setPeriodHertz(50);
  bedServo.attach(SERVO_PIN, 500, 2400);
  bedServo.write(0);

  digitalWrite(LED_PIN, LOW);
  noTone(BUZZER_PIN);

  analogReadResolution(12);
  randomSeed(micros());
  dht.begin();

  Wire.begin(21, 22);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED initialization failed");
    while (true) delay(1000);
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("TASK 1 - TASK 6");
  display.println("System Starting...");
  display.display();

  // Unique MQTT client ID
  snprintf(clientId, sizeof(clientId), "WokwiESP32-%08X",
           (uint32_t)(ESP.getEfuseMac() & 0xFFFFFFFF));

  // MQTT topic names (same topic structure as Tasks 1-5)
  snprintf(electricalTopic, sizeof(electricalTopic),
           "wokwi/esp32/demo/%s/electrical", clientId);
  snprintf(environmentTopic, sizeof(environmentTopic),
           "wokwi/esp32/demo/%s/environment", clientId);
  snprintf(patientTopic, sizeof(patientTopic),
           "wokwi/esp32/demo/%s/patient", clientId);
  snprintf(medicalTopic, sizeof(medicalTopic),
           "wokwi/esp32/demo/%s/medical", clientId);
  snprintf(facilityTopic, sizeof(facilityTopic),
           "wokwi/esp32/demo/%s/facility", clientId);
  snprintf(medicalSummaryTopic, sizeof(medicalSummaryTopic),
           "wokwi/esp32/demo/%s/medical/summary", clientId);
  snprintf(facilitySummaryTopic, sizeof(facilitySummaryTopic),
           "wokwi/esp32/demo/%s/facility/summary", clientId);

  Serial.println("\nMQTT TOPICS:");
  Serial.println(electricalTopic);
  Serial.println(environmentTopic);
  Serial.println(patientTopic);
  Serial.println(medicalTopic);
  Serial.println(facilityTopic);
  Serial.println(medicalSummaryTopic);
  Serial.println(facilitySummaryTopic);

  // Create queues (length 1 because xQueueOverwrite is used)
  sensorDisplayQueue = xQueueCreate(1, sizeof(SensorData));
  sensorAlertQueue = xQueueCreate(1, sizeof(SensorData));
  environmentDisplayQueue = xQueueCreate(1, sizeof(EnvironmentData));
  environmentAlertQueue = xQueueCreate(1, sizeof(EnvironmentData));
  patientDisplayQueue = xQueueCreate(1, sizeof(PatientData));
  patientAlertQueue = xQueueCreate(1, sizeof(PatientData));
  sensorMqttQueue = xQueueCreate(1, sizeof(SensorData));
  environmentMqttQueue = xQueueCreate(1, sizeof(EnvironmentData));
  patientMqttQueue = xQueueCreate(1, sizeof(PatientData));
  dosageDisplayQueue = xQueueCreate(1, sizeof(DosageData));
  dosageAlertQueue = xQueueCreate(1, sizeof(DosageData));

  displayMutex = xSemaphoreCreateMutex();
  displaySemaphore = xSemaphoreCreateBinary();

  if (sensorDisplayQueue == NULL || sensorAlertQueue == NULL ||
      environmentDisplayQueue == NULL || environmentAlertQueue == NULL ||
      patientDisplayQueue == NULL || patientAlertQueue == NULL ||
      sensorMqttQueue == NULL || environmentMqttQueue == NULL ||
      patientMqttQueue == NULL || dosageDisplayQueue == NULL ||
      dosageAlertQueue == NULL || displayMutex == NULL ||
      displaySemaphore == NULL) {
    Serial.println("FreeRTOS object creation failed");
    while (true) delay(1000);
  }

  // Configure Task Watchdog
  esp_task_wdt_config_t wdtConfig = {
    .timeout_ms = 5000,
    .idle_core_mask = 0,
    .trigger_panic = true
  };

  esp_err_t wdtResult = esp_task_wdt_reconfigure(&wdtConfig);
  if (wdtResult == ESP_ERR_INVALID_STATE) {
    wdtResult = esp_task_wdt_init(&wdtConfig);
  }

  if (wdtResult == ESP_OK) {
    watchdogReady = true;
    Serial.println("Task Watchdog configured successfully");
  } else {
    watchdogReady = false;
    Serial.printf("Watchdog configuration failed: %d\n", (int)wdtResult);
  }

  // Create the nine existing FreeRTOS tasks.
  xTaskCreate(sensorTask, "Sensor Task", 4096, NULL, 2, NULL);
  xTaskCreate(environmentalTask, "Environmental Task", 4096, NULL, 2, NULL);
  xTaskCreate(patientSimulationTask, "Patient Simulation Task", 4096, NULL, 2, NULL);
  xTaskCreate(displayTask, "Display Task", 4096, NULL, 1, NULL);
  xTaskCreate(alertTask, "Alert Task", 4096, NULL, 2, NULL);
  xTaskCreate(mqttTask, "MQTT Task", 8192, NULL, 1, NULL);
  xTaskCreate(dosageTask, "Dosage Task", 4096, NULL, 2, NULL);
  xTaskCreate(bedControlTask, "Bed Control", 2048, NULL, 1, NULL);
  xTaskCreate(bedServoTask, "Bed Servo", 2048, NULL, 1, NULL);
  xTaskCreate(samplingRateTask, "Sampling Rate Task", 2048, NULL, 1, NULL);

  Serial.println("All ten FreeRTOS tasks started (Tasks 1-6 integrated).");
}

// =================================================
// 20. MAIN LOOP
// =================================================

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}

// =================================================
// 21. TASK 4: SMOOTH BED ELEVATION MOVEMENT
// =================================================

void moveBedServo() {
  targetBedAngle = constrain(targetBedAngle, 0, 90);

  if (currentBedAngle < targetBedAngle) {
    currentBedAngle++;
    bedServo.write(currentBedAngle);
    vTaskDelay(pdMS_TO_TICKS(30));
  } else if (currentBedAngle > targetBedAngle) {
    currentBedAngle--;
    bedServo.write(currentBedAngle);
    vTaskDelay(pdMS_TO_TICKS(30));
  }

  static int lastReportedAngle = -1;
  if (currentBedAngle == targetBedAngle && lastReportedAngle != currentBedAngle) {
    Serial.printf("Bed Angle Reached: %d degrees\n", currentBedAngle);
    Serial.println("Status: REACHED");
    Serial.println("-------------------");
    lastReportedAngle = currentBedAngle;
  }
}

void bedServoTask(void *parameter) {
  while (true) {
    moveBedServo();
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}