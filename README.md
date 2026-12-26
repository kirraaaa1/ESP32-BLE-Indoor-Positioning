# ESP32 BLE Indoor Positioning

Three fixed ESP32 beacons broadcast Bluetooth Low Energy (BLE) packets. A mobile ESP32 scanner estimates the distance to each beacon from the received signal strength (RSSI), then calculates its 2D position using trilateration. It displays the coordinates on a 16×2 I²C LCD and sends them to Firebase Realtime Database over Wi-Fi.

![Three ESP32 beacons surrounding the scanner and LCD](images/system.jpg)

## Hardware and firmware

| Sketch | Position in meters | Function |
| --- | --- | --- |
| [Beacon A](BeaconA/BeaconA.ino) | (0, 0) | Broadcasts ID A |
| [Beacon B](BeaconB/BeaconB.ino) | (5, 0) | Broadcasts ID B |
| [Beacon C](BeaconC/BeaconC.ino) | (2.5, 4) | Broadcasts ID C |
| [Scanner](BeaconScanner/BeaconScanner.ino) | Mobile | Scans BLE packets, estimates position and updates the LCD and Firebase |

Each beacon reads temperature and humidity from a DHT11 sensor on GPIO 14. The battery voltage field contains a simulated value.

## How positioning works

The scanner converts RSSI to an estimated distance in meters using the log-distance path loss model.

```text
d = 10 ^ ((A - RSSI) / (10 × n))
```

The default reference signal strength **A** is −98 dBm at one meter. The path loss exponent **n** defaults to 2.4. Each distance defines a circle around a beacon. The scanner uses the three distances and known beacon coordinates to estimate its position. Walls, reflections and people can change the signal strength, so the circles may not meet at a single point.

| Trilateration | Example LCD output |
| --- | --- |
| ![Three distance circles around the beacons](images/trilateration.jpg) | ![Estimated coordinates on the LCD](images/lcd.jpg) |

## Setup

1. Install ESP32 board support in the Arduino IDE, along with DHT sensor library, LiquidCrystal_I2C and Firebase Arduino Client Library for ESP8266 and ESP32 (`Firebase_ESP_Client`).
2. Flash each beacon sketch to a separate ESP32. Place the beacons at the coordinates above or update their coordinates in the scanner sketch to match your layout.
3. Copy [secrets.example.h](BeaconScanner/secrets.example.h) to `BeaconScanner/secrets.h`. Enter your Wi-Fi credentials, Firebase API key and database URL. Enable anonymous authentication and configure database rules for the required writes. Git ignores the local secrets file.
4. Connect the I²C LCD at address `0x27` to the fourth ESP32 and flash the scanner sketch. Open the Serial Monitor at 115200 baud.
5. Check that the scanner detects all three IDs. Compare the LCD coordinates with `/UserLocation/x` and `/UserLocation/y` in Firebase.
6. For calibration, measure RSSI at one meter to set **A**, then use readings at several known distances to adjust **n** for the room.

## Image credits and testing status

The photographs and diagram come from Tạ Minh Quang’s 2024 graduation report, *Hệ thống định vị trong nhà sử dụng BLE* (Indoor Positioning Using BLE), University of Science, VNU-HCM, PDF pages 11 and 17.

The Beacon B sketch was adapted from Beacon A by changing the device name and beacon ID. The sketches in this repository have not been compiled or tested on hardware. The LCD photograph shows a result from the original report.
