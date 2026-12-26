#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <math.h>
#include <BLEAdvertisedDevice.h>
#if defined(ESP32)
#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include <addons/TokenHelper.h>
#include <addons/RTDBHelper.h>
#include "esp_system.h"  // For esp_task_wdt_reset()
#include "esp_task_wdt.h"
BLEAdvertisedDevice *myDevice_A = nullptr;
BLEAdvertisedDevice *myDevice_B = nullptr;
BLEAdvertisedDevice *myDevice_C = nullptr;
#endif
// Cấu hình LCD
#define LCD_ADDRESS 0x27 // Địa chỉ I2C của LCD (thường là 0x27 hoặc 0x3F)
#define LCD_COLUMNS 16
#define LCD_ROWS 2
LiquidCrystal_I2C lcd(LCD_ADDRESS, LCD_COLUMNS, LCD_ROWS);
// Set Firebase project details
#include "secrets.h"

// Company ID và danh sách Beacon ID
#define COMPANY_ID 0x004C // Apple Company ID
#define SCAN_INTERVAL 5000 // Thời gian quét (ms)
// Firebase configuration
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;
unsigned long sendDataPrevMillis = 0;
unsigned long count = 0;
const int scanTime = 3;
bool signupOK = false;
// Tọa độ beacon
const float serverA_x = 0.0, serverA_y = 0.0; // Tọa độ Beacon A
const float serverB_x = 5.0, serverB_y = 0.0;
const float serverC_x = 2.5, serverC_y = 4.0;

// Tham số công thức tính khoảng cách
const float A = -98;   // RSSI tại khoảng cách 1m (điều chỉnh theo thiết bị thực tế)
const float n = 2.4;   // Hệ số suy giảm tín hiệu (2.0 là mặc định)

// Trạng thái phát hiện beacon
bool detectedA = false;
bool detectedB = false;
bool detectedC = false;

// Lưu khoảng cách của từng beacon
float distance_A = 0;
float distance_B = 0;
float distance_C = 0;
// Lưu thông tin RSSI vào biến toàn cục
int rssi_A = 0, rssi_B = 0, rssi_C = 0;
// Biến quét BLE
BLEScan *pBLEScan;
unsigned long lastStateChange = 0; // Lưu thời gian thay đổi trạng thái
const unsigned long stateInterval = 2000; // Thời gian chờ giữa các trạng thái


enum State {
    INIT,
    SCANNING,
    PROCESSING,
    PROCESSING_BEACON_A,
    PROCESSING_BEACON_B,
    PROCESSING_BEACON_C,
    DISPLAYING,
    TRILATERATION,
    IDLE
};
State currentState = INIT;

// Hàm tính khoảng cách
float calculateDistance(int rssi) {
    return pow(10, (A - rssi) / (10 * n));
}
// Hàm xác định vị trí dựa trên trilateration
void trilateration(float distance_A, float distance_B, float distance_C) {
    // Tính toán phương trình
    float A1 = 2 * (serverB_x - serverA_x);
    float B1 = 2 * (serverB_y - serverA_y);
    float C1 = distance_A * distance_A - distance_B * distance_B - serverA_x * serverA_x - serverA_y * serverA_y + serverB_x * serverB_x + serverB_y * serverB_y;

    float A2 = 2 * (serverC_x - serverA_x);
    float B2 = 2 * (serverC_y - serverA_y);
    float C2 = distance_A * distance_A - distance_C * distance_C - serverA_x * serverA_x - serverA_y * serverA_y + serverC_x * serverC_x + serverC_y * serverC_y;

    float denominator = (A1 * B2 - A2 * B1);
    if (fabs(denominator) < 1e-6) {
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Calc Failed");
        lcd.setCursor(0, 1);
        lcd.print("Check Beacons");
        delay(2000);
        return;
    }

    float x = (C1 * B2 - C2 * B1) / denominator;
    float y = (C1 * A2 - C2 * A1) / denominator;

    // Hiển thị kết quả lên LCD
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("User Location:");
    lcd.setCursor(0, 1);
    lcd.printf("(%.2f,%.2f)", x, y);
    delay(3000);
  // Save computed location to Firebase
    String locationPathX = "/UserLocation/x";
    String locationPathY = "/UserLocation/y";
    // Kiểm tra kết nối Firebase
    if (!Firebase.ready()) {
        Serial.println("Firebase not ready. Reconnecting...");
        delay(2000);
        return;
    }
    if (Firebase.RTDB.setFloat(&fbdo, locationPathX, x)) {
        Serial.println("User X coordinate saved to Firebase.");
    } else {
        Serial.print("Failed to save X ");
        Serial.println(fbdo.errorReason());
    }
    if (Firebase.RTDB.setFloat(&fbdo, locationPathY, y)) {
        Serial.println("User Y coordinate saved to Firebase.");
    } else {
        Serial.print("Failed to save Y ");
        Serial.println(fbdo.errorReason());
    }
}
void saveToFirebase(const char* beaconID,const String& data, int rssi, float distance,float locationX, float locationY,float batteryVoltage) {
    FirebaseJson json;
    String path = "/Beacons/";
    path += beaconID;
    // Parse temperature and humidity from data
    int separatorIndex = data.indexOf(',');
    if (separatorIndex == -1) {
        Serial.println("Invalid data format. Expected 'humidity,temperature'");
    }
    String humidity = data.substring(0, separatorIndex);
    String temperature = data.substring(separatorIndex + 1);

    // Tạo JSON để lưu dữ liệu
    json.set("humidity", humidity.toFloat());
    json.set("temperature", temperature.toFloat());
    json.set("RSSI", rssi);
    json.set("Distance", distance);
    json.set("Location/x", locationX);
    json.set("Location/y", locationY);
    json.set("BatteryVoltage", batteryVoltage); // Lưu giá trị điện áp pin
    // Lưu JSON vào Firebase
    if (Firebase.RTDB.setJSON(&fbdo, path.c_str(), &json)) {
        Serial.print("Data for Beacon ");
        Serial.print(beaconID);
        Serial.println(" saved successfully");
    } else {
        Serial.print("Failed to save data for Beacon ");
        Serial.print(beaconID);
        Serial.print(". Error: ");
        Serial.println(fbdo.errorReason());
    }
}
// Callback xử lý khi phát hiện thiết bị BLE
class MyAdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks {
  void parseManufacturerData(uint8_t *data, size_t length, int rssi) {
    if (length < 4) {
      return; // Bỏ qua gói tin không hợp lệ
    }

    // Kiểm tra Company ID
    uint16_t companyId = (data[0] << 8) | data[1];
    if (companyId != COMPANY_ID) {
      return; // Không phải beacon tùy chỉnh
    }

    // Kiểm tra Beacon ID
    char beaconId = data[2];
    float distance = calculateDistance(rssi); // Tính khoảng cách từ RSSI

    // Debug: In thông tin nhận được qua Serial
    Serial.print("Beacon ID: ");
    Serial.print(beaconId);
    Serial.print(", RSSI: ");
    Serial.print(rssi);
    Serial.print(" dBm, Distance: ");
    Serial.print(distance, 2);
    Serial.println(" m");
  }
void onResult(BLEAdvertisedDevice advertisedDevice) override {
    if (advertisedDevice.haveManufacturerData()) {
        String manufacturerData = advertisedDevice.getManufacturerData();
        if (manufacturerData.length() < 10) { // Dữ liệu không đủ dài
            return;
        }
        uint8_t* data = (uint8_t*)manufacturerData.c_str();
        uint16_t companyId = (data[0] << 8) | data[1]; // Xác định Company ID
        if (companyId != COMPANY_ID) {
            return; // Không phải beacon của bạn
        }

        char beaconId = data[2]; // Beacon ID
        if (beaconId == 'A') {
            myDevice_A = new BLEAdvertisedDevice(advertisedDevice);
            detectedA = true;
        } else if (beaconId == 'B') {
            myDevice_B = new BLEAdvertisedDevice(advertisedDevice);
            detectedB = true;
        } else if (beaconId == 'C') {
            myDevice_C = new BLEAdvertisedDevice(advertisedDevice);
            detectedC = true;
        }
    }
}
};
void readManufacturerData(BLEAdvertisedDevice* myDevice, float &temperature, float &humidity,float &batteryVoltage) {
    String manufacturerData = myDevice->getManufacturerData();
    if (manufacturerData.length() < 10) {
        Serial.println("Manufacturer data too short!");
        return;
    }
    // Chuyển đổi manufacturerData thành dạng byte array
    uint8_t* data = (uint8_t*)manufacturerData.c_str();

    // Xác định các byte theo cấu trúc
    uint16_t companyID = (data[0] << 8) | data[1];  // 2 bytes cho Company ID
      if (companyID != COMPANY_ID) {
      Serial.println("Company ID mismatch!");
      return;
    }
    uint8_t beaconID = data[2];                      // 1 byte cho Beacon ID
    uint8_t txPower = data[3];                       // 1 byte cho TX Power
    uint16_t temperatureRaw = (data[4] << 8) | data[5]; // 2 bytes cho nhiệt độ
    uint16_t humidityRaw = (data[6] << 8) | data[7];    // 2 bytes cho độ ẩm
    uint16_t batteryVoltageRaw = (data[8] << 8) | data[9]; // 2 bytes cho điện áp pin

    // Chuyển giá trị nhiệt độ và độ ẩm về dạng float
    temperature = temperatureRaw / 100.0;  // Chia cho 100 để lấy giá trị thực
    humidity = humidityRaw / 100.0;        // Chia cho 100 để lấy giá trị thực
    batteryVoltage = batteryVoltageRaw / 1000.0; // Chia cho 1000 để chuyển thành volt

}
// Hàm hiển thị kết quả lên LCD
void updateLCD() {
  lcd.clear(); // Xóa màn hình LCD
  if (distance_A > 0) {
    lcd.setCursor(0, 0);
    lcd.print("Beacon A:");
    lcd.setCursor(0, 1);
    lcd.print("Dist: ");
    lcd.print(distance_A, 2);
    lcd.print(" m");
    delay(2000); // Hiển thị 2 giây
  }
  if (distance_B > 0) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Beacon B:");
    lcd.setCursor(0, 1);
    lcd.print("Dist: ");
    lcd.print(distance_B, 2);
    lcd.print(" m");
    delay(2000); // Hiển thị 2 giây
  }
  if (distance_C > 0) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Beacon C:");
    lcd.setCursor(0, 1);
    lcd.print("Dist: ");
    lcd.print(distance_C, 2);
    lcd.print(" m");
    delay(2000); // Hiển thị 2 giây
  }
    currentState = IDLE; // Chuyển sang trạng thái IDLE sau khi hiển thị
    lastStateChange = millis();
}
void handleInit() {
    lcd.begin();
    lcd.backlight();
    lcd.print("Initializing...");
    BLEDevice::init("");
    pBLEScan = BLEDevice::getScan();
    pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
    pBLEScan->setActiveScan(true);
    pBLEScan->setInterval(100);
    pBLEScan->setWindow(99);

    // Chuyển sang trạng thái quét
    currentState = SCANNING;
    lastStateChange = millis();
}

void handleScanning() {
    lcd.clear();
    lcd.print("Scanning...");
    myDevice_A = nullptr;
    myDevice_B = nullptr;
    myDevice_C = nullptr;
    detectedA = false;
    detectedB = false;
    detectedC = false;
    pBLEScan->start(scanTime, false);
    // Chuyển sang trạng thái xử lý sau khi quét
    currentState = PROCESSING;
    lastStateChange = millis();
}

void handleProcessing() {
    // Xử lý beacon A
    if (detectedA && myDevice_A != nullptr) {
        rssi_A = myDevice_A->getRSSI();
        distance_A = calculateDistance(rssi_A);
        float temperatureA = 0.0;
        float humidityA = 0.0;
        float batteryA = 0.0;
        readManufacturerData(myDevice_A, temperatureA, humidityA, batteryA);
        saveToFirebase("A", String(temperatureA) + "," + String(humidityA), rssi_A, distance_A, serverA_x, serverA_y, batteryA);
    } 
    // Xử lý beacon B
    if (detectedB && myDevice_B != nullptr) {
        String manufacturerData = myDevice_B->getManufacturerData();
        if (manufacturerData.length() < 10) {
        Serial.println("Invalid manufacturer data for Beacon B");
        detectedB = false; // Hủy bỏ trạng thái
        return;
        }
        rssi_B = myDevice_B->getRSSI();
        distance_B = calculateDistance(rssi_B);
        float temperatureB = 0.0;
        float humidityB = 0.0;
        float batteryB = 0.0;
        readManufacturerData(myDevice_B, temperatureB, humidityB, batteryB);
        saveToFirebase("B", String(temperatureB) + "," + String(humidityB), rssi_B, distance_B, serverB_x, serverB_y, batteryB);
    }
    // Xử lý beacon C
    if (detectedC && myDevice_C != nullptr) {
        rssi_C = myDevice_C->getRSSI();
        distance_C = calculateDistance(rssi_C);
        float temperatureC = 0.0;
        float humidityC = 0.0;
        float batteryC = 0.0;
        readManufacturerData(myDevice_C, temperatureC, humidityC, batteryC);
        saveToFirebase("C", String(temperatureC) + "," + String(humidityC), rssi_C, distance_C, serverC_x, serverC_y, batteryC);
    }
        currentState = DISPLAYING;
        lastStateChange = millis();
}


void handleDisplaying() {
    updateLCD();
    if(detectedA && detectedB && detectedC) {
    currentState = TRILATERATION;
    } else {
    currentState = IDLE;
    }
    lastStateChange = millis(); // Cập nhật thời gian chuyển trạng thái
}

void handleTrilateration() {
    // Kiểm tra xem tất cả các khoảng cách đều đã được xác định
    if (distance_A > 0 && distance_B > 0 && distance_C > 0) {
        trilateration(distance_A, distance_B, distance_C); // Tính toán tọa độ người dùng
    }
    // Chuyển trạng thái sang IDLE
    currentState = IDLE;
    lastStateChange = millis();
}

void handleIdle() {
    lcd.clear();
    lcd.print("Waiting...");
    delay(5000); // Nghỉ 1 giây trước khi quét lại
    currentState = INIT;
    lastStateChange = millis();
}

void setup() {
  Serial.begin(115200);
  Serial.println("Starting BLE Scanner");
   // Kiểm tra Wifi
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
  delay(1000);
  Serial.println("Connecting to WiFi...");
  }
  Serial.println("Connected to WiFi");
  // Kiểm tra API & URL
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;
  auth.token.uid = "";  // Use empty UID for anonymous authentication
  config.signer.tokens.legacy_token = "";
  config.token_status_callback = tokenStatusCallback; //see addons/TokenHelper.h
  /* Sign up */
  if (Firebase.signUp(&config, &auth, "", "")){
  Serial.println("ok");
  signupOK = true;
  } else {
  Serial.printf("%s\n", config.signer.signupError.message.c_str());
  }
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);
  // Khởi tạo LCD
  lcd.begin();
  lcd.backlight();
  lcd.print("Initializing...");

  // Khởi tạo BLE
  BLEDevice::init("");
  pBLEScan = BLEDevice::getScan();
  pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
  pBLEScan->setActiveScan(true); // Chế độ quét chủ động
  pBLEScan->setInterval(100);
  pBLEScan->setWindow(99);
  // Hiển thị trạng thái ban đầu
  lcd.clear();
  lcd.print("Scanning...");
}

void loop() {
    switch (currentState) {
        case INIT: 
            handleInit(); 
            break;
        case SCANNING: 
            handleScanning(); 
            break;
        case PROCESSING: 
            handleProcessing(); 
            break;
        case DISPLAYING: 
            handleDisplaying(); 
            break;
        case TRILATERATION: 
            handleTrilateration(); 
            break;
        case IDLE: 
            handleIdle(); 
            break;
    }
}

