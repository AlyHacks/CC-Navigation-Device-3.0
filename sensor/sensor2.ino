#include <esp_now.h>
#include <WiFi.h>
#include <Wire.h>
#include "esp_wifi.h"
#include <SparkFun_VL53L5CX_Library.h>
#include <math.h>
#include <vector>
//#include <iostream>
//#include <algorithm>

unsigned long startRange;
unsigned long endRange;
unsigned long range;
bool movingCloser = false;
std::vector<int> distanceHistory;
int maxHistorySize = 5;
int closerCount = 0;


#define I2C_SDA D4
#define I2C_SCL D5

SparkFun_VL53L5CX sensor;
VL53L5CX_ResultsData results;

int imageResolution = 0; 
int imageWidth = 0;

struct DistanceData {
    int minimum = 1000000;
    int minColumn = -1;
    bool newData = false;
};

uint8_t broadcastAddress1[] = {0xAC, 0x27, 0x6E, 0x7E, 0xA3, 0xA8};
uint8_t broadcastAddress2[] = {0xAC, 0x27, 0x6E, 0xFA, 0xDB, 0xC8};

esp_now_peer_info_t peerInfo;

// callback when data is sent
void OnDataSent(const wifi_tx_info_t *tx_info, esp_now_send_status_t status) {

  Serial.print("\r\nLast Packet Send Status:\t");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Delivery Success" : "Delivery Fail");
  
}
 
void setup() {
  // Init Serial Monitor
  Serial.begin(115200);
  delay(1000);
 
  // Set device as a Wi-Fi Station
  WiFi.mode(WIFI_STA);
  esp_wifi_set_ps(WIFI_PS_NONE);
  esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);

  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(400000);

  //Serial.println('Range'+ range1);

  // Init ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }

  // Once ESPNow is successfully Init, we will register for Send CB to
  // get the status of Trasnmitted packet
  esp_now_register_send_cb(OnDataSent);
  
  // Register peer 1
  memset(&peerInfo, 0, sizeof(peerInfo));
  memcpy(peerInfo.peer_addr, broadcastAddress1, 6);
  peerInfo.channel = 1;  
  peerInfo.encrypt = false;
         
  if (esp_now_add_peer(&peerInfo) != ESP_OK){
    Serial.println("Failed to add peer 1");
    return;
  }
//register peer 2
  memset(&peerInfo, 0, sizeof(peerInfo));
  memcpy(peerInfo.peer_addr, broadcastAddress2, 6);
  peerInfo.channel = 1;
  peerInfo.encrypt = false;
  if (esp_now_add_peer(&peerInfo) != ESP_OK){
    Serial.println("Failed to add peer 2");
    return;
  }


  Serial.println(sensor.getAddress());

  Serial.println("Initializing sensor board. This can take up to 10s. Please wait.");

  if (sensor.begin() == false) {
    Serial.println(F("Sensor not found - check your wiring. Freezing"));
    return;
  }

  sensor.setResolution(8*8); //Enable all 64 pads

  //set measurement frequency
  if (sensor.setRangingFrequency(10)) {
    Serial.print("Ranging frequency: ");
    Serial.println(sensor.getRangingFrequency());
  } else {
    Serial.println("Failed to set ranging frequency.");
  }
  
  imageResolution = sensor.getResolution(); //Query sensor for current resolution - either 4x4 or 8x8
  imageWidth = int(sqrt(imageResolution)); //Calculate printing width

  sensor.startRanging();

  //Serial.print("sensor has started ranging.");


}

void checkDistanceHistory(std::vector<int> distanceHistory, bool& movingCloser) {
    movingCloser = false;
    int closerCount = 0;
  //if the distances are decreasnig by 5 then movingCloser is true, otherwise false
    if (distanceHistory.size() >= 3) {
      for (size_t i = 1; i < distanceHistory.size(); ++i) {
        if (distanceHistory[i] <= distanceHistory[i - 1] - 7) {
            closerCount++;
            if (closerCount >= 3) {
                movingCloser = true;
                break;
            }
        } else {        
            closerCount = 0;
        }
      }
    } else {
      movingCloser = false; // Not enough data to determine trend
    }

}

DistanceData minDistance(){
  if (sensor.isDataReady()) {

    int minColumn = -1; 

    int minimum = 1000000; //fake value to be replaced in the minimum logic
    
    if (sensor.getRangingData(&results)) {
      DistanceData distData;
      distData.newData = true;
      //Read distance data into array
      //The ST library returns the data transposed from zone mapping shown in datasheet
      //Pretty-print data with increasing y, decreasing x to reflect reality

      
        for (int y = 0 ; y <= imageWidth * (imageWidth - 1) ; y += imageWidth) {
          for (int x = imageWidth - 1 ; x >= 0 ; x--) {

            int idx = x + y;
            int distance = results.distance_mm[idx];
            int status = results.target_status[idx];

            if (status == 5 && distance > 0 && distance < minimum) {
              minimum = distance;
              minColumn = x;
            }
          }
        }

    }
    return {minimum, minColumn, true};
  }
  return{};
}

void checkDistance(DistanceData &distData, bool movingCloser){
  if (distData.minimum <= 300 && distData.minimum > 3){
    if (distData.minColumn >= 0 && distData.minColumn <= 2) {
        esp_err_t result = esp_now_send(broadcastAddress1, (uint8_t *)&distData.minimum, sizeof(distData.minimum));
      
      
      if (result != ESP_OK) {
        Serial.println("Error sending the data to 1");
      }
    } else if (distData.minColumn >= 5 && distData.minColumn <= 7) {
        esp_err_t result2 = esp_now_send(broadcastAddress2, (uint8_t *)&distData.minimum, sizeof(distData.minimum));
      
      if (result2 != ESP_OK) {
        Serial.println("Error sending the data to 2");
      }

    } else if (distData.minColumn >= 3 && distData.minColumn <= 4) {
        esp_err_t result1 = esp_now_send(broadcastAddress1, (uint8_t *)&distData.minimum, sizeof(distData.minimum));
        esp_err_t result2 = esp_now_send(broadcastAddress2, (uint8_t *)&distData.minimum, sizeof(distData.minimum));
      
      if (result1 != ESP_OK) {
        Serial.println("Error sending the data to 1");
      }
      if (result2 != ESP_OK) {
        Serial.println("Error sending the data to 2");
      }
      }
  } else if (movingCloser && distData.minimum > 300 && distData.minimum < 1000) { 
      if (distData.minColumn >= 0 && distData.minColumn <= 2) {
        esp_err_t result = esp_now_send(broadcastAddress1, (uint8_t *)&distData.minimum, sizeof(distData.minimum));
      
      
      if (result != ESP_OK) {
        Serial.println("Error sending the data to 1");
      }
    } else if (distData.minColumn >= 5 && distData.minColumn <= 7) {
        esp_err_t result2 = esp_now_send(broadcastAddress2, (uint8_t *)&distData.minimum, sizeof(distData.minimum));
      
      if (result2 != ESP_OK) {
        Serial.println("Error sending the data to 2");
      }

      } else if (distData.minColumn >= 3 && distData.minColumn <= 4) {
        esp_err_t result1 = esp_now_send(broadcastAddress1, (uint8_t *)&distData.minimum, sizeof(distData.minimum));
        esp_err_t result2 = esp_now_send(broadcastAddress2, (uint8_t *)&distData.minimum, sizeof(distData.minimum));
      
        if (result1 != ESP_OK) {
          Serial.println("Error sending the data to 1");
        }
        if (result2 != ESP_OK) {
          Serial.println("Error sending the data to 2");
        }
      }

  } else {
      distData.minimum = 1000000; //reset minimum if not moving closer
      if (distData.minColumn >= 0 && distData.minColumn <= 2) {
            esp_err_t result = esp_now_send(broadcastAddress1, (uint8_t *)&distData.minimum, sizeof(distData.minimum));
          
          
        if (result != ESP_OK) {
          Serial.println("Error sending the data to 1");
        }
      } else if (distData.minColumn >= 5 && distData.minColumn <= 7) {
          esp_err_t result2 = esp_now_send(broadcastAddress2, (uint8_t *)&distData.minimum, sizeof(distData.minimum));
        
        if (result2 != ESP_OK) {
          Serial.println("Error sending the data to 2");
        }

      } else if (distData.minColumn >= 3 && distData.minColumn <= 4) {
        esp_err_t result1 = esp_now_send(broadcastAddress1, (uint8_t *)&distData.minimum, sizeof(distData.minimum));
        esp_err_t result2 = esp_now_send(broadcastAddress2, (uint8_t *)&distData.minimum, sizeof(distData.minimum));
      
        if (result1 != ESP_OK) {
          Serial.println("Error sending the data to 1");
        }
        if (result2 != ESP_OK) {
          Serial.println("Error sending the data to 2");
        }
      }

}
}

void loop() {
  
  DistanceData distData = minDistance();
  int minimum = distData.minimum;
  int minColumn = distData.minColumn;
  //startRange = millis();

  //Poll sensor for new data
  if (!distData.newData) {
    return; // No new data available, exit the loop early
  }

  else{
    if (minColumn != -1) {
      if (distanceHistory.size() >= maxHistorySize) {
          distanceHistory.erase(distanceHistory.begin());
          distanceHistory.push_back(minimum);
      } if (distanceHistory.size() < maxHistorySize) {
          distanceHistory.push_back(minimum);
      }
      checkDistanceHistory(distanceHistory, movingCloser); 
  } else {
      distanceHistory.clear(); // Clear history if no valid minimum found
      movingCloser = false; // No valid minimum found, reset movingCloser
  }

  checkDistance(distData, movingCloser);
  }
}