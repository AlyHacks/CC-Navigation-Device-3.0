//add libraries. wire.h loads built-in libary for i2c communication, but mpu6050 loads mpu specific driver for readable numbers, and sensor framework unified across diff sensor brands
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

#define I2C_SDA 6
#define I2C_SCL 7
//creates global object called mpu that can be used to access the sensor's functions and data
Adafruit_MPU6050 mpu;

float offsetX = 0, offsetY = 0, offsetZ = 0;
float angleX = 0, angelY = 0, angelZ = 0;
unsigned long lastTime = 0;

void setup(){

  Serial.begin(115200);
  // Initialize I2C on ESP32-C3 pins
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(400000); // 400 kHz which is fast mode for irc communcations

  if (!mpu.begin()) {
    Serial.println("Failed to find IMU chip. Check wiring!");
    while (1) {
      delay(10);
    }
  }

  mpu.setAccelerometerRange(MPU6050_RANGE_8_G); //sets the max acceleration to -/+ 8g, 1g= 9.8m/s^2 (changeable)
  mpu.setGyroRange(MPU6050_RANGE_500_DEG); //max measureable rotation speed -/+ 500 degrees/sec
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ); //21 Hz filter bandwidth 

//calibration for gyro offsets, BOARD MUST BE STILL -- baseline is 0 if still
  const int Samples = 500;
  for (int i = 0; i < Samples; i++){
    sensors_event_t a,g,temp;
    mpu.getEvent(&a, &g, &temp);
    offsetX += g.gyro.x;
    offsetY += g.gyro.y;
    offsetZ += g.gyro.z;
    delay(5);

  }

  //averages
  offsetX /= Samples;
  offsetY /= Samples;
  offsetZ /= Samples;

  lastTime = micros();
}

void loop(){
  sensors_event_t a, g, temp; //declares 3 empty data containers for a=acceleration, g=gyroscope, temp=temperature
  mpu.getEvent(&a, &g, &temp); //fills the containers with data from the sensor
  unsigned long now = micros(); // current time in microseconds
  float dt = (now - lastTime)/1000000.0; // convert microseconds to seconds
  lastTime = now; //repeating the process for next loop

  float rateX = g.gyro.x - offsetX;
  float rateY = g.gyro.y - offsetY;
  float rateZ = g.gyro.z - offsetZ;

  angleRX += rateX * dt;
  angleRY += rateY * dt;
  angleRZ += rateZ * dt;

  angleX = angleRX*RAD_TO_DEG;
  angleY = angleRY*RAD_TO_DEG;
  angleZ = angleRZ*RAD_TO_DEG;

// linear acceleration along x, y, z axes in m/s^2 and angular velocity along x, y, z axes in rad/s
  Serial.print("Accel (m/s^2) X: "); Serial.print(a.acceleration.x);
  Serial.print(" Y: "); Serial.print(a.acceleration.y);
  Serial.print(" Z: "); Serial.println(a.acceleration.z);

  Serial.print("Gyro (rad/s)  X: "); Serial.print(rateX);
  Serial.print(" Y: "); Serial.print(rateY);
  Serial.print(" Z: "); Serial.println(rateZ);

  Serial.print("Angle (rad)   X: "); Serial.print(angleX);
  Serial.print(" Y: "); Serial.print(angleY);
  Serial.print(" Z: "); Serial.println(angleZ);

  delay(10);
}