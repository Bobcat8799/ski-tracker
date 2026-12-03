#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include "SparkFun_LSM6DSV16X.h"

// XIAO ESP32-C3 wiring (shared SPI bus)
const int PIN_SCK    = D1;
const int PIN_MISO   = D2;
const int PIN_MOSI   = D3;
const int PIN_CS_IMU = D4;
const int PIN_CS_SD  = D5;

SparkFun_LSM6DSV16X_SPI myLSM;
sfe_lsm_data_t accelData;
sfe_lsm_data_t gyroData;

File dataFile;

float xcal = 0, ycal = 0, zcal = 0;     // gyro bias at rest (mdps)
float roll = 0, pitch = 0, yaw = 0;     // orientation (degrees)
unsigned long lastSample = 0;

const int BUF_SIZE = 4096;
const int MAX_LINE_LEN = 160;               // longest possible line, with margin
char buf[BUF_SIZE];
int bufPos = 0;

void halt(const char *msg) {
  while (true) {                        // stop here; never reach loop()
    Serial.println(msg);
    delay(1000);
  }
}

void flushBuffer() {
  if (bufPos == 0) return;
  dataFile.write((uint8_t *)buf, bufPos);
  dataFile.flush();
  bufPos = 0;
}

void setup() {
  Serial.begin(115200);
  delay(2000);                          // time to open the monitor; doesn't block on battery

  // Deselect both devices before the bus starts
  pinMode(PIN_CS_IMU, OUTPUT); digitalWrite(PIN_CS_IMU, HIGH);
  pinMode(PIN_CS_SD,  OUTPUT); digitalWrite(PIN_CS_SD,  HIGH);

  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI);

  // SD card: new numbered file each power-on
  if (!SD.begin(PIN_CS_SD, SPI)) halt("Card mount failed");
  char fname[16];
  for (int i = 1; i <= 999; i++) {
    snprintf(fname, sizeof(fname), "/log%03d.csv", i);
    if (!SD.exists(fname)) break;
  }
  dataFile = SD.open(fname, FILE_WRITE);
  if (!dataFile) halt("File open failed");
  dataFile.println("t_us,ax_mg,ay_mg,az_mg,gx_mdps,gy_mdps,gz_mdps,roll,pitch,yaw");
  Serial.printf("Logging to %s\n", fname);

  // IMU over SPI
  if (!myLSM.begin(PIN_CS_IMU)) halt("IMU did not begin, check wiring");
  myLSM.deviceReset();
  while (!myLSM.getDeviceReset()) delay(1);

  myLSM.enableBlockDataUpdate();
  myLSM.setAccelDataRate(LSM6DSV16X_ODR_AT_120Hz);
  myLSM.setAccelFullScale(LSM6DSV16X_16g);
  myLSM.setGyroDataRate(LSM6DSV16X_ODR_AT_120Hz);
  myLSM.setGyroFullScale(LSM6DSV16X_2000dps);
  myLSM.enableFilterSettling();
  myLSM.enableAccelLP2Filter();
  myLSM.setAccelLP2Bandwidth(LSM6DSV16X_XL_STRONG);
  myLSM.enableGyroLP1Filter();
  myLSM.setGyroLP1Bandwidth(LSM6DSV16X_GY_ULTRA_LIGHT);

  // Gyro calibration: 3 s, keep still
  Serial.println("Calibrating, keep still");
  int n = 0;
  unsigned long calStart = millis();
  while (millis() - calStart < 3000) {
    if (myLSM.checkStatus()) {
      myLSM.getGyro(&gyroData);
      xcal += gyroData.xData;
      ycal += gyroData.yData;
      zcal += gyroData.zData;
      n++;
    }
  }
  if (n == 0) halt("No IMU data during calibration");
  xcal /= n; ycal /= n; zcal /= n;
  Serial.printf("Calibrated on %d samples\n", n);

  lastSample = micros();
}

void loop() {
  if (!myLSM.checkStatus()) return;     // no new sample yet: do nothing

  unsigned long now = micros();
  float dt = (now - lastSample) / 1e6f; // real seconds since last sample
  lastSample = now;

  myLSM.getAccel(&accelData);
  myLSM.getGyro(&gyroData);

  // Bias-corrected rates in deg/s (library gives mdps)
  float rollRate  = -(gyroData.xData - xcal) / 1000.0f;
  float pitchRate = -(gyroData.yData - ycal) / 1000.0f;
  float yawRate   =  (gyroData.zData - zcal) / 1000.0f;

  // Accelerometer-only angles (degrees)
  float accRoll  = atan2(accelData.yData, accelData.zData) * 180.0f / PI;
  float accPitch = atan2(accelData.xData,
                         sqrt(accelData.yData * accelData.yData +
                              accelData.zData * accelData.zData)) * 180.0f / PI;

  // Complementary filter: same weights and signs as your original
  roll  = 0.98f * (roll  + rollRate  * dt) + 0.02f * (-accRoll);
  pitch = 0.98f * (pitch + pitchRate * dt) + 0.02f * accPitch;
  yaw  += yawRate * dt;                 // gyro only: will drift over time

  if (BUF_SIZE - bufPos < MAX_LINE_LEN) flushBuffer();
  bufPos += snprintf(buf + bufPos, BUF_SIZE - bufPos,
                     "%lu,%.1f,%.1f,%.1f,%.0f,%.0f,%.0f,%.3f,%.3f,%.3f\n",
                     now,
                     accelData.xData, accelData.yData, accelData.zData,
                     gyroData.xData, gyroData.yData, gyroData.zData,
                     roll, pitch, yaw);
  Serial.print(roll);
  Serial.print(", ");
  Serial.println(pitch);
}