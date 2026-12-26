
#include <Wire.h>

// AGR12040C00 I2C
#define AGR_ADDR 0x50

// ESP32
#define SDA_PIN 21
#define SCL_PIN 22

// He so doi don vi
#define KPA_TO_MMHG 7.50062f

unsigned long okCount = 0;
unsigned long crcFail = 0;
unsigned long readFail = 0;
unsigned long writeFail = 0;

void setup() {
  Serial.begin(115200);
  delay(1000);

  Wire.begin(SDA_PIN, SCL_PIN);

  // I2C 50 kHz theo code Hshop
  Wire.setClock(50000);
  Wire.setTimeOut(200);

  Serial.println();
  Serial.println("========================");
  Serial.println("AGR12040C00 I2C TEST");
  Serial.println("Range: 0 - 40 kPa");
  Serial.println("ESP32 SDA=21 SCL=22");
  Serial.println("========================");
}

void loop() {

  // BUOC 1: Gui lenh do
  Wire.beginTransmission(AGR_ADDR);
  Wire.write(0xAC);
  Wire.write(0x12);

  uint8_t error = Wire.endTransmission();

  if (error != 0) {
    writeFail++;

    Serial.printf(
      "WRITE ERROR: %u\n", error
    );

    delay(500);
    return;
  }

  // BUOC 2: Doi cam bien do
  delay(120);

  // BUOC 3: Doc 4 byte theo code Hshop
  uint8_t count = Wire.requestFrom(
    (uint8_t)AGR_ADDR,
    (uint8_t)4
  );

  if (count != 4) {
    readFail++;

    Serial.printf(
      "READ ERROR: Received %u bytes\n",
      count
    );

    while (Wire.available()) {
      Wire.read();
    }

    delay(500);
    return;
  }

  // BUOC 4: Lay du lieu
  uint8_t status = Wire.read();
  uint8_t data0 = Wire.read();
  uint8_t data1 = Wire.read();
  uint8_t crc = Wire.read();

  uint8_t calculatedCRC = data0 ^ data1;

  if (crc != calculatedCRC) {
    crcFail++;

    Serial.printf(
      "CRC ERROR: Received=%02X Expected=%02X\n",
      crc, calculatedCRC
    );

    delay(500);
    return;
  }

  // BUOC 5: Ghep du lieu 16 bit
  int16_t raw = (int16_t)(
    ((uint16_t)data0 << 8) | data1
  );

  float pressureKPa = raw / 10.0f;

  // Kiem tra dai do
  if (pressureKPa < -1.0f ||
      pressureKPa > 41.0f) {
    readFail++;
    Serial.println("ERROR: OUT OF RANGE");
    delay(500);
    return;
  }

  // BUOC 6: Chuyen kPa sang mmHg
  float pressureMMHg =
    pressureKPa * KPA_TO_MMHG;

  okCount++;

  // In ket qua
  Serial.println("------------------------");

  Serial.printf(
    "STATUS: 0x%02X\n",
    status
  );

  Serial.printf(
    "RAW: %d\n",
    raw
  );

  Serial.printf(
    "PRESSURE: %.2f kPa\n",
    pressureKPa
  );

  Serial.printf(
    "PRESSURE: %.2f mmHg\n",
    pressureMMHg
  );

  Serial.printf(
    "OK=%lu CRC_FAIL=%lu "
    "READ_FAIL=%lu WRITE_FAIL=%lu\n",
    okCount, crcFail, readFail, writeFail
  );

  delay(500);
}
