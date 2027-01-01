#include <esp_now.h>
#include <WiFi.h>
#include <Wire.h>
#include "esp_wifi.h"
#include <SparkFun_VL53L5CX_Library.h>
#include <math.h>
#include <vector>

bool movingCloser = false;
std::vector<int> distanceHistory;
const size_t maxHistorySize = 5;

SparkFun_VL53L5CX sensor;
VL53L5CX_ResultsData results;

int imageResolution = 0;
int imageWidth = 0;

struct DistanceData {
  int minimum = 1000000;
  int minColumn = -1;
  bool newData = false;
};

// MAC address of your one receiver board
uint8_t broadcastAddress[] = {0xE8, 0xF6, 0x0A, 0x11, 0x74, 0x54};

esp_now_peer_info_t peerInfo;

// callback when data is sent
void OnDataSent(const wifi_tx_info_t *tx_info, esp_now_send_status_t status) {
  Serial.print("\r\nLast Packet Send Status:\t");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Delivery Success" : "Delivery Fail");
}

// print the problem and stop, so loop() never runs with a half-finished setup
void halt(const char *message) {
  Serial.println(message);
  while (1) delay(1000);
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  // Set device as a Wi-Fi Station
  WiFi.mode(WIFI_STA);
  esp_wifi_set_ps(WIFI_PS_NONE);
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);

  Wire.begin();
  Wire.setClock(400000);

  if (esp_now_init() != ESP_OK) halt("Error initializing ESP-NOW");

  esp_now_register_send_cb(OnDataSent);

  // Register the one peer
  memset(&peerInfo, 0, sizeof(peerInfo));
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = 1;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) halt("Failed to add peer");

  Serial.println("Initializing sensor board. This can take up to 10s. Please wait.");

  if (!sensor.begin()) halt("Sensor not found - check your wiring. Freezing");

  sensor.setResolution(8 * 8);

  if (sensor.setRangingFrequency(10)) {
    Serial.print("Ranging frequency: ");
    Serial.println(sensor.getRangingFrequency());
  } else {
    Serial.println("Failed to set ranging frequency.");
  }

  imageResolution = sensor.getResolution();
  imageWidth = int(sqrt(imageResolution));

  sensor.startRanging();
}

// movingCloser is true after 3 drops in a row of at least 7 mm
void checkDistanceHistory(const std::vector<int> &history, bool &closing) {
  closing = false;
  int closerCount = 0;

  for (size_t i = 1; i < history.size(); ++i) {
    if (history[i] <= history[i - 1] - 7) {
      closerCount++;
      if (closerCount >= 3) {
        closing = true;
        break;
      }
    } else {
      closerCount = 0;
    }
  }
}

DistanceData minDistance() {
  DistanceData distData;  // newData starts as false

  if (!sensor.isDataReady() || !sensor.getRangingData(&results)) return distData;

  distData.newData = true;

  for (int y = 0; y <= imageWidth * (imageWidth - 1); y += imageWidth) {
    for (int x = imageWidth - 1; x >= 0; x--) {
      int distance = results.distance_mm[x + y];
      int status = results.target_status[x + y];

      if (status == 5 && distance > 0 && distance < distData.minimum) {
        distData.minimum = distance;
        distData.minColumn = x;
      }
    }
  }
  return distData;
}

void checkDistance(DistanceData &distData, bool closing) {
  if (distData.minColumn < 0) return;  // no valid reading, send nothing

  bool veryClose = distData.minimum <= 300;
  bool approaching = closing && distData.minimum < 1000;

  // 1000000 tells the receiver "nothing to alert about"
  if (!veryClose && !approaching) distData.minimum = 1000000;

  esp_err_t result = esp_now_send(broadcastAddress, (uint8_t *)&distData.minimum, sizeof(distData.minimum));

  if (result != ESP_OK) Serial.println("Error sending the data");
}

void loop() {
  DistanceData distData = minDistance();

  if (!distData.newData) return;  // no new frame yet

  if (distData.minColumn != -1) {
    if (distanceHistory.size() >= maxHistorySize) {
      distanceHistory.erase(distanceHistory.begin());
    }
    distanceHistory.push_back(distData.minimum);
    checkDistanceHistory(distanceHistory, movingCloser);
  } else {
    distanceHistory.clear();
    movingCloser = false;
  }

  checkDistance(distData, movingCloser);
}