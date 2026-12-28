# Xe hai bánh tự cân bằng (TWIP) — STM32F411 + BMI160 + ESP32-S3

Đồ án điều khiển xe hai bánh tự cân bằng: STM32 giữ thăng bằng và chạy quỹ đạo ở 200 Hz, ESP32-S3 làm
gateway Wi-Fi có trang điều khiển và ghi log, Scilab mô phỏng lại đúng luật điều khiển đang nạp trên xe.

> **Video demo:** [Mở thư mục Google Drive](https://drive.google.com/drive/folders/1U83DNQwt8JJ_P8PjkaoJon1wK_GJ4f_C?usp=sharing)

![Xe TWIP tại cuộc thi](Hardware/images/twip_car.jpg)

## Bản đang chạy

| Board | Build ID |
|---|---|
| STM32F411CEU6 | `BAL-20261121-R12-8DIR-RT47-SLIM` |
| ESP32-S3 | `TWIP-WEB-20261121-BAL-R12-8DIR-RT47-SLIM-NET47` |

Hai board phải nạp cùng bản — gateway đối chiếu build ID với STM32, lệch là khoá điều khiển.

## Cấu trúc repo

| Thư mục | Nội dung |
|---|---|
| `Xe_Can_Bang/` | Project STM32CubeIDE: luật lực R12 ở `Core/Inc/phase1_catalog_*`, thông số chỉnh được ở `Core/Inc/tuning.h`, vòng 200 Hz ở `Core/Src/robot_fsm.c` |
| `ESP32_S3_Gateway/` | Sketch Arduino: Wi-Fi AP, trang điều khiển, giao thức UART, ghi log |
| `Simulation/` | Mô phỏng Scilab, dùng chính header firmware; 9 kernel native đã build sẵn |
| `Hardware/` | Thiết kế KiCad: schematic 2 trang, PCB, thư viện footprint, ảnh xe |

## Cách nạp — 3 bước bấm

| Bước | Bấm gì | Mở file/thư mục |
|---|---|---|
| STM32 | STM32CubeIDE → **Clean → Build → Run** | `Xe_Can_Bang/` |
| ESP32-S3 | Arduino IDE → **Upload** (ESP32S3 Dev Module, Flash 16 MB, 3 MB APP/9.9 MB FATFS, PSRAM OPI, USB CDC on boot) | `ESP32_S3_Gateway/ESP32_S3_Gateway.ino` |
| Mô phỏng | Scilab → **Execute** | `robot_can_bang_pid_1.sce` ở gốc repo |

## Thông số chính

- Luật lực R12: observer 14 trạng thái, `K = 9,1508 / 6,1289 / 14,3279 / 1,1605` — **đóng băng**.
- Bốn mức tốc độ: **50 / 80 / 90 / 30 cm/s**; 8 hướng (tiến, lùi, quay, chéo).
- Cổng ARM ±60°; REC1 (50° / 1,2 m/s / 1 m / 4 s); governor dự phòng mô-men.
- Khung telemetry 122 byte, 40 cột, 50 Hz; UART STM32 ↔ ESP32 921600 8N1.

## Giới hạn đã biết

- Trần tốc độ thực ~0,96 m/s (đo ở pack 11,7 V). Mức 0,90 chỉ dùng khi pin **≥ 12,0 V**.
- Cua ở mức 90 tự hạ về ~0,75 m/s (cố ý, để bánh ngoài còn dư).
- Firmware không có watchdog độc lập: MCU treo thì TIM1 giữ duty cuối.
- Mô phỏng là plant phẳng: chưa có trượt bánh, tụt áp theo tải, tư thế trung tính +1,5°.

## Ghi chú

- Tài liệu thiết kế và báo cáo từng vòng được giữ ngoài repo (không đưa lên Git).
- Hướng dẫn đấu dây: [`Huong_Dan_Di_Day_Toan_Bo_He_Thong.md`](Huong_Dan_Di_Day_Toan_Bo_He_Thong.md).
- Mô phỏng: [`Simulation/README.md`](Simulation/README.md). Gateway: [`ESP32_S3_Gateway/README.md`](ESP32_S3_Gateway/README.md).
- Tài liệu tham khảo LQR/observer: [TAI_LIEU_THAM_KHAO.md](TAI_LIEU_THAM_KHAO.md).
