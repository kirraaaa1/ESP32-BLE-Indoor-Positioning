# Định vị trong nhà bằng ESP32 và BLE

Ba ESP32 đặt tại các vị trí cố định phát gói quảng bá BLE. Một ESP32 di động đo cường độ tín hiệu (RSSI) từ từng trạm, ước lượng khoảng cách rồi tính tọa độ (x, y) bằng phương pháp trilateration. Bộ thu hiển thị kết quả trên LCD 16×2 và gửi dữ liệu qua Wi-Fi lên Firebase Realtime Database.

![Mô hình gồm ba beacon và bộ thu có LCD](images/system.jpg)

## Từ tín hiệu đến tọa độ

| Firmware | Tọa độ mặc định (m) | Vai trò |
|---|---|---|
| [Beacon A](BeaconA/BeaconA.ino) | (0, 0) | Phát ID A |
| [Beacon B](BeaconB/BeaconB.ino) | (5, 0) | Phát ID B, dựng lại từ A |
| [Beacon C](BeaconC/BeaconC.ino) | (2.5, 4) | Phát ID C |
| [Scanner](BeaconScanner/BeaconScanner.ino) | Di động | Quét BLE, tính vị trí và cập nhật LCD, Firebase |

Mỗi beacon đọc nhiệt độ và độ ẩm từ DHT11 trên GPIO 14. Trường điện áp pin trong gói tin dùng số ngẫu nhiên để mô phỏng.

Bộ thu đổi RSSI thành khoảng cách theo công thức `d = 10^((A − RSSI)/(10n))`. Với thông số mặc định A = −98 dBm và n = 2.4, RSSI −98 dBm tương ứng 1 m. Mỗi khoảng cách là bán kính của một đường tròn quanh beacon. Sai số RSSI có thể khiến ba đường tròn không giao nhau tại một điểm.

| Nguyên lý định vị | Tọa độ trên LCD trong báo cáo |
|---|---|
| ![Ba đường tròn khoảng cách](images/trilateration.jpg) | ![Màn hình User Location](images/lcd.jpg) |

## Chạy thử

1. Cài hỗ trợ ESP32 trong Arduino IDE cùng các thư viện DHT sensor library, LiquidCrystal_I2C và Firebase Arduino Client Library for ESP8266 and ESP32 (Firebase_ESP_Client).
2. Nạp từng sketch A, B, C lên một ESP32 riêng. Đặt ba trạm theo bảng hoặc sửa các tọa độ trong scanner cho khớp vị trí thực tế.
3. Sao chép [secrets.example.h](BeaconScanner/secrets.example.h) thành `BeaconScanner/secrets.h`. Điền Wi-Fi, API key và URL cơ sở dữ liệu của bạn. Bật đăng nhập ẩn danh trong Firebase Authentication và cấu hình quyền ghi phù hợp. Giữ secrets.h trên máy.
4. Kết nối LCD I2C địa chỉ 0x27 với ESP32 thứ tư, nạp BeaconScanner và mở Serial Monitor ở 115200 baud. Kiểm tra đủ ba ID, khoảng cách trên LCD và hai giá trị `/UserLocation/x`, `/UserLocation/y` trên Firebase.
5. Đo RSSI ở 1 m để hiệu chỉnh A, sau đó kiểm tra tại nhiều khoảng cách đã biết để điều chỉnh n cho căn phòng.

## Nguồn và phạm vi

Ảnh trích từ *Hệ thống định vị trong nhà sử dụng BLE*, báo cáo đồ án tốt nghiệp của Tạ Minh Quang, Trường Đại học Khoa học Tự nhiên, ĐHQG-HCM, 2024 (trang PDF 11 và 17).

Tệp mang tên BeaconB ban đầu là [chương trình kiểm tra cảm biến áp suất AGR12](extras/AGR12/AGR12.ino), được lưu riêng. Sketch BLE cho B được tạo từ A bằng cách đổi tên và ID. Bộ mã trong kho chưa được biên dịch hoặc kiểm thử trên phần cứng. Ảnh LCD là kết quả từ báo cáo gốc.
