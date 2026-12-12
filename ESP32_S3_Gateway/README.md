# ESP32-S3 Gateway — cầu Wi-Fi cho xe TWIP

Sketch Arduino làm gateway giữa điện thoại và STM32: phát Wi-Fi, phục vụ trang điều khiển, chuyển lệnh
xuống STM32 qua UART, nhận telemetry 122 byte và ghi log.

- Build ID: `TWIP-WEB-20261121-BAL-R12-8DIR-RT47-SLIM-NET47`
- Board: **ESP32S3 Dev Module** — Flash 16 MB, partition 3 MB APP / 9.9 MB FATFS, PSRAM OPI, USB CDC on boot.

## Kết nối

| Hạng mục | Giá trị |
|---|---|
| Wi-Fi AP | `TWIP_RACER_S3` / `12345678` (IP `192.168.4.1`) |
| Trang điều khiển | `http://192.168.4.1/ui/r12` |
| WebSocket | cổng 81 (telemetry + lệnh) |
| UART tới STM32 | UART1, **921600 8N1**, RX GPIO18, TX GPIO17 |
| Phát Wi-Fi | 11 dBm, kênh chọn tự động lúc khởi động |

## Chức năng

- Nhận lệnh từ trang: `$ARM,…`, `$MOVE8,dir,turn,epoch,seq,preset[,mode]`, `$STOP`, `$CALIB`, `$PING`.
- Ghi log telemetry (122 byte/khung, 40 cột, 50 Hz) vào RAM, **chỉ ghi Flash khi xe đã dừng** để tránh
  hỏng FAT khi nguồn sụt.
- Trang web + API: `/ui/r12`, `/balance-log`, `/balance-archive`, `/firmware-info`; captive DNS để điện
  thoại không tự chuyển sang Wi-Fi khác.
- Kiểm tra build ID của STM32 khớp gateway; lệch thì khoá điều khiển.

## Nạp

Mở `ESP32_S3_Gateway.ino` bằng Arduino IDE, chọn board như trên rồi **Upload**. Phải nạp cùng bản với
STM32 (`RT47-SLIM` / `NET47`).
