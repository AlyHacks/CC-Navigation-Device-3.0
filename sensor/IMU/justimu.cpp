#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

Adafruit_MPU6050 mpu;
unsigned long lastRead = 0;

void setup() {
  Serial.begin(115200);
  delay(2000);
  Wire.begin(4, 5);  // SDA, SCL

  if (!mpu.begin()) {
    Serial.println("MPU6050 not found. Check wiring.");
    while (true) delay(10);
  }
}

void loop() {
  if (millis() - lastRead >= 50) {  // 20 Hz, non-blocking
    lastRead = millis();

    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    Serial.printf("Accel %.2f %.2f %.2f | Gyro %.2f %.2f %.2f\n",
                  a.acceleration.x, a.acceleration.y, a.acceleration.z,
                  g.gyro.x, g.gyro.y, g.gyro.z);
  }
}