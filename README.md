# RoboCar thời gian thực trên ESP32

Firmware hiện được cấu hình cho **ESP32 DevKit (chip ESP32, target `esp32`)**, ESP-IDF **5.4.4**, cảm biến HC-SR04 và driver TB6612FNG. Đây là cấu hình phần cứng nhóm xác nhận; nó khác baseline ESP32-S3 trong `Specification_Robocar.md`.

## Trạng thái so với đặc tả

- Đã có các task FreeRTOS riêng cho an toàn, cảm biến, tránh vật cản/dừng, điều khiển motor, điều hướng lệnh, command, telemetry và logger.
- HC-SR04 được đo bằng ngắt hai sườn ECHO; mẫu có sequence, timestamp, khoảng cách và trạng thái. Mất ba chu kỳ mẫu liên tiếp sẽ yêu cầu SAFE_STOP.
- TB6612FNG được giữ ở STBY thấp khi khởi động và khi dừng. Lệnh dừng được latch; chỉ SafetyTask xóa latch sau khi có yêu cầu reset và hai mẫu liên tiếp lớn hơn ngưỡng phục hồi.
- GPIO marker A/B/C được dành cho sự kiện ECHO, bắt đầu xử lý obstacle và lệnh dừng.
- **Chưa đáp ứng FR-04:** phần cứng hiện không có encoder, vì vậy firmware không đo tốc độ bánh, không kiểm tra encoder và không thể chứng minh stopping distance theo tốc độ.
- **Chưa nghiệm thu được deadline vật lý:** ngưỡng 250 mm, phục hồi 350 mm, tốc độ PWM và timeout là giá trị khởi đầu; cần đo trên xe và được phê duyệt. HC-SR04 có chu kỳ đo dài, nên không được suy diễn kết quả phần mềm A→C thành độ trễ toàn chuỗi.
- Đặc tả yêu cầu ESP32-S3; cấu hình hiện tại là ESP32 cổ điển theo board thực tế. Để nghiệm thu theo nguyên bản đặc tả cần board S3 và cập nhật target/pin map.

## Phần cứng và chân mặc định

| Tín hiệu | ESP32 GPIO |
|---|---:|
| TB6612 PWMA / PWMB | 25 / 26 |
| TB6612 AIN1 / AIN2 | 27 / 14 |
| TB6612 BIN1 / BIN2 | 32 / 33 |
| TB6612 STBY | 13 |
| HC-SR04 TRIG / ECHO | 23 / 34 |
| Marker A / B / C | 18 / 19 / 21 |

Đây là map đề xuất cho ESP32 DevKit thông thường, cần đối chiếu đúng module trước khi cấp nguồn. **Không nối ECHO 5 V trực tiếp vào ESP32**: dùng cầu chia áp/chuyển mức xuống 3,3 V. Nối chung GND giữa ESP32, sensor và TB6612. Dùng nguồn riêng phù hợp cho động cơ, công tắc ngắt nguồn động cơ và kéo STBY xuống thấp bằng phần cứng. Không để bánh chạm mặt sàn khi kiểm tra lần đầu.

## Build và nạp

Trong ESP-IDF Command Prompt/PowerShell đã nạp môi trường ESP-IDF 5.4.4:

```powershell
idf.py set-target esp32
idf.py build
idf.py -p COMx flash monitor
```

`sdkconfig.defaults` khóa target ESP32, tick FreeRTOS 1 kHz, một lõi và CPU 240 MHz. Nếu đã có `sdkconfig`, `sdkconfig.defaults` chỉ áp dụng cho cấu hình mới; kiểm tra target và tick trong `sdkconfig` trước khi build. Không dùng kết quả build của ESP32 làm bằng chứng nghiệm thu ESP32-S3.

## Điều khiển an toàn qua serial

Xe không tự chạy sau khi khởi động. Chờ sensor báo khoảng cách hợp lệ và hai mẫu liên tiếp trên 350 mm, sau đó gửi từng lệnh kết thúc bằng Enter:

- `start` hoặc `forward`: chạy tiến với PWM giới hạn.
- `reverse`, `left`, `right`: lệnh điều khiển tương ứng; chỉ được chấp nhận khi RUNNING.
- `stop`: dừng ngay và latch SAFE_STOP.
- `reset`: yêu cầu SafetyTask phục hồi về READY. Chỉ được chấp nhận khi đường đi thông thoáng; sau đó gửi `start` để chạy lại.

Vật cản ở khoảng cách không quá 250 mm, ba mẫu cảm biến timeout liên tiếp, quá hạn heartbeat hoặc deadline motor đều đưa xe vào SAFE_STOP. Phần mềm không thay thế công tắc ngắt nguồn vật lý.

## Đo và CSV

Logger gửi các cột CSV cơ sở cùng khoảng cách và PWM qua serial; queue telemetry gửi không chặn từ các task cần thời gian thực. GPIO A/B/C cần được quan sát bằng logic analyzer để đo latency; UART không thay thế phép đo marker. Lưu ý ESP-IDF log có thể xen giữa các dòng CSV, nên lưu nguyên log và trích riêng các dòng CSV trước khi phân tích.

Script `analysis/analyze_timing.py` kiểm tra CSV đã trích xuất, deadline/miss và thống kê min/mean/median/P95/P99/max/stddev. Kết quả là thống kê thực nghiệm, không phải chứng minh WCET.
