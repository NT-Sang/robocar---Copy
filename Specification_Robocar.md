ET6210 \| Các hệ thống thời gian thực

**ĐẶC TẢ HỆ THỐNG (SPECIFICATION)**

**Robot-car thời gian thực trên ESP32-S3 + FreeRTOS**

Nhóm 1 — Real-time Obstacle Avoidance Car

| **Thuộc tính**       | **Nội dung**                                                                                                                                                                                                             |
|----------------------|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Mã tài liệu**      | ET6210-RTC-group-01 / SPEC                                                                                                                                                                                               |
| **Phiên bản**        | 2.0 — hiệu chỉnh từ bản v1.0 sau khi đối chiếu với hướng dẫn ET6210-PBL-RTC (phiên bản 2026.1)                                                                                                                           |
| **Ngày cập nhật**    | 27/10/2026                                                                                                                                                                                                               |
| **Nhánh dự án**      | Nhóm 1 — Real-time Obstacle Avoidance Car: phát hiện vật cản và phát lệnh dừng hoặc đổi hướng trong deadline được phê duyệt                                                                                              |
| **Nền tảng**         | ESP32-S3-DevKitC-1; ESP-IDF FreeRTOS (phiên bản ESP-IDF theo baseline đã khóa của lớp)                                                                                                                                   |
| **Trạng thái**       | Dự thảo. Deadline chính thức và các giá trị \[TBD\] chờ dữ liệu baseline và phê duyệt của giảng viên                                                                                                                     |
| **Quy ước đánh dấu** | **\[ĐỀ XUẤT\]**: giá trị khởi đầu của nhóm, phải kiểm chứng bằng đo. **\[TBD\]**: chưa quyết định, có hạn chốt trong Phụ lục D. **\[MINH HỌA\]**: số liệu giả định để minh họa phép tính, không phải số đo trên ESP32-S3 |

**Mục lục**

- 1\. Mục đích, nguyên tắc và thuật ngữ

- 2\. Project Charter rút gọn

- 3\. Sản phẩm cuối, phạm vi và trọng tâm Nhóm 1

- 4\. Baseline chung

- 5\. Kiến trúc hệ thống

- 6\. Yêu cầu hệ thống

- 7\. Thiết kế task, ISR, đồng bộ và trạng thái

- 8\. Phân tích khả thi lập lịch

- 9\. Giao thức kiểm thử và đo lường

- 10\. Stress test và fault injection

- 11\. Kế hoạch 16 tuần, mốc nghiệm thu và phân công

- 12\. Sản phẩm phải nộp và cấu trúc repository

- 13\. Đánh giá, rubric và liêm chính học thuật

- 14\. Quản lý rủi ro và an toàn

- 15\. Báo cáo, demo và bảo vệ

- Phụ lục A–D: Biểu mẫu, truy vết yêu cầu, đối chiếu với hướng dẫn, danh mục \[TBD\]

# 1. Mục đích, nguyên tắc và thuật ngữ

Tài liệu này đặc tả sản phẩm Real-time Robo Car của Nhóm 1: yêu cầu, kiến trúc, mô hình task, phân tích lập lịch, giao thức đo, kế hoạch và tiêu chí nghiệm thu. Tài liệu là cơ sở để viết Project Charter, SRS rút gọn, Task Specification, Test Protocol và là căn cứ nghiệm thu tại các mốc M1–M5.

**Kết luận cốt lõi của dự án:** xe chạy được chỉ là điều kiện cần. Nhóm phải chứng minh hệ thống đáp ứng ràng buộc thời gian bằng mô hình task, phân tích lập lịch, dữ liệu đo và thử nghiệm quá tải hoặc lỗi.

### Nguyên tắc đánh giá áp dụng cho toàn bộ tài liệu

- Tính đúng đắn về thời gian được đánh giá ngang với tính đúng đắn chức năng.

- Mọi kết luận định lượng phải truy nguyên được về dữ liệu thô và cấu hình chạy (commit hash, tham số, điều kiện thử).

- Chức năng mở rộng không bù cho việc thiếu task model, phân tích hoặc dữ liệu đo.

- Điểm nhóm phản ánh sản phẩm chung; điểm cá nhân phản ánh đóng góp và năng lực giải thích.

- Khi tài liệu trên Internet khác với baseline đã khóa của lớp, baseline và thông báo chính thức của giảng viên được ưu tiên.

### Thuật ngữ

| **Thuật ngữ**         | **Ý nghĩa trong tài liệu**                                                                         |
|-----------------------|----------------------------------------------------------------------------------------------------|
| **ISR**               | Interrupt Service Routine — chương trình phục vụ ngắt                                              |
| **T / MIAT**          | Chu kỳ (task tuần hoàn) hoặc minimum inter-arrival time (task sporadic)                            |
| **C (WCET)**          | Thời gian thực thi trong trường hợp xấu nhất của một job                                           |
| **D**                 | Deadline tương đối của một job                                                                     |
| **B**                 | Blocking time do tài nguyên dùng chung                                                             |
| **R**                 | Response time của task theo response-time analysis                                                 |
| **RMS / DM**          | Rate Monotonic / Deadline Monotonic — gán ưu tiên cố định theo chu kỳ / deadline                   |
| **t_A, t_B, t_C**     | Mốc GPIO marker: sự kiện (A), task bắt đầu xử lý (B), lệnh PWM dừng đã cập nhật (C)                |
| **L_isr-task**        | Độ trễ ngắt đến task: t_B − t_A                                                                    |
| **L_sense-actuate**   | Độ trễ từ sự kiện cảm biến đến lệnh PWM dừng: t_C − t_A                                            |
| **SAFE_STOP / FAULT** | Trạng thái đã ngắt lệnh động cơ (reset có kiểm soát) / lỗi không thể tiếp tục (cần người vận hành) |
| **P95 / P99**         | Phân vị thứ 95 / 99 của phân bố mẫu đo                                                             |

# 2. Project Charter rút gọn

<table>
<colgroup>
<col style="width: 21%" />
<col style="width: 78%" />
</colgroup>
<thead>
<tr class="header">
<th><strong>Trường</strong></th>
<th><strong>Nội dung</strong></th>
</tr>
</thead>
<tbody>
<tr class="odd">
<td><strong>Vấn đề cần giải quyết</strong></td>
<td>Xe robot di động phải phát hiện vật cản và dừng hoặc đổi hướng trong một thời hạn xác định. Nếu chuỗi cảm biến → xử lý → PWM trễ hoặc mất dữ liệu mà xe không dừng thì có nguy cơ va chạm. Cần chứng minh bằng số liệu rằng chuỗi này đáp ứng deadline, kể cả khi hệ thống quá tải hoặc cảm biến lỗi.</td>
</tr>
<tr class="even">
<td><strong>Người dùng / stakeholder</strong></td>
<td>Giảng viên học phần ET6210 (nghiệm thu, phê duyệt deadline); Nhóm 1 (phát triển); các nhóm khác (so sánh trên cùng baseline và giao thức đo); người vận hành khi thử nghiệm xe.</td>
</tr>
<tr class="odd">
<td><strong>Mục tiêu đo được</strong></td>
<td><p>(1) L_sense-actuate (t_C − t_A) có maximum ≤ deadline được phê duyệt, trong mọi cấu hình của ma trận thử nghiệm (mục 9.7).</p>
<p>(2) Deadline-miss ratio của task hard (SafetyTask, MotorControlTask, ObstacleTask) bằng 0 trong 5 lần × 60 s ở mức tải nền đã công bố.</p>
<p>(3) Mất dữ liệu cảm biến → SAFE_STOP trong thời gian không quá D của RT-04.</p>
<p>(4) Mọi bảng và biểu đồ sinh lại được từ dữ liệu thô bằng script.</p></td>
</tr>
<tr class="even">
<td><strong>Phạm vi bắt buộc</strong></td>
<td>Mục 3.2.</td>
</tr>
<tr class="odd">
<td><strong>Ngoài phạm vi</strong></td>
<td>Wi-Fi, BLE, ứng dụng di động, camera, bản đồ/định vị, SMP hai lõi, điều khiển nâng cao, AI. Chỉ xem xét khi phần cốt lõi đã đạt (mục 3.3).</td>
</tr>
<tr class="even">
<td><strong>Rủi ro chính</strong></td>
<td>Cảm biến siêu âm có chu kỳ đo dài làm chuỗi phản ứng vượt 100 ms; sụt áp/nhiễu động cơ làm sai số đo; sai dây hoặc đưa 5 V vào GPIO 3,3 V; task tuần hoàn 5 ms không đạt nếu tick FreeRTOS thấp; tích hợp dồn muộn. Chi tiết ở mục 14.</td>
</tr>
<tr class="odd">
<td><strong>Tiêu chí thành công</strong></td>
<td>Đạt M5 (Final Acceptance): xe hoàn chỉnh, repository tái lập được, dataset cuối, báo cáo; đạt chức năng, deadline và safe stop; mỗi thành viên bảo vệ cá nhân được.</td>
</tr>
</tbody>
</table>

# 3. Sản phẩm cuối, phạm vi và trọng tâm Nhóm 1

## 3.1. Sản phẩm cuối cùng cần đạt

- **Bộ điều khiển và RTOS:** ESP32-S3-DevKitC-1 chạy ESP-IDF FreeRTOS với các task riêng biệt cho cảm biến, an toàn, động cơ, giám sát và ghi dữ liệu.

- **Xe hai bánh chủ động:** điều khiển độc lập hai động cơ bằng PWM; encoder hoặc tín hiệu phản hồi tốc độ; cơ chế dừng an toàn (mặc định là dừng động cơ).

- **Hệ thống phát hiện vật cản:** thu thập khoảng cách, lọc dữ liệu, xác định nguy cơ, gửi sự kiện cho bộ điều khiển; có timeout khi cảm biến không phản hồi.

- **Hệ thống đo kiểm thời gian thực:** timestamp, latency, jitter, WCET, deadline-miss ratio; xuất CSV và phân tích bằng Python.

## 3.2. Phạm vi bắt buộc

- Điều khiển độc lập hai động cơ bằng PWM.

- Đọc encoder hoặc tín hiệu phản hồi tốc độ.

- Đọc cảm biến khoảng cách.

- Tối thiểu năm task FreeRTOS và ít nhất một ISR (bản đặc tả này dùng tám task và hai nguồn ngắt, mục 7).

- Queue cho luồng dữ liệu; mutex cho tài nguyên cần priority inheritance.

- Periodic task quan trọng dùng vTaskDelayUntil.

- Ghi timestamp và phát hiện deadline miss.

- Trạng thái dừng an toàn và xuất dữ liệu CSV.

## 3.3. Phần mở rộng

Wi-Fi, BLE, ứng dụng di động hoặc giao diện web; camera, nhận dạng hình ảnh, bản đồ, định vị; FreeRTOS SMP hai lõi và task affinity; điều khiển nâng cao, tối ưu năng lượng, mô hình AI. **Phần mở rộng chỉ được tính khi chức năng và minh chứng thời gian thực cốt lõi đã đạt.**

## 3.4. Trọng tâm và minh chứng bắt buộc của Nhóm 1

| **Trọng tâm**                     | **Minh chứng bắt buộc**                                         | **Mục trong tài liệu** |
|-----------------------------------|-----------------------------------------------------------------|------------------------|
| Sensor acquisition và lọc dữ liệu | Fault injection cảm biến (mất tín hiệu, dữ liệu sai/quá cũ)     | 5.3, 6.5, 10           |
| Interrupt-to-task latency         | Timeline GPIO marker (A → B)                                    | 9.5                    |
| Sense-to-actuate latency          | P95, P99 và maximum latency (A → C)                             | 6.4, 9.5, 9.6          |
| Emergency stop dưới tải nền       | Thử nghiệm nhiều tốc độ, nhiều khoảng cách và nhiều mức tải CPU | 9.7, 8.6, 10           |

# 4. Baseline chung

Ba nhóm dùng chung một baseline và giao thức đo để kết quả so sánh được. Cấu hình dưới đây là cấu hình đã khóa của lớp; phiên bản ESP-IDF chính xác là tag hoặc commit giảng viên công bố.

| **Thành phần**       | **Cấu hình thống nhất**                                                  |
|----------------------|--------------------------------------------------------------------------|
| **Board**            | ESP32-S3-DevKitC-1                                                       |
| **Framework**        | ESP-IDF 6.1 hoặc tag/commit giảng viên công bố                           |
| **RTOS**             | ESP-IDF FreeRTOS                                                         |
| **Ngôn ngữ**         | C11; C++17                                                               |
| **IDE**              | Visual Studio Code và ESP-IDF Extension                                  |
| **Hệ điều hành**     | Windows 11 hoặc Ubuntu 24.04 LTS 64-bit                                  |
| **Phân tích**        | Python 3; script hoặc Jupyter Notebook                                   |
| **Quản lý mã nguồn** | Repository riêng tư của nhóm; commit theo cá nhân                        |
| **Đo kiểm**          | Timestamp, GPIO marker và logic analyzer                                 |
| **Chế độ cơ bản**    | Một lõi; khóa tần số CPU; tắt Wi-Fi, BLE và power saving khi đo baseline |

## 4.1. Tiêu chí nghiệm thu baseline (mốc M2, tuần 7)

| **Mục**            | **Yêu cầu đạt**                                    |
|--------------------|----------------------------------------------------|
| **Phiên bản**      | idf.py --version đúng phiên bản                    |
| **Target**         | Dự án cấu hình cho esp32s3                         |
| **Build và flash** | Hoàn tất không lỗi trên board đúng                 |
| **Monitor**        | Hiển thị trạng thái khởi động và tên task          |
| **Periodic task**  | Có task dùng vTaskDelayUntil và chạy ổn định       |
| **Dữ liệu**        | Xuất ít nhất 1.000 timestamp                       |
| **Phân tích**      | Script đọc CSV và tính period hoặc jitter          |
| **Tái lập**        | Clone và build thành công trên máy khác trong nhóm |

Biểu mẫu Baseline Acceptance Checklist ở Phụ lục A.2. Tất cả thành viên ký; tag baseline-accepted.

## 4.2. sdkconfig.defaults \[ĐỀ XUẤT\]

Các tùy chọn tối thiểu cần khóa và commit trong sdkconfig.defaults. Tên Kconfig phải được đối chiếu lại với đúng phiên bản ESP-IDF đã khóa.

| **Mục tiêu**        | **Tùy chọn (tên tham khảo)**                                                    | **Lý do**                                                                                                  |
|---------------------|---------------------------------------------------------------------------------|------------------------------------------------------------------------------------------------------------|
| Một lõi             | CONFIG_FREERTOS_UNICORE=y                                                       | Baseline một lõi; loại bỏ biến thiên do hai lõi                                                            |
| Tick 1 kHz          | CONFIG_FREERTOS_HZ=1000                                                         | **Bắt buộc:** SafetyTask chu kỳ 5 ms không thể thực hiện chính xác nếu tick là 100 Hz (độ phân giải 10 ms) |
| Khóa CPU            | CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ_240=y; không bật CONFIG_PM_ENABLE               | Tần số cố định, không power saving                                                                         |
| Không dùng vô tuyến | Không khởi tạo Wi-Fi/BLE trong baseline                                         | Tránh nhiễu định thời                                                                                      |
| Thống kê runtime    | CONFIG_FREERTOS_USE_TRACE_FACILITY=y; CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS=y | Đo CPU utilization từng task                                                                               |
| Phát hiện lỗi       | CONFIG_FREERTOS_CHECK_STACKOVERFLOW_CANARY=y; task watchdog bật                 | Phát hiện tràn stack và task treo                                                                          |
| Cờ biên dịch        | Ghi mức tối ưu (ví dụ -Og/-O2) vào BASELINE.md                                  | WCET phụ thuộc compiler flags                                                                              |

# 5. Kiến trúc hệ thống

Hệ thống theo kiến trúc phân lớp. SafetyTask có quyền ưu tiên cao nhất và có thể ghi đè mọi lệnh điều khiển động cơ. Logger và Telemetry tách khỏi đường điều khiển tới hạn.

## 5.1. Kiến trúc phần cứng

| **Thành phần**                       | **SL** | **Vai trò**                                      |
|--------------------------------------|--------|--------------------------------------------------|
| ESP32-S3-DevKitC-1                   | 1      | Chạy chương trình và FreeRTOS                    |
| Khung xe 2WD hoặc 4WD                | 1      | Nền tảng cơ khí                                  |
| Driver TB6612FNG hoặc tương đương    | 1      | Điều khiển hai động cơ (PWM + chiều quay + STBY) |
| Động cơ DC có encoder                | 2      | Chuyển động và phản hồi tốc độ                   |
| Cảm biến khoảng cách                 | 1 bộ   | Phát hiện vật cản                                |
| Pin, mạch nguồn, công tắc ngắt nguồn | 1      | Cấp nguồn và dừng khẩn cấp bằng phần cứng        |
| Dây nối, cáp USB dữ liệu             | 1 bộ   | Tích hợp và nạp chương trình                     |
| Logic analyzer và 3 chân GPIO marker | 1 bộ   | Đo latency (A, B, C)                             |

**Sơ đồ phần cứng cần thể hiện trong docs/architecture.md:** nguồn → công tắc ngắt → driver và động cơ; bộ hạ áp → ESP32-S3; chung GND; encoder và cảm biến; ba chân GPIO marker; tụ lọc nguồn động cơ.

### Lựa chọn cảm biến khoảng cách \[TBD, chốt ở tuần 5–6\]

| **Phương án**           | **Ưu điểm**                                 | **Lưu ý kỹ thuật**                                                                                                                                                                                                                                                    |
|-------------------------|---------------------------------------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Siêu âm (kiểu HC-SR04)  | Rẻ, sẵn có, tầm đo phù hợp xe nhỏ           | Chu kỳ đo khuyến nghị theo datasheet module thường dài (khoảng 60 ms; cần kiểm chứng) → quyết định ngưỡng và deadline. Chân ECHO ra 5 V: **phải hạ áp/chuyển mức xuống 3,3 V** trước khi vào GPIO. Dùng ISR hai sườn ECHO hoặc peripheral capture để lấy độ rộng xung |
| ToF (kiểu VL53L0X, I2C) | Chu kỳ cập nhật ngắn hơn, ít nhiễu âm thanh | Dùng bus I2C chung → cần mutex/ước lượng blocking; kiểm tra điện áp 3,3 V                                                                                                                                                                                             |
| Hồng ngoại analog       | Phản hồi nhanh, đơn giản                    | Phụ thuộc vật liệu và ánh sáng; cần hiệu chuẩn, ADC lấy mẫu có chu kỳ                                                                                                                                                                                                 |

### Kế hoạch chân GPIO \[TBD — điền sau khi đối chiếu pinout board\]

| **Tín hiệu**              | **Chức năng**                       | **Ghi chú**                                              |
|---------------------------|-------------------------------------|----------------------------------------------------------|
| PWMA, PWMB                | PWM hai động cơ (LEDC/MCPWM)        | Mặc định mức thấp khi reset (pull-down)                  |
| AIN1/AIN2, BIN1/BIN2      | Chiều quay hai động cơ              |                                                          |
| STBY                      | Cho phép driver                     | Pull-down: reset hoặc ESP32 treo → driver tắt            |
| ENC_L_A/B, ENC_R_A/B      | Encoder hai bánh                    | Ưu tiên bộ đếm xung phần cứng (PCNT), tránh ISR mỗi xung |
| TRIG, ECHO (hoặc SDA/SCL) | Cảm biến khoảng cách                | Chuyển mức 5 V → 3,3 V nếu cần                           |
| MARK_A, MARK_B, MARK_C    | GPIO marker cho logic analyzer      | Ghi thanh ghi GPIO trực tiếp để overhead nhỏ             |
| E_STOP_IN (tùy chọn)      | Nút dừng khẩn cấp đọc bằng phần mềm | Nút ngắt nguồn cứng vẫn là biện pháp chính               |

Khi chọn chân phải tránh các chân strapping, chân USB và các chân dành cho flash/PSRAM tùy biến thể module; kiểm tra theo sơ đồ chân của đúng board. Không đưa 5 V trực tiếp vào GPIO.

## 5.2. Kiến trúc phần mềm phân lớp

|                                                              |
|--------------------------------------------------------------|
| **Lớp cảm biến** — Cảm biến khoảng cách · Encoder · GPIO/ISR |

↓

|                                                                                                     |
|-----------------------------------------------------------------------------------------------------|
| **Giao tiếp dữ liệu FreeRTOS** — Queue · Task notification · Timestamp · Timeout · Kiểm tra dữ liệu |

↓

|                                                                                         |                                                                                                        |
|-----------------------------------------------------------------------------------------|--------------------------------------------------------------------------------------------------------|
| **SafetyTask** — Giám sát lỗi, deadline, heartbeat; sở hữu máy trạng thái và quyền dừng | **ObstacleTask** — Lọc khoảng cách, quyết định dừng hoặc né; **NavigationTask** — chọn hành động tránh |

↓

|                                                                                            |
|--------------------------------------------------------------------------------------------|
| **MotorControlTask** — Giới hạn PWM · Kiểm tra trạng thái an toàn · Điều khiển hai động cơ |

↓

|                                                                                       |
|---------------------------------------------------------------------------------------|
| **motor_driver → TB6612FNG → Hai động cơ DC** — Dừng · Tiến · Lùi · Rẽ trái · Rẽ phải |

↓

|                                                                                                          |
|----------------------------------------------------------------------------------------------------------|
| **TelemetryTask và LoggerTask** — Timestamp, lỗi, latency, xuất CSV; không chặn đường điều khiển tới hạn |

Tài liệu docs/architecture.md phải thể hiện: task, ISR, queue, mutex, event group, timer, driver; safety supervisor và logic chuyển trạng thái; đường đi dữ liệu từ cảm biến tới cơ cấu chấp hành; logger tách khỏi đường thực thi tới hạn.

## 5.3. Đường đi dữ liệu và cơ chế giao tiếp

<table>
<colgroup>
<col style="width: 100%" />
</colgroup>
<tbody>
<tr class="odd">
<td><p><strong>ISR ECHO / sensor driver</strong> — ghi t_ISR, độ rộng xung, đặt GPIO A</p>
<p>↓ (task notification, FromISR)</p>
<p><strong>ObstacleTask</strong> — đọc mẫu, kiểm tra hợp lệ, lọc, so ngưỡng; nếu nguy hiểm → emergency_stop() (nhánh nhanh, mục 7.3)</p>
<p>↓ (queue sự kiện)</p>
<p><strong>NavigationTask</strong> (sau khi đã dừng) — chọn hướng né</p>
<p>↓ (mailbox lệnh, latest-wins)</p>
<p><strong>MotorControlTask</strong> — kiểm tra quyền chạy với SafetyTask, cập nhật PWM</p>
<p>↓</p>
<p><strong>PWM → TB6612FNG → động cơ</strong></p></td>
</tr>
</tbody>
</table>

TelemetryTask và LoggerTask nhận bản sao dữ liệu qua queue riêng, gửi không chặn (timeout 0, đếm số mẫu bị bỏ). Logger không giữ mutex làm trễ đường điều khiển.

| **Cấu trúc mẫu cảm biến (sample_t)** | **Ý nghĩa**                                          |
|--------------------------------------|------------------------------------------------------|
| **seq**                              | Số thứ tự mẫu, phát hiện mất mẫu                     |
| **t_event_us / t_isr_us**            | Timestamp µs của sự kiện và của ISR (cùng một clock) |
| **distance_mm**                      | Khoảng cách đo được                                  |
| **status**                           | VALID, TIMEOUT, OUT_OF_RANGE, INVALID                |

### Nguyên tắc hoạt động

- ISR, nếu cần, chỉ ghi nhận thời điểm, đặt cờ hoặc đánh thức task; không xử lý thuật toán dài trong ISR.

- ObstacleTask phát hiện vật cản và gửi dữ liệu qua queue; nếu cảm biến không cung cấp dữ liệu đúng hạn thì mẫu được đánh dấu TIMEOUT.

- SafetyTask đánh giá trạng thái và quyết định cho phép tiếp tục chạy hay phải dừng.

- MotorControlTask cập nhật PWM theo lệnh hợp lệ nhưng luôn tuân thủ trạng thái an toàn.

- LoggerTask ghi dữ liệu ở độ ưu tiên thấp, không được làm chậm đáng kể phản ứng dừng xe.

|                                                                                                                                                                          |
|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Lưu ý:** Không để ObstacleTask là nơi duy nhất phát hiện mọi lỗi. Nếu task này bị treo, SafetyTask vẫn phải phát hiện quá hạn (heartbeat, mục 7.6) và yêu cầu dừng xe. |

# 6. Yêu cầu hệ thống

## 6.1. Yêu cầu chức năng (FR)

| **Mã** | **Yêu cầu**                                    | **Tiêu chí nghiệm thu tối thiểu**                                                                                                                                             | **Cách kiểm**                                 |
|--------|------------------------------------------------|-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|-----------------------------------------------|
| FR-01  | Khởi động và tự kiểm tra                       | INIT kiểm tra PWM, cảm biến phản hồi trong thời gian quy định, encoder có xung khi quay thử. Lỗi khởi tạo → FAULT, động cơ không chạy; in trạng thái và tên task trên monitor | Bài thử khởi động, rút cảm biến khi bật nguồn |
| FR-02  | Điều khiển tiến, lùi, rẽ trái, rẽ phải và dừng | Đúng lệnh; duty giới hạn tối đa; SAFE_STOP luôn ghi đè lệnh chạy                                                                                                              | Nâng bánh khỏi sàn, quan sát chiều quay       |
| FR-03  | Thu thập cảm biến theo cơ chế xác định         | Mỗi mẫu có seq, timestamp, status; phát hiện timeout (không có mẫu hợp lệ sau số chu kỳ quy định)                                                                             | Không vật cản / vật cản sát / ngắt cảm biến   |
| FR-04  | Đo tốc độ bánh                                 | Đếm xung hoặc tốc độ từng bánh; kiểm tra plausibility (có PWM mà không có xung → lỗi)                                                                                         | So với đo tay/tachometer                      |
| FR-05  | Phát hiện tình huống nguy hiểm                 | So sánh khoảng cách đã lọc với ngưỡng an toàn (mục 6.5); có hysteresis                                                                                                        | Thử nhiều khoảng và tốc độ                    |
| FR-06  | Dừng khẩn cấp                                  | Ngắt lệnh động cơ ngay khi kích hoạt (phần mềm) và bằng công tắc ngắt nguồn (phần cứng); thỏa RT-01, RT-04                                                                    | GPIO marker; nhấn công tắc                    |
| FR-07  | Giám sát trạng thái task và hệ thống           | Phát hiện task không chạy hoặc quá hạn bằng heartbeat; theo dõi queue depth, stack, deadline miss                                                                             | Fault injection FI-05                         |
| FR-08  | Ghi dữ liệu đo                                 | Xuất CSV theo định dạng mục 9.6; giữ dữ liệu thô; không làm vi phạm deadline task hard                                                                                        | Chạy script kiểm tra tính hợp lệ              |
| FR-09  | Phát hiện lỗi hoặc timeout                     | Timeout cảm biến, kiểm tra dữ liệu (dải, tuổi mẫu), phát hiện queue overflow, đếm lỗi                                                                                         | FI-01 đến FI-04                               |
| FR-10  | Chuyển sang trạng thái an toàn                 | Lỗi nghiêm trọng → SAFE_STOP hoặc FAULT; chỉ chạy lại sau điều kiện phục hồi và thao tác reset có kiểm soát                                                                   | Demo và FI                                    |

## 6.2. Yêu cầu thời gian thực (RT)

| **Mã** | **Kích hoạt**                              | **Phản ứng**       | **Deadline**                                                                                                                                | **Mức tới hạn** | **Cách đo**                    |
|--------|--------------------------------------------|--------------------|---------------------------------------------------------------------------------------------------------------------------------------------|-----------------|--------------------------------|
| RT-01  | Phát hiện vật cản (mẫu hợp lệ vượt ngưỡng) | Phát lệnh dừng PWM | \[ĐỀ XUẤT\] phần mềm A→C: ≤ 50 ms; toàn chuỗi vật lý ≤ 100 ms (ngưỡng khởi đầu). Giá trị chính thức sau baseline và do giảng viên phê duyệt | Hard            | GPIO marker A→C                |
| RT-02  | Đến kỳ điều khiển (10 ms)                  | Cập nhật PWM       | \[ĐỀ XUẤT\] bằng chu kỳ (10 ms)                                                                                                             | Hard/Firm       | Timestamp release/start/finish |
| RT-03  | Có lệnh mới (start, stop, reset)           | Thực thi lệnh      | \[ĐỀ XUẤT\] ≤ 100 ms                                                                                                                        | Firm            | GPIO/timestamp                 |
| RT-04  | Mất dữ liệu cảm biến                       | SAFE_STOP          | \[ĐỀ XUẤT\] ≤ T_timeout + 10 ms; T_timeout = 3 chu kỳ đo liên tiếp không hợp lệ \[TBD\]                                                     | Hard            | Fault injection + timestamp    |

## 6.3. Yêu cầu phi chức năng (NFR)

- **NFR-01** Repository build lại được trên máy khác trong nhóm.

- **NFR-02** Không chứa khóa, token, mật khẩu hoặc dữ liệu nhạy cảm.

- **NFR-03** Dữ liệu thô không chỉnh sửa thủ công; mọi bảng và biểu đồ sinh lại bằng script.

- **NFR-04** Có timeout, kiểm tra lỗi; trạng thái an toàn mặc định là dừng động cơ (kể cả khi vi điều khiển reset hoặc treo).

- **NFR-05** Mã nguồn có module, tên rõ ràng, tài liệu đủ để nhóm khác kiểm tra.

- **NFR-06** Không cấp phát động trong đường thực thi tới hạn nếu chưa phân tích ảnh hưởng.

## 6.4. Định nghĩa sự kiện và phép đo deadline

Deadline của RT-01 chỉ có ý nghĩa khi **mốc bắt đầu sự kiện được định nghĩa cố định** và dùng nhất quán trong toàn bộ phép đo.

| **Mốc**                | **Định nghĩa**                                                                                                                                 | **Đo bằng**                |
|------------------------|------------------------------------------------------------------------------------------------------------------------------------------------|----------------------------|
| **t_A (sự kiện)**      | \[ĐỀ XUẤT\] thời điểm nhận được kết quả đo hợp lệ từ cảm biến (sườn cuối của xung ECHO / ngắt báo dữ liệu sẵn sàng), đặt GPIO A ngay trong ISR | GPIO A trên logic analyzer |
| **t_B (task bắt đầu)** | Thời điểm ObstacleTask bắt đầu xử lý mẫu đó                                                                                                    | GPIO B                     |
| **t_C (chấp hành)**    | Thời điểm lệnh PWM dừng được cập nhật                                                                                                          | GPIO C                     |

L_isr-task = t_B − t_A; L_sense-actuate = t_C − t_A

Thời gian đo của cảm biến (từ lúc phát đo đến lúc có kết quả, cộng khoảng chờ giữa hai lần đo) **không nằm trong** t_C − t_A. Vì vậy không thể kết luận “xe phản ứng trong 100 ms” chỉ bằng đo thời gian chạy hàm xử lý sau khi dữ liệu đã có. Báo cáo phải nêu riêng:

- L_sw = t_C − t_A (phần mềm, đo bằng GPIO marker).

- T_sensor: thời gian đo tối đa của một lần đo và chu kỳ giữa hai lần đo (từ datasheet và đo thực tế).

- **Độ trễ toàn chuỗi xấu nhất** ≈ T_sensor,chu kỳ + T_sensor,đo tối đa + L_sw,max (+ số mẫu lọc/debounce liên tiếp × chu kỳ đo, nếu có).

Nếu xung ECHO có thời gian đo lớn (vật ở xa) thì sự kiện “vượt ngưỡng” chỉ được phát hiện sau khi xung kết thúc; bảng ngân sách dưới đây dùng làm giả thuyết cần kiểm chứng.

| **Thành phần độ trễ**              | **Mục tiêu \[ĐỀ XUẤT\]**                        | **Cơ sở / cách kiểm chứng**                |
|------------------------------------|-------------------------------------------------|--------------------------------------------|
| Chờ lần đo kế tiếp + đo tối đa     | Chốt sau khi chọn cảm biến (tuần 5–6)           | Datasheet + đo thực tế                     |
| ISR → ObstacleTask (L_isr-task)    | ≤ 1 ms                                          | GPIO A → B                                 |
| Lọc + so ngưỡng + emergency_stop() | ≤ 5 ms (WCET + preemption)                      | WCET, RTA mục 8                            |
| Phần mềm A → C (L_sense-actuate)   | ≤ 50 ms (hard); mục tiêu thực tế thấp hơn nhiều | GPIO A → C; P99, max                       |
| Toàn chuỗi vật lý                  | ≤ 100 ms                                        | Tổng các thành phần; kiểm chứng trên bench |

## 6.5. Điều kiện dừng và ngưỡng khoảng cách

- Khoảng cách hợp lệ lớn hơn ngưỡng an toàn và không có lỗi khác: cho phép chạy.

- Khoảng cách nhỏ hơn hoặc bằng ngưỡng an toàn: dừng trước, sau đó mới đánh giá để né.

- Cảm biến timeout, dữ liệu sai hoặc quá cũ: không tiếp tục chạy bình thường (→ WARNING hoặc SAFE_STOP theo mục 7.5).

- Sau SAFE_STOP: chỉ chạy lại khi điều kiện phục hồi đã được kiểm tra và có thao tác reset/xác nhận phù hợp.

- Logic né vật cản không được vô hiệu hóa lệnh dừng khẩn cấp.

**Lọc dữ liệu \[ĐỀ XUẤT\]:** loại giá trị ngoài dải, lọc trung vị 3 mẫu, và yêu cầu N mẫu liên tiếp dưới ngưỡng để tránh dừng nhầm. Mỗi mẫu debounce thêm một chu kỳ đo vào độ trễ toàn chuỗi, nên N được chọn bằng đo (đánh đổi giữa dừng nhầm và độ trễ). Dùng hysteresis: ngưỡng dừng d_stop và ngưỡng cho phép chạy lại d_resume \> d_stop.

**Chọn ngưỡng:** d_stop ≥ v · T_chuỗi,xấu nhất + d_phanh(v) + d_dự phòng. Trong đó v là tốc độ xe, T_chuỗi,xấu nhất lấy từ mục 6.4 và d_phanh(v) (stopping distance) là khoảng dừng đo được ở nhiều tốc độ. Phải đo d_phanh ở ít nhất ba mức tốc độ rồi chọn ngưỡng tương ứng.

## 6.6. Mô hình trạng thái

| **Trạng thái** | **Ý nghĩa**                                                                    | **Điều kiện ra**                                                                          |
|----------------|--------------------------------------------------------------------------------|-------------------------------------------------------------------------------------------|
| **INIT**       | Khởi tạo phần cứng và kiểm tra cơ bản                                          | Thành công → READY; lỗi → FAULT                                                           |
| **READY**      | Sẵn sàng nhận lệnh                                                             | Nhận lệnh chạy → RUNNING                                                                  |
| **RUNNING**    | Điều khiển bình thường                                                         | Suy giảm → WARNING; vật cản hoặc lỗi nghiêm trọng → SAFE_STOP; lỗi không phục hồi → FAULT |
| **WARNING**    | Có suy giảm nhưng còn kiểm soát (giảm tốc, mất một số mẫu, queue overflow nhẹ) | Khôi phục → RUNNING; kéo dài hoặc nặng thêm → SAFE_STOP                                   |
| **SAFE_STOP**  | Đã ngắt lệnh động cơ                                                           | Reset có kiểm soát (điều kiện phục hồi đạt + xác nhận) → READY                            |
| **FAULT**      | Lỗi không thể tiếp tục                                                         | Can thiệp người vận hành                                                                  |

# 7. Thiết kế task, ISR, đồng bộ và trạng thái

Đây là phần cốt lõi của học phần. Tối thiểu năm task FreeRTOS và một ISR; bản đặc tả này đề xuất tám task để dễ phân tích, kiểm thử và mở rộng. Các task tuần hoàn quan trọng dùng vTaskDelayUntil().

## 7.1. Task Model Sheet

| **Task**         | **Loại**       | **T / MIAT**          | **C (WCET)**    | **D**  | **Ưu tiên**             | **Mức tới hạn** | **Tài nguyên chia sẻ / blocking**                 |
|------------------|----------------|-----------------------|-----------------|--------|-------------------------|-----------------|---------------------------------------------------|
| SafetyTask       | Periodic       | 5 ms                  | 0,30 ms \[MH\]  | 5 ms   | 8 (cao nhất)            | Hard            | Máy trạng thái, bộ đếm lỗi; B ≈ 0                 |
| EncoderTask      | Periodic       | 10 ms                 | 0,40 ms \[MH\]  | 10 ms  | 7                       | Hard/Firm       | Bộ đếm xung PCNT; B ≈ 0                           |
| MotorControlTask | Periodic       | 10 ms                 | 0,80 ms \[MH\]  | 10 ms  | 6                       | Hard            | Driver PWM (do emergency_stop() lock-free); B ≈ 0 |
| ObstacleTask     | Periodic + ISR | 20 ms (hoặc theo ISR) | 1,20 ms \[MH\]  | 20 ms  | 5                       | Hard            | Bus cảm biến nếu dùng I2C; B = 0,2 ms \[MH\]      |
| NavigationTask   | Periodic       | 50 ms                 | 1,00 ms \[MH\]  | 50 ms  | 4                       | Firm            | Trạng thái điều hướng; B = 0,2 ms \[MH\]          |
| CommandTask      | Sporadic       | MIAT 100 ms           | 0,50 ms \[MH\]  | 100 ms | 3                       | Firm            | Bảng lệnh; B = 0,2 ms \[MH\]                      |
| TelemetryTask    | Periodic       | 100 ms                | 0,50 ms \[MH\]  | 100 ms | 2                       | Soft            | Queue log (gửi không chặn); B ≈ 0                 |
| LoggerTask       | Aperiodic      | Nền                   | Không phân tích | Mềm    | 1 (thấp nhất trên idle) | Soft            | Bộ đệm vòng; không giữ mutex dùng chung           |

*\[MH\] = số liệu minh họa, phải thay bằng WCET đo được (mục 8.5). Số ưu tiên là giá trị ví dụ (FreeRTOS: số lớn = ưu tiên cao).*

### Giải trình chu kỳ, deadline và ưu tiên so với task model tham chiếu

- SafetyTask 5 ms (tham chiếu 5–10 ms) để phát hiện quá hạn nhanh; **yêu cầu tick 1 kHz** (mục 4.2).

- ObstacleTask D = 20 ms (chặt hơn mức tham chiếu 50 ms) vì nằm trực tiếp trên chuỗi RT-01. NavigationTask 50 ms/100 ms tham chiếu → chọn D = 50 ms theo chu kỳ.

- TelemetryTask T = D = 100 ms (tham chiếu T 100–500 ms, D 500 ms): chọn cận chặt để dữ liệu giám sát cập nhật nhanh; có thể nới nếu cần giảm tải.

- Ưu tiên theo Deadline Monotonic (D ngắn → ưu tiên cao). EncoderTask đặt cao hơn MotorControlTask vì MotorControlTask dùng tốc độ bánh vừa đo (phụ thuộc dữ liệu), cùng T = D = 10 ms; CommandTask cao hơn TelemetryTask khi cùng D = 100 ms vì là task phản ứng sự kiện.

- Ưu tiên cuối cùng phải dựa trên WCET, blocking time và phân tích định thời, không dựa vào bảng này.

|                                                                                                                                                                                                                                                                          |
|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Lưu ý:** Bản v1.0 liệt kê sensor_task.c trong cây thư mục nhưng không có task cảm biến trong bảng task, và CommandTask/LoggerTask không có trong ví dụ phân tích. Bản này gom việc thu nhận cảm biến vào driver + ISR + ObstacleTask và đưa đủ các task vào phân tích. |

## 7.2. ISR

| **ISR**          | **Nguồn**                                     | **Việc được làm trong ISR**                                            | **Đánh thức / thông báo**                                                      |
|------------------|-----------------------------------------------|------------------------------------------------------------------------|--------------------------------------------------------------------------------|
| ISR-1            | Sườn ECHO (hoặc ngắt data-ready) của cảm biến | Ghi timestamp µs, độ rộng xung, đặt GPIO A, tăng seq                   | xTaskNotifyFromISR / vTaskNotifyGiveFromISR → ObstacleTask; portYIELD_FROM_ISR |
| ISR-2 (tùy chọn) | Xung encoder                                  | Chỉ tăng bộ đếm; ưu tiên dùng PCNT phần cứng để không cần ISR mỗi xung | Không                                                                          |

Quy tắc: ISR đặt trong IRAM khi cần; không printf, không cấp phát bộ nhớ, không chờ; dùng đúng phiên bản FromISR của API; xử lý dài thuộc về task.

## 7.3. Cơ chế đồng bộ và quyết định thiết kế

| **Cơ chế**                               | **Dùng cho**                                                     | **Chính sách / lý do**                                                                                |
|------------------------------------------|------------------------------------------------------------------|-------------------------------------------------------------------------------------------------------|
| Task notification (từ ISR)               | ISR-1 → ObstacleTask                                             | Nhẹ, độ trễ thấp; chờ có timeout để phát hiện mất dữ liệu                                             |
| Queue mẫu cảm biến (độ dài nhỏ, ví dụ 4) | Truyền sample_t; ObstacleTask → NavigationTask, Telemetry        | Gửi không chặn; nếu đầy: tăng bộ đếm overflow, đánh dấu lỗi; overflow kéo dài → WARNING rồi SAFE_STOP |
| Mailbox lệnh (xQueueOverwrite, độ dài 1) | Navigation/Command → MotorControlTask                            | Latest-wins: lệnh chạy luôn mới nhất, không tích lũy trễ                                              |
| Event group                              | Cờ trạng thái an toàn (SAFE_STOP/LATCHED), cờ lỗi                | MotorControlTask đọc không chặn mỗi chu kỳ                                                            |
| Mutex (priority inheritance)             | Chỉ cho tài nguyên thật sự chung: bus I2C/SPI, cấu trúc cấu hình | Critical section ngắn; có timeout; phân tích B ở mục 8                                                |
| Software timer / esp_timer               | Timeout cảm biến, đếm tuổi mẫu                                   | Callback chỉ đặt cờ                                                                                   |

**Quyết định thiết kế DD-02 — nhánh dừng nhanh \[ĐỀ XUẤT, cần kiểm chứng bằng đo\]:** hàm motor_driver_emergency_stop() không chặn, không dùng mutex, đặt cờ stop_latched (nguyên tử) và ghi duty = 0. ObstacleTask (khi vượt ngưỡng) và SafetyTask (khi có lỗi) được gọi hàm này. MotorControlTask không được xóa cờ latch; chỉ máy trạng thái của SafetyTask xóa sau khi reset có kiểm soát. Nhóm đo hai phương án — (a) dừng trực tiếp từ ObstacleTask, (b) báo SafetyTask rồi SafetyTask dừng — và chọn theo P99/max của L_sense-actuate.

Không dùng mutex để “cấp quyền truyền dữ liệu”. Dùng mutex khi nhiều task thực sự chung một tài nguyên và cần priority inheritance; so sánh với binary semaphore ở thí nghiệm mục 8.4.

## 7.4. Quy tắc lập trình

- Periodic task dùng vTaskDelayUntil, không dùng delay tương đối.

- ISR chỉ ghi timestamp, cập nhật cờ hoặc thông báo task; không xử lý dài.

- Dùng mutex cho tài nguyên cần priority inheritance.

- Không cấp phát động trong đường thực thi tới hạn nếu chưa phân tích ảnh hưởng.

- Giảm hoặc tắt logging khi đo chính thức; ghi log vào bộ đệm vòng trong RAM rồi đẩy ra ở độ ưu tiên thấp.

- Mọi thao tác chờ (queue, mutex, notification) phải có timeout; xử lý rõ nhánh hết thời gian.

- Nếu có ghi flash/SPIFFS khi chạy, ISR và mã tới hạn phải an toàn với việc tạm vô hiệu cache (đặt trong IRAM) hoặc chuyển dữ liệu ra qua cổng nối tiếp.

## 7.5. Chuyển trạng thái chi tiết

| **Từ**            | **Sự kiện / điều kiện**                                              | **Đến**   | **Hành động**                                            |
|-------------------|----------------------------------------------------------------------|-----------|----------------------------------------------------------|
| INIT              | Tự kiểm tra đạt                                                      | READY     | Bật heartbeat, báo trạng thái                            |
| INIT              | Tự kiểm tra lỗi                                                      | FAULT     | Giữ STBY thấp, PWM = 0                                   |
| READY             | CommandTask: lệnh chạy hợp lệ                                        | RUNNING   | Cho phép MotorControlTask xuất PWM                       |
| RUNNING           | Khoảng cách ≤ d_stop (N mẫu hợp lệ)                                  | SAFE_STOP | emergency_stop(); sau khi dừng mới cho NavigationTask né |
| RUNNING           | Mất 1–2 mẫu, queue overflow nhẹ, deadline miss task firm             | WARNING   | Giảm tốc; tăng bộ đếm lỗi                                |
| RUNNING / WARNING | Cảm biến timeout (RT-04), heartbeat quá hạn, deadline miss task hard | SAFE_STOP | emergency_stop(); ghi nguyên nhân                        |
| WARNING           | Lỗi hết, đủ mẫu hợp lệ liên tiếp                                     | RUNNING   | Khôi phục tốc độ                                         |
| SAFE_STOP         | Điều kiện phục hồi đạt + lệnh reset                                  | READY     | Xóa latch bởi SafetyTask                                 |
| Bất kỳ            | Lỗi không phục hồi (ví dụ lỗi phần cứng lặp lại)                     | FAULT     | Chờ người vận hành                                       |

## 7.6. Giám sát an toàn của SafetyTask

- **Heartbeat:** mỗi task cập nhật dấu thời gian; nếu tuổi dấu thời gian \> k × T (k \[TBD\], ví dụ 2–3) thì coi là quá hạn.

- **Tuổi và độ hợp lệ mẫu cảm biến:** quá cũ hoặc ngoài dải → không dùng.

- **Deadline miss:** mỗi job so finish với deadline; đếm theo task.

- **Queue overflow, stack watermark, task watchdog** như mục 4.2.

- **Plausibility encoder:** có duty PWM mà không có xung (kẹt/đứt dây) → lỗi.

- **Mặc định an toàn phần cứng:** STBY và PWM kéo thấp, công tắc ngắt nguồn; reset hoặc treo MCU vẫn làm động cơ dừng.

# 8. Phân tích khả thi lập lịch (Schedulability Analysis)

Phần này chứng minh sản phẩm là hệ thống thời gian thực chứ không chỉ là xe robot chạy được. Số liệu trong bảng dưới là **\[MH\]**, không phải số đo trên ESP32-S3; sau khi đo WCET, nhóm tính lại toàn bộ.

## 8.1. Mô hình tham số

Mỗi task cần: T hoặc MIAT, C (WCET), D, P (ưu tiên), B (blocking), tài nguyên chia sẻ, mức tới hạn. WCET thực nghiệm phải ghi số lần đo, tải nền, cấu hình compiler và hệ số dự phòng.

## 8.2. CPU utilization

U = Σ (C_i / T_i), i = 1..n

Với bảng minh họa 7 task tuần hoàn/sporadic (không tính LoggerTask):

U = 0,30/5 + 0,40/10 + 0,80/10 + 1,20/20 + 1,00/50 + 0,50/100 + 0,50/100 = 0,06 + 0,04 + 0,08 + 0,06 + 0,02 + 0,005 + 0,005 = **0,270 (27,0 %)**

Điều kiện đủ của Rate Monotonic (Liu–Layland) với n = 7: U ≤ n(2^(1/n) − 1) ≈ **0,7286**. Vì 0,270 \< 0,7286 nên thỏa điều kiện đủ **trong mô hình lý tưởng** (D = T, preemptive, không blocking, bỏ qua ISR và overhead). Nếu không thỏa thì chưa thể kết luận không khả thi: điều kiện đủ không phải điều kiện cần, và phải dùng response-time analysis.

Ngược lại, U thấp **không đủ** để kết luận đạt: vẫn phải kiểm tra blocking, ISR, tick, overhead chuyển ngữ cảnh và các task khác.

## 8.3. Response-time analysis

Với fixed-priority preemptive:

R_i = C_i + B_i + Σ\_{j ∈ hp(i)} ⌈ R_i / T_j ⌉ · C_j

Lặp R^(0) = C_i + B_i, R^(k+1) = C_i + B_i + Σ ⌈R^(k)/T_j⌉·C_j cho đến khi hội tụ (R^(k+1) = R^(k)) hoặc vượt D_i. Nếu R_i ≤ D_i thì task đạt theo mô hình và giả định đang dùng.

| **Task (ưu tiên giảm dần)** | **C (ms)** | **T (ms)** | **D (ms)** | **B (ms)** | **R (ms)** | **D − R** | **Kết quả** |
|-----------------------------|------------|------------|------------|------------|------------|-----------|-------------|
| SafetyTask                  | 0,30       | 5          | 5          | 0          | 0,30       | 4,70      | Đạt         |
| EncoderTask                 | 0,40       | 10         | 10         | 0          | 0,70       | 9,30      | Đạt         |
| MotorControlTask            | 0,80       | 10         | 10         | 0          | 1,50       | 8,50      | Đạt         |
| ObstacleTask                | 1,20       | 20         | 20         | 0,2        | 2,90       | 17,10     | Đạt         |
| NavigationTask              | 1,00       | 50         | 50         | 0,2        | 3,90       | 46,10     | Đạt         |
| CommandTask                 | 0,50       | 100        | 100        | 0,2        | 4,40       | 95,60     | Đạt         |
| TelemetryTask               | 0,50       | 100        | 100        | 0          | 4,70       | 95,30     | Đạt         |

*Số liệu \[MH\]; kết quả tính bằng script lặp. Ví dụ ObstacleTask: R⁰ = 1,2 + 0,2 = 1,4; R¹ = 1,4 + ⌈1,4/5⌉·0,3 + ⌈1,4/10⌉·0,4 + ⌈1,4/10⌉·0,8 = 2,9; R² = 2,9 (⌈2,9/5⌉ = ⌈2,9/10⌉ = 1) → hội tụ.*

Phải bổ sung vào phân tích thật: ngắt tick 1 kHz, ISR-1 (như một nguồn nhiễu có chu kỳ/MIAT cực tiểu), overhead chuyển ngữ cảnh, và blocking thực của các critical section. Hệ số dự phòng cho WCET do nhóm công bố trước khi đo.

|                                                                                                                                                                                                       |
|-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Lưu ý:** Ví dụ v1.0 chỉ có 5 task, chưa có ngưỡng Liu–Layland, chưa có bảng response time, và dùng Motor \> Encoder mà không giải trình. Bản này đủ cả bảy task, có bảng R_i và giải trình ưu tiên. |

## 8.4. Thí nghiệm priority inversion (mục 8.5 hướng dẫn)

- Tạo ba task ưu tiên cao (H), trung bình (M) và thấp (L) dùng chung một tài nguyên (ví dụ bộ đệm hoặc bus mô phỏng); H và L dùng tài nguyên, M chạy tải CPU không dùng tài nguyên.

- So sánh ba cấu hình: (1) cấu hình không đúng (không bảo vệ hoặc chiếm tài nguyên bằng vòng chờ); (2) binary semaphore; (3) mutex có priority inheritance.

- Đo: blocking time thực tế của H, response time và jitter của H, số deadline miss; kết hợp GPIO marker để vẽ timeline.

- Kết quả mong đợi: ở (2) H bị chặn kéo dài bởi M (inversion không giới hạn); ở (3) blocking của H bị chặn trên bởi critical section của L. Ghi rõ số lần chạy, tải, commit.

- Dùng số blocking đo được để cập nhật B_i trong mục 8.3.

## 8.5. Phương pháp đo WCET

- Đo bằng bộ đếm chu kỳ CPU hoặc timestamp µs trước/sau thân job; cross-check bằng GPIO marker và logic analyzer.

- Mỗi task đo ít nhất \[ĐỀ XUẤT\] 10.000 job ở từng mức tải nền; ghi số lần đo, tải nền, mức tối ưu compiler, tần số CPU.

- WCET dùng cho phân tích = giá trị lớn nhất quan sát × hệ số dự phòng do nhóm công bố trước (ví dụ ≥ 1,25 \[ĐỀ XUẤT\]); nêu rõ đây là WCET thực nghiệm, không phải cận trên chứng minh được.

- Dữ liệu ghi theo Phụ lục A.4.

## 8.6. Chính sách quá tải

Công bố trước chức năng nào bị giảm tần suất hoặc loại bỏ khi tải CPU tăng:

| **Thứ tự giảm tải** | **Chức năng**                     | **Hành động**                                                   |
|---------------------|-----------------------------------|-----------------------------------------------------------------|
| 1                   | LoggerTask                        | Tạm dừng ghi, giữ bộ đệm; đếm số mẫu bị bỏ                      |
| 2                   | TelemetryTask                     | Kéo dài chu kỳ                                                  |
| 3                   | NavigationTask                    | Giảm tần suất / dừng né, giữ xe đứng yên                        |
| 4                   | Không bao giờ giảm                | SafetyTask, ObstacleTask, MotorControlTask, nhánh dừng khẩn cấp |
| 5                   | Deadline miss kéo dài ở task hard | SAFE_STOP                                                       |

# 9. Giao thức kiểm thử và đo lường

## 9.1. Điều kiện thống nhất

- Công bố mặt sàn, tải xe, tốc độ, khoảng cách, điện áp pin và trạng thái pin.

- Khóa phiên bản firmware (commit hash), ESP-IDF, compiler flags và tần số CPU.

- Chờ hệ thống ổn định tối thiểu 10 giây trước khi ghi dữ liệu; dữ liệu warm-up được đánh dấu hoặc tách riêng.

- Giữ cùng board, cáp, cấu hình và workload trong một loạt thử nghiệm.

## 9.2. Quy trình đo

- Bước 1 — Chọn commit và cấu hình cần kiểm thử.

- Bước 2 — Xác nhận clock source, đơn vị microsecond và GPIO marker.

- Bước 3 — Chạy mỗi cấu hình tối thiểu 60 giây.

- Bước 4 — Lặp ít nhất 5 lần.

- Bước 5 — Lưu dữ liệu thô, log lỗi và ảnh bố trí thử nghiệm.

- Bước 6 — Chạy script kiểm tra tính hợp lệ và sinh thống kê.

- Bước 7 — Đối chiếu kết quả với deadline và giả thuyết.

## 9.3. Chỉ số bắt buộc

| **Nhóm**       | **Đại lượng**                                               | **Cách đo trong Nhóm 1**                         |
|----------------|-------------------------------------------------------------|--------------------------------------------------|
| **Thời gian**  | Period, WCET, response time, latency, jitter, blocking time | Timestamp, GPIO marker A/B/C, thí nghiệm mục 8.4 |
| **Tải**        | CPU utilization, queue depth, queue overflow                | Run-time stats; bộ đếm trong queue               |
| **Deadline**   | Số job, deadline miss, deadline-miss ratio                  | So finish với deadline từng job                  |
| **Điều khiển** | Stopping distance (khi phù hợp), sai số tốc độ              | Đo khoảng dừng ở ≥ 3 tốc độ                      |
| **Độ tin cậy** | Số fault phát hiện, thời gian phát hiện, số lần safe stop   | Fault-Injection Record                           |

## 9.4. Chế độ đo trên bàn (bench) và trên xe

Để có đủ mẫu cho P95/P99, một lần chạy 60 s phải chứa nhiều sự kiện dừng. Xe chạy thật chỉ cho vài sự kiện mỗi lần, nên:

- **Bench / sensor-simulation mode \[ĐỀ XUẤT\]:** bánh kê cao, tín hiệu cảm biến được mô phỏng bằng chân GPIO điều khiển (hoặc cơ cấu đưa vật cản lặp lại) phát sự kiện đều, khoảng 5 sự kiện/s (≈ 300 sự kiện/60 s) cho các phép đo latency thống kê.

- **Chế độ xe chạy thật:** dùng để đo stopping distance, tương tác với ma sát, tốc độ thật; số sự kiện ít, báo cáo kèm số mẫu.

Mọi biểu đồ ghi rõ chế độ đo và số mẫu.

## 9.5. GPIO marker và timeline

- **GPIO A — Event:** t_A theo định nghĩa mục 6.4 (đặt trong ISR-1).

- **GPIO B — Task start:** ObstacleTask bắt đầu xử lý mẫu từ chính ISR đó.

- **GPIO C — Actuate:** lệnh PWM dừng được cập nhật.

L_isr-task = t_B − t_A; L_sense-actuate = t_C − t_A. Để đo riêng L_isr-task phải đánh dấu đúng ngắt và thời điểm task được đánh thức từ chính sự kiện đó. GPIO marker và logic analyzer được ưu tiên cho đoạn thời gian ngắn; **không chỉ dựa vào UART log**. Nộp ảnh bố trí đo và ảnh chụp timeline.

## 9.6. Dữ liệu và thống kê

Định dạng CSV cơ sở (các cột này đứng đầu, theo hướng dẫn):

*run_id,timestamp_us,task,event,release_us,start_us,finish_us,deadline_us,miss*

*01,1250000,control,finish,1240000,1240035,1248200,1250000,0*

Các cột bổ sung có thể thêm phía sau: config_id, speed_level, distance_mm, load_pct, battery_mv, fault_id, mode (bench/xe), warmup (0/1).

- Báo cáo minimum, mean, median, P95, P99, maximum và standard deviation.

- Không loại outlier nếu không có quy tắc công bố trước.

- Dữ liệu thô chỉ bổ sung, không sửa tay; bảng và biểu đồ sinh lại bằng script trong analysis/.

- Script kiểm tra tính hợp lệ: thời gian đơn điệu, finish ≥ start ≥ release, miss khớp với deadline, số mẫu đủ.

## 9.7. Ma trận thử nghiệm \[ĐỀ XUẤT\]

| **Yếu tố**                      | **Mức**                                                             | **Ghi chú**                     |
|---------------------------------|---------------------------------------------------------------------|---------------------------------|
| **Tốc độ**                      | 3 mức (thấp, trung bình, cao) — quy ra m/s bằng encoder             | Giới hạn bởi PWM max an toàn    |
| **Khoảng cách vật cản ban đầu** | 3 mức (gần, trung bình, xa trong tầm đo)                            | Chọn theo d_stop                |
| **Tải nền CPU**                 | 3 mức (0 %, trung bình, cao ≈ 90 %) tăng bằng task tải có kiểm soát | Đo response time, jitter, miss  |
| **Hướng tiếp xúc / bề mặt vật** | Vuông góc, lệch ~30°, vật nhỏ                                       | Chạy bổ sung, không nhân đầy đủ |
| **Số lần lặp**                  | ≥ 5 lần × 60 s mỗi cấu hình, +10 s warm-up                          | Theo giao thức                  |

Ma trận đầy đủ 3 × 3 × 3 = 27 cấu hình × 5 lần = 135 lần chạy × 70 s ≈ 9 450 s ≈ 2 giờ 37 phút thời gian chạy thuần, chưa tính thay pin và thiết lập; cần lên lịch ngay từ tuần 12.

# 10. Stress test và fault injection

Sản phẩm chỉ chạy đúng trong điều kiện bình thường là chưa đủ: nhóm phải chủ động gây lỗi, kiểm tra phản ứng và ghi vào Fault-Injection Record (Phụ lục A.3).

| **Mã** | **Thử nghiệm**                   | **Cách thực hiện**                        | **Kết quả mong đợi**                                            | **Số liệu thu**                    |
|--------|----------------------------------|-------------------------------------------|-----------------------------------------------------------------|------------------------------------|
| FI-01  | Vật cản ở nhiều khoảng và tốc độ | Theo ma trận 9.7                          | Phản ứng đúng, đo được latency                                  | L_sense-actuate, stopping distance |
| FI-02  | Mất tín hiệu cảm biến            | Ngắt dây/giữ chân ECHO để phép đo timeout | Phát hiện dữ liệu không hợp lệ, chuyển SAFE_STOP (RT-04)        | Thời gian phát hiện, số safe stop  |
| FI-03  | Dữ liệu sai hoặc quá cũ          | Đưa giá trị ngoài dải / trì hoãn mẫu      | Mẫu bị loại, WARNING hoặc SAFE_STOP                             | Số mẫu loại                        |
| FI-04  | Queue overflow                   | Gửi dữ liệu nhanh hơn khả năng xử lý      | Có bộ đếm lỗi, chính sách xử lý, về trạng thái an toàn khi cần  | Queue depth, overflow count        |
| FI-05  | Task vượt WCET / treo            | Chèn trễ nhân tạo trong ObstacleTask      | SafetyTask phát hiện heartbeat quá hạn, dừng xe                 | Thời gian phát hiện                |
| FI-06  | CPU overload                     | Tăng tải nền có kiểm soát theo mức        | Đo response time, jitter, deadline miss; áp dụng chính sách 8.6 | R, jitter, miss ratio              |
| FI-07  | Priority inversion               | Thí nghiệm mục 8.4                        | Blocking ở mutex PI bị chặn trên                                | Blocking time                      |
| FI-08  | Mất encoder                      | Ngắt dây encoder khi có PWM               | Plausibility fail → lỗi                                         | Thời gian phát hiện                |

|                                                                                                                                                                                                                 |
|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Lưu ý:** Không gây lỗi khi xe chạy tự do trong môi trường nguy hiểm. Thử nghiệm quá tải phần mềm thực hiện khi bánh xe được kê cao hoặc xe được giữ cố định trong vùng an toàn, có người sẵn sàng ngắt nguồn. |

# 11. Kế hoạch 16 tuần, mốc nghiệm thu và phân công

Nếu đã qua một mốc, dùng bảng này như checklist phần còn thiếu thay vì làm lại từ đầu; cột “Trạng thái” do nhóm cập nhật hằng tuần.

## 11.1. Nửa kỳ đầu (tuần 1–8)

| **Tuần** | **Nội dung**                             | **Sản phẩm trung gian**               | **Điểm kiểm soát** | **Trạng thái** |
|----------|------------------------------------------|---------------------------------------|--------------------|----------------|
| 1        | Giới thiệu dự án; chia 3 nhóm            | Danh sách nhóm và nhánh dự án         | Vai trò rõ ràng    | ☐              |
| 2        | Khảo sát vấn đề và yêu cầu               | Project Charter (M1)                  | Phạm vi khả thi    | ☐              |
| 3        | Use case; yêu cầu chức năng và thời gian | SRS rút gọn                           | Yêu cầu đo được    | ☐              |
| 4        | Kiến trúc; phân rã task                  | Architecture v1                       | Đường dữ liệu rõ   | ☐              |
| 5        | Task model; tài nguyên chia sẻ           | Task Specification                    | Đủ period, WCET, D | ☐              |
| 6        | RMS/DM và response-time analysis         | Schedulability Report                 | Có giả định        | ☐              |
| 7        | Cài đặt và nghiệm thu baseline           | Baseline Acceptance (M2)              | Build lại máy khác | ☐              |
| 8        | Báo cáo thiết kế giữa kỳ                 | Prototype cơ bản; Midterm Review (M3) | Midterm Review     | ☐              |

## 11.2. Nửa kỳ sau (tuần 9–16)

| **Tuần**                                                                                                                                                                                                                                                                                                           | **Nội dung**                        | **Sản phẩm trung gian**            | **Điểm kiểm soát**   | **Trạng thái** |
|--------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|-------------------------------------|------------------------------------|----------------------|----------------|
| 9                                                                                                                                                                                                                                                                                                                  | Tích hợp cảm biến, encoder, động cơ | Prototype v1                       | I/O ổn định          | ☐              |
| 10                                                                                                                                                                                                                                                                                                                 | Hoàn thiện điều khiển               | Prototype v2                       | Vòng điều khiển chạy | ☐              |
| 11                                                                                                                                                                                                                                                                                                                 | Đồng bộ và priority inversion       | Trace đồng bộ                      | Blocking được đo     | ☐              |
| 12                                                                                                                                                                                                                                                                                                                 | Đo latency và jitter                | Dataset 1; Integration Review (M4) | GPIO marker hợp lệ   | ☐              |
| 13                                                                                                                                                                                                                                                                                                                 | Stress test và fault injection      | Dataset 2                          | Có safe stop         | ☐              |
| 14                                                                                                                                                                                                                                                                                                                 | Hoàn thiện chức năng nhánh dự án    | Release Candidate                  | Feature freeze       | ☐              |
| 15                                                                                                                                                                                                                                                                                                                 | Đo chính thức; hoàn thiện báo cáo   | Final Dataset                      | Tái lập được         | ☐              |
| 16                                                                                                                                                                                                                                                                                                                 | Demo, phản biện và nghiệm thu       | Final Release (M5)                 | Bảo vệ cá nhân       | ☐              |
| **Lưu ý:** Bản v1.0 gộp mốc thành các khối “tuần 7–8, 9–10, 11–12…” và đặt “đo chính thức” cùng báo cáo/demo ở tuần 15–16, không khớp bảng tuần của hướng dẫn (ví dụ priority inversion phải xong ở tuần 11, đo latency ở tuần 12, stress/fault ở tuần 13, feature freeze ở tuần 14). Bản này theo đúng bảng tuần. |                                     |                                    |                      |                |

## 11.3. Các mốc nghiệm thu

| **Mốc**                  | **Thời điểm** | **Hồ sơ**                             | **Điều kiện qua**         |
|--------------------------|---------------|---------------------------------------|---------------------------|
| M1 Project Charter       | Tuần 2        | Vấn đề, phạm vi, vai trò, rủi ro      | Đủ rõ để lập yêu cầu      |
| M2 Baseline Acceptance   | Tuần 7        | Build, flash, task, CSV, tái lập      | Tất cả thành viên ký      |
| M3 Midterm Design Review | Tuần 8        | SRS, kiến trúc, task model, phân tích | Prototype cơ bản chạy     |
| M4 Integration Review    | Tuần 12       | Tích hợp và dữ liệu ban đầu           | Đo được chỉ số chính      |
| M5 Final Acceptance      | Tuần 16       | Xe, repository, dataset, báo cáo      | Đạt chức năng và deadline |

### Quy tắc nghiệm thu

- Nghiệm thu gắn với commit hash cụ thể.

- Giảng viên có thể yêu cầu chạy lại, đổi tham số hoặc kiểm tra mã nguồn tại chỗ.

- Mỗi thành viên trả lời ít nhất một câu hỏi ngoài phần mình phụ trách.

- Minh chứng không tái lập được có thể bị loại khỏi đánh giá.

### Quy tắc quản lý tiến độ

- Mỗi tuần cập nhật issue/task board và liên kết commit với nhiệm vụ.

- Thay đổi yêu cầu hoặc phần cứng ghi vào decision log (Phụ lục A.5).

- Trễ mốc phải kèm kế hoạch khôi phục; không dồn tích hợp tới tuần 15.

- Từ tuần 14 chỉ sửa lỗi và hoàn thiện đo kiểm, trừ thay đổi được giảng viên duyệt.

## 11.4. Phân công vai trò

Vai trò ban đầu của ba thành viên (luân phiên theo giai đoạn); cả ba phải hiểu toàn bộ hệ thống và có commit kỹ thuật độc lập.

| **Vai trò ban đầu**                           | **Trách nhiệm chính (Nhóm 1)**                                                                                                                       |
|-----------------------------------------------|------------------------------------------------------------------------------------------------------------------------------------------------------|
| **Thành viên 1 — System and RTOS Lead**       | Khởi tạo ESP-IDF, FreeRTOS, kiến trúc phần mềm; thiết kế task, queue, mutex, state machine; phân tích utilization, response time và lịch             |
| **Thành viên 2 — Control and Hardware Lead**  | Đấu nối ESP32-S3, cảm biến, encoder, nguồn, driver động cơ; PWM, đọc cảm biến, điều khiển tránh vật cản; thiết kế và kiểm tra dừng an toàn phần cứng |
| **Thành viên 3 — Test and Verification Lead** | Giao thức đo, GPIO marker; thu CSV, script Python, biểu đồ; fault injection và phân tích latency                                                     |

Tên thành viên, mã sinh viên và tài khoản Git điền vào phiếu đăng ký nhóm (mục 2.3 hướng dẫn): \[TBD — điền tên\].

# 12. Sản phẩm phải nộp và cấu trúc repository

## 12.1. Sản phẩm cấp nhóm

- Xe robot hoàn chỉnh và bộ phần cứng sử dụng trong nghiệm thu.

- Repository với lịch sử commit, tag phát hành và README.

- BASELINE.md và sdkconfig.defaults.

- Project Charter, SRS rút gọn và kiến trúc.

- Task model, phân tích schedulability và response time.

- Test Protocol và Fault-Injection Record.

- Dữ liệu raw/processed, script phân tích và toàn bộ biểu đồ.

- Báo cáo kỹ thuật cuối kỳ, slide và video demo 5–8 phút.

## 12.2. Sản phẩm cá nhân

- Nhật ký công việc và danh sách issue đã xử lý.

- Danh sách commit hoặc pull request có mô tả.

- Phần mã nguồn hoặc thí nghiệm chịu trách nhiệm chính.

- Bản tự đánh giá đóng góp và phiếu đánh giá chéo.

- Khả năng giải thích kiến trúc, task model, mã nguồn và dữ liệu.

## 12.3. Cấu trúc repository

Tên repository: **ET6210-RTC-group-01** (riêng tư).

ET6210-RTC-group-01/

├── README.md

├── BASELINE.md

├── CMakeLists.txt

├── sdkconfig.defaults

├── main/

│ ├── CMakeLists.txt

│ ├── app_main.c

│ ├── app_config.h

│ ├── state_machine.c

│ ├── safety_task.c

│ ├── obstacle_task.c (gồm xử lý ISR-1 qua distance_sensor)

│ ├── navigation_task.c

│ ├── motor_control.c

│ ├── encoder_task.c

│ ├── command_task.c

│ ├── telemetry_task.c

│ └── logger_task.c

├── components/

│ ├── distance_sensor/

│ ├── motor_driver/

│ ├── encoder/

│ └── realtime_monitor/

├── test/

├── docs/

│ ├── project-charter.md

│ ├── requirements.md

│ ├── architecture.md

│ ├── task-model.md

│ └── test-protocol.md

├── data/raw/

├── data/processed/

├── analysis/

├── figures/

├── reports/

└── individual/

├── student-01/

├── student-02/

└── student-03/

### Quy tắc repository

- Không commit thư mục build, file tạm hoặc bí mật (có .gitignore).

- Dữ liệu raw chỉ bổ sung, không sửa tay.

- Tag tối thiểu: **baseline-accepted** (M2), **midterm-review** (M3), **final-release** (M5).

- Commit message nêu rõ hành động và phạm vi (ví dụ “obstacle: thêm debounce 3 mẫu”); tránh nội dung chung chung như “update”, “fix”.

- Commit theo cá nhân; mỗi thành viên có commit kỹ thuật độc lập và liên kết issue.

# 13. Đánh giá, rubric và liêm chính học thuật

## 13.1. Cách tính điểm

Điểm tổng kết bài tập lớn kết hợp 70 % kết quả nhóm và 30 % kết quả cá nhân.

| **Điểm nhóm (70 %)**                 | **Tỷ trọng toàn bài** | **Điểm cá nhân (30 %)**         | **Tỷ trọng toàn bài** |
|--------------------------------------|-----------------------|---------------------------------|-----------------------|
| Yêu cầu và kiến trúc                 | 10 %                  | Commit và sản phẩm kỹ thuật     | 10 %                  |
| Task model và phân tích lập lịch     | 15 %                  | Nhật ký và nhiệm vụ được giao   | 5 %                   |
| Chức năng Robo Car                   | 15 %                  | Hiểu biết mã nguồn và kiến trúc | 5 %                   |
| Thiết kế và triển khai FreeRTOS      | 10 %                  | Trình bày và trả lời cá nhân    | 5 %                   |
| Đo kiểm, dữ liệu và khả năng tái lập | 15 %                  | Đánh giá chéo có kiểm chứng     | 5 %                   |
| Báo cáo, demo và phản biện nhóm      | 5 %                   |                                 |                       |

### Điều kiện khống chế

- Không có FreeRTOS đúng bản chất hoặc không có task model: không đạt phần cốt lõi.

- Không có dữ liệu thô hoặc script tái lập: không đạt phần đo kiểm.

- Không có safe stop: không đạt yêu cầu an toàn.

- Mã nguồn không giải thích được hoặc sao chép không khai báo: xử lý theo quy định liêm chính học thuật.

## 13.2. Rubric và mục tiêu của nhóm

| **Tiêu chí**            | **Mức 4 (xuất sắc) — mục tiêu nhóm**                 | **Mức 2 (tối thiểu)**            | **Tài liệu liên quan** |
|-------------------------|------------------------------------------------------|----------------------------------|------------------------|
| Yêu cầu và kiến trúc    | Yêu cầu đo được; kiến trúc nhất quán                 | Có kiến trúc nhưng yêu cầu mơ hồ | Mục 5, 6               |
| Task model và phân tích | Đủ tham số; phân tích đúng; đối chiếu với dữ liệu đo | Thiếu blocking hoặc giả định     | Mục 7, 8               |
| FreeRTOS                | Cấu trúc task rõ; đồng bộ đúng                       | Dùng RTOS nhưng còn blocking sai | Mục 7                  |
| Chức năng và an toàn    | Đầy đủ; safe stop tin cậy                            | Hoạt động không ổn định          | Mục 6, 10              |
| Đo kiểm và tái lập      | Dữ liệu sạch; phép đo tốt; tái lập                   | Dữ liệu hoặc giao thức yếu       | Mục 9                  |
| Báo cáo và phản biện    | Lập luận dựa trên bằng chứng                         | Mô tả nhiều, phân tích ít        | Mục 15                 |

Mức 3: đạt tốt; mức 1: không đạt. Giảng viên quy đổi mức sang điểm thành phần và công bố trước kỳ nghiệm thu cuối.

## 13.3. Liêm chính học thuật và sử dụng AI

- Được dùng công cụ AI để tham khảo, giải thích, sinh khung hoặc hỗ trợ gỡ lỗi.

- **Phải khai báo** công cụ, prompt hoặc phạm vi sử dụng đáng kể trong báo cáo (mục “Khai báo sử dụng AI” trong reports/).

- Không nộp mã nguồn mà thành viên không hiểu và không kiểm thử.

- Không sao chép repository, dữ liệu hoặc báo cáo của nhóm khác; mã, hình, thư viện bên ngoài phải ghi nguồn và tuân thủ giấy phép.

- Không tạo, sửa hoặc loại dữ liệu để làm đẹp kết quả nếu không có quy trình và giải trình.

- Khi được yêu cầu, sinh viên phải chạy lại mã, thay đổi tham số và giải thích tác động; không thực hiện được là bằng chứng rằng đóng góp hoặc hiểu biết chưa được xác nhận.

# 14. Quản lý rủi ro và an toàn

| **Rủi ro**                                             | **Biện pháp kiểm soát**                                                                                     |
|--------------------------------------------------------|-------------------------------------------------------------------------------------------------------------|
| **Sai dây hoặc quá áp GPIO**                           | Kiểm tra sơ đồ; ngắt nguồn trước khi đấu lại; không đưa 5 V trực tiếp vào GPIO 3,3 V (chuyển mức chân ECHO) |
| **Sụt áp và nhiễu động cơ**                            | Nguồn đủ dòng; tách nguồn logic khi cần; tụ lọc và nối đất hợp lý                                           |
| **Xe chạy ngoài kiểm soát**                            | Công tắc ngắt nguồn; giới hạn PWM; kiểm thử khi nâng bánh khỏi sàn; STBY/PWM kéo thấp mặc định              |
| **Mất encoder hoặc cảm biến**                          | Timeout, plausibility check và chuyển SAFE_STOP                                                             |
| **Queue overflow hoặc task quá hạn**                   | Đếm lỗi, cảnh báo, giảm tải và safe stop theo chính sách (mục 8.6)                                          |
| **Chu kỳ cảm biến dài làm chuỗi phản ứng vượt 100 ms** | Đo T_sensor sớm (tuần 5–6); cân nhắc cảm biến khác; cập nhật deadline và ngưỡng d_stop                      |
| **Tích hợp dồn muộn**                                  | Prototype v1 ở tuần 9; không dồn tới tuần 15; feature freeze tuần 14                                        |
| **Mất dữ liệu hoặc hỏng board**                        | Backup repository; board và cáp dự phòng; có khả năng phát lại dữ liệu cảm biến                             |

## Quy tắc an toàn bắt buộc

- Không thử nghiệm gần cầu thang, đường giao thông hoặc khu vực đông người.

- Giới hạn tốc độ trong phòng và xác định vùng thử nghiệm.

- Có người sẵn sàng ngắt nguồn khi chạy lần đầu.

- Nâng bánh khỏi sàn khi kiểm tra PWM và chiều quay.

- Dừng thử nghiệm khi nguồn nóng, dây lỏng hoặc hành vi không dự đoán được.

# 15. Báo cáo, demo và bảo vệ

## 15.1. Cấu trúc buổi bảo vệ (20 phút mỗi nhóm)

| **Hoạt động**                     | **Thời lượng** |
|-----------------------------------|----------------|
| Giới thiệu bài toán và kiến trúc  | 3 phút         |
| Demo hệ thống                     | 5 phút         |
| Trình bày phân tích và dữ liệu đo | 5 phút         |
| Phản biện nhóm                    | 5 phút         |
| Kiểm tra cá nhân ngẫu nhiên       | 2 phút         |
| **Tổng cộng**                     | **20 phút**    |

### Nội dung bắt buộc

- Kiến trúc phần cứng và phần mềm.

- Task model và deadline quan trọng.

- Kết quả schedulability và response-time analysis.

- Biểu đồ latency, jitter, utilization hoặc deadline miss.

- Một tình huống quá tải hoặc lỗi và phản ứng safe stop.

- Đóng góp cụ thể của từng thành viên.

## 15.2. Kịch bản demo tối thiểu của Nhóm 1

| **Bước** | **Hành động**                                               | **Minh chứng hiển thị**                      |
|----------|-------------------------------------------------------------|----------------------------------------------|
| 1        | Khởi động và hiển thị trạng thái READY                      | Monitor in INIT → READY, tên task            |
| 2        | Xe chạy và tránh vật cản                                    | Xe dừng trước vật cản rồi đổi hướng          |
| 3        | Kích hoạt sự kiện thời gian tới hạn (vật cản xuất hiện)     | Logic analyzer: GPIO A → B → C               |
| 4        | Hiển thị hoặc trích xuất dữ liệu đo                         | CSV + biểu đồ latency/jitter P95, P99, max   |
| 5        | Chủ động gây lỗi hoặc quá tải (ngắt cảm biến, tăng tải CPU) | Fault-Injection Record                       |
| 6        | Chứng minh chuyển về trạng thái an toàn                     | SAFE_STOP; động cơ ngắt; thời gian phát hiện |

## 15.3. Checklist trước khi demo

- Pin đủ và có pin dự phòng.

- Công tắc dừng khẩn cấp hoạt động.

- Board, cảm biến và encoder được cố định.

- Đúng commit và không còn thay đổi chưa commit.

- Dataset và script có bản sao.

- Video demo dự phòng có cùng phiên bản hệ thống (5–8 phút).

- Mỗi thành viên biết phần trình bày và câu hỏi có thể được kiểm tra.

# Phụ lục A. Biểu mẫu

## A.1. Task Model Sheet (điền sau khi đo)

| **Task** | **Type** | **T/MIAT** | **WCET** | **D** | **Priority** | **Blocking** | **Shared resource** |
|----------|----------|------------|----------|-------|--------------|--------------|---------------------|
|          |          |            |          |       |              |              |                     |
|          |          |            |          |       |              |              |                     |

## A.2. Baseline Acceptance Checklist

| **Xác nhận** | **Nội dung**                        | **Minh chứng** |
|--------------|-------------------------------------|----------------|
| ☐            | Đúng board và ESP-IDF tag/commit    |                |
| ☐            | Build, flash và monitor thành công  |                |
| ☐            | sdkconfig.defaults đã commit        |                |
| ☐            | Periodic task dùng vTaskDelayUntil  |                |
| ☐            | Xuất ít nhất 1.000 timestamp        |                |
| ☐            | Script tính được period hoặc jitter |                |
| ☐            | Build lại thành công trên máy khác  |                |
| ☐            | Repository không chứa bí mật        |                |

## A.3. Fault-Injection Record

| **Lần** | **Fault** | **Cách kích hoạt** | **Kết quả mong đợi** | **Kết quả thực tế** | **Pass/Fail** |
|---------|-----------|--------------------|----------------------|---------------------|---------------|
|         |           |                    |                      |                     |               |
|         |           |                    |                      |                     |               |

## A.4. Bản ghi WCET

| **Task** | **Số lần đo** | **Tải nền** | **Compiler flags** | **CPU MHz** | **WCET quan sát** | **Hệ số dự phòng** | **WCET dùng** |
|----------|---------------|-------------|--------------------|-------------|-------------------|--------------------|---------------|
|          |               |             |                    |             |                   |                    |               |

## A.5. Decision log

| **Ngày** | **Quyết định / thay đổi yêu cầu hoặc phần cứng** | **Lý do** | **Người duyệt** | **Commit** |
|----------|--------------------------------------------------|-----------|-----------------|------------|
|          |                                                  |           |                 |            |

## A.6. Phiếu tự đánh giá và đánh giá chéo

Dùng biểu mẫu mục 19.6 của hướng dẫn: hoàn thành nhiệm vụ đúng hạn; chất lượng mã nguồn/phần cứng; đóng góp thí nghiệm và dữ liệu; hỗ trợ tích hợp và tài liệu; hiểu biết toàn hệ thống; nhận xét. Lưu trong individual/student-0X/.

# Phụ lục B. Truy vết yêu cầu

| **Yêu cầu**   | **Module / task**              | **Kiểm thử**                   | **Chỉ số / minh chứng**            |
|---------------|--------------------------------|--------------------------------|------------------------------------|
| FR-01         | app_main, state_machine        | Bài thử khởi động              | Log INIT → READY / FAULT           |
| FR-02         | motor_driver, MotorControlTask | Nâng bánh, đổi lệnh            | Quan sát, duty log                 |
| FR-03         | distance_sensor, ISR-1         | FI-02, FI-03                   | Tỷ lệ mẫu hợp lệ, timeout          |
| FR-04         | encoder, EncoderTask           | FI-08                          | Tốc độ bánh, plausibility          |
| FR-05         | ObstacleTask                   | FI-01                          | L_sense-actuate, stopping distance |
| FR-06 / RT-01 | emergency_stop, SafetyTask     | FI-01, bench                   | P95, P99, max (A → C)              |
| FR-07         | SafetyTask (heartbeat)         | FI-05                          | Thời gian phát hiện                |
| FR-08         | LoggerTask, TelemetryTask      | Script validate                | CSV hợp lệ                         |
| FR-09 / RT-04 | Timeout, kiểm tra dữ liệu      | FI-02 đến FI-04                | Thời gian phát hiện, safe stop     |
| FR-10         | state_machine                  | Demo bước 6                    | Số safe stop                       |
| RT-02         | MotorControlTask               | Timestamp release/start/finish | Period, jitter, miss ratio         |
| RT-03         | CommandTask                    | GPIO/timestamp                 | Command-to-actuate                 |

# 
