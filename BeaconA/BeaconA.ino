#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEAdvertising.h>
#include <DHT.h>

// Cấu hình cảm biến DHT11
#define DHTPIN 14               // Pin kết nối DHT11
#define DHTTYPE DHT11          // DHT11
DHT dht(DHTPIN, DHTTYPE);      // Khởi tạo đối tượng DHT

// Thông tin quảng bá
#define DEVICE_NAME "MyBeaconA"
#define COMPANY_ID 0x004C      // Company ID
#define BEACON_ID 'A'          // ID tùy chỉnh (kí tự A)
#define TX_POWER 0xC5          // Tx Power

BLEAdvertising *pAdvertising = nullptr;
unsigned long lastAdvertisingRestart = 0; 
const unsigned long advertisingInterval = 10000; // 10 giây

// Hàm cập nhật và khởi động lại quảng bá BLE
void updateAndRestartAdvertising() {
  float temperature = dht.readTemperature();
  float humidity = dht.readHumidity();

  if (isnan(temperature) || isnan(humidity)) {
    Serial.println("Failed to read from DHT sensor!");
    temperature = humidity = 0;
  }
  // Tạo giá trị ngẫu nhiên cho Battery Voltage (mV)
  uint16_t batteryVoltage = random(2800, 3700);
  uint16_t tempValue = (uint16_t)(temperature * 100);
  uint16_t humValue = (uint16_t)(humidity * 100);

  uint8_t manufacturerData[10] = {
    COMPANY_ID >> 8, COMPANY_ID & 0xFF,
    BEACON_ID, TX_POWER,
    tempValue >> 8, tempValue & 0xFF,
    humValue >> 8, humValue & 0xFF,
    batteryVoltage >> 8, batteryVoltage & 0xFF // Battery Voltage (2 bytes)
  };

  BLEAdvertisementData advertisementData;
  advertisementData.setFlags(0x1A);
  advertisementData.setManufacturerData(String((char*)manufacturerData, sizeof(manufacturerData)));

  pAdvertising->setAdvertisementData(advertisementData);
  pAdvertising->start();
  Serial.printf("DHT11 : Temp=%.2f°C, Hum=%.2f%%, Battery=%dmV\n", temperature, humidity, batteryVoltage);
}

void setup() {
  Serial.begin(115200);
  dht.begin();

  BLEDevice::init(DEVICE_NAME);
  pAdvertising = BLEDevice::getAdvertising();
  updateAndRestartAdvertising();
  Serial.println("BLE Beacon A advertising");
}

void loop() {
  if (millis() - lastAdvertisingRestart > advertisingInterval) {
    pAdvertising->stop();
    delay(100); // Đảm bảo quảng bá dừng hoàn toàn
    updateAndRestartAdvertising();
    lastAdvertisingRestart = millis();
  }
}
