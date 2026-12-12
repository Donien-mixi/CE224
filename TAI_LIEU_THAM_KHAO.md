# Tài liệu tham khảo — TWIP LQR + Observer 14 trạng thái

> **Phạm vi:** các nguồn dùng để xây dựng luật cân bằng LQR và bộ quan sát trạng thái cho xe hai bánh TWIP (STM32F411 + BMI160 + ESP32-S3).
>
> **Lưu ý quan trọng:**
> - `LQR-BalanceBot` dùng **mô hình 6 trạng thái**, không phải 14 trạng thái.
> - Pololu 7.2 là ví dụ cân bằng dạng PID/điều khiển góc–tốc độ, **không phải LQR**.
> - **Observer 14 trạng thái là thiết kế nội bộ của nhóm**, dựa trên mô hình catalog `CAT_N = 14`; không có một link công khai mô tả đúng 14 trạng thái này.
> - Tài liệu thiết kế chi tiết của nhóm được giữ ngoài repo theo quy ước; trong repo chỉ giữ mã nguồn và README.

## 1. Nguồn tham khảo trực tiếp

| # | Tài liệu | Đường link | Dùng cho |
|---|---|---|---|
| 1 | A. Rao et al., *LQR-BalanceBot* — GitHub | https://github.com/iamAkshayrao/LQR-BalanceBot | Mô hình state-space 6 trạng thái, chọn Q/R, tính K, triển khai LQR trên xe hai bánh |
| 2 | Pololu, *7.2. An example balancing algorithm* — Balboa 32U4 User's Guide | https://www.pololu.com/docs/0J70/7.2 | Trực giác cân bằng: góc, tốc độ góc, quãng đường, tốc độ; quan hệ motor–góc nghiêng |

### 1.1. Nội dung cụ thể đã dùng từ hai nguồn

**LQR-BalanceBot**
- Xe hai bánh dùng Arduino Mega, IMU GY-87, encoder vuông pha.
- Mô hình **6 biến trạng thái**: vị trí, vận tốc, yaw, góc nghiêng (và đạo hàm tương ứng).
- Quy trình: mô hình hoá → chọn ma trận Q, R → giải Riccati lấy K → áp dụng `u = -Kx`.
- Có thư mục `Model/`, `code/`, `Report/` để đối chiếu cách trình bày báo cáo.

**Pololu 7.2**
- Định nghĩa `angle`, `angleRate`, `distance`, `speed`.
- Công thức tham khảo:
  - `risingAngleOffset = angleRate * ANGLE_RATE_RATIO + angle`
  - `motorSpeed += ANGLE_RESPONSE * risingAngleOffset + DISTANCE_RESPONSE * distance + SPEED_RESPONSE * speed`
- Dùng để hiểu vai trò của từng vòng (góc, tốc độ góc, vị trí, vận tốc) trước khi thay bằng LQR/observer.

## 2. Thiết kế 14 trạng thái trong mã nguồn

Các file tracked trong repo mô tả mô hình và gain đang chạy:

| File | Nội dung |
|---|---|
| [`Xe_Can_Bang/Core/Inc/phase1_catalog_params.h`](Xe_Can_Bang/Core/Inc/phase1_catalog_params.h) | `CAT_N = 14`, `CAT_K`, `CAT_A/B/H/L`, `CAT_PARAM` — mô hình catalog và gain LQR đóng băng |
| [`Xe_Can_Bang/Core/Src/robot_fsm.c`](Xe_Can_Bang/Core/Src/robot_fsm.c) | Vòng 200 Hz, gọi observer/LQR, giám sát |
| [`Xe_Can_Bang/Core/Inc/tuning.h`](Xe_Can_Bang/Core/Inc/tuning.h) | Thông số chỉnh được (không đổi gain/observer) |
| [`README.md`](README.md) | Tóm tắt build ID, thông số chính, cách nạp |

### 2.1. Vì sao 14 trạng thái là nội bộ

- 4 trạng thái cơ bản cho LQR: `x, x_dot, theta, theta_dot`.
- 14 trạng thái đến từ mô hình catalog `CAT_N = 14` trong `phase1_catalog_params.h`.
- Bộ quan sát dùng mô hình này để tái tạo các trạng thái không đo trực tiếp; gain `CAT_K` và ma trận quan sát là kết quả thiết kế của nhóm.

## 3. Lý thuyết LQR

| Tài liệu | Đường link | Ghi chú |
|---|---|---|
| R. Tedrake, *Underactuated Robotics* — Ch. 8: Linear Quadratic Regulators | https://underactuated.mit.edu/lqr.html | Derivation LQR, Riccati, linear hoá quanh điểm cân bằng; có ví dụ cart-pole/Segway |
| Scilab, `lqr` — LQ compensator (full state) | https://help.scilab.org/docs/current/en_US/lqr.html | Công cụ tính K, giải Riccati; đúng môi trường Scilab của nhóm |
| MathWorks, `lqr` — Linear-Quadratic Regulator design | https://www.mathworks.com/help/control/ref/lqr.html | Tham khảo thêm cách gọi LQR, Q/R, cross-term |

## 4. Lý thuyết observer / Kalman

| Tài liệu | Đường link | Ghi chú |
|---|---|---|
| Scilab, `lqe` — linear quadratic estimator (Kalman filter) | https://help.scilab.org/docs/current/en_US/lqe.html | Thiết kế observer/Kalman cho hệ tuyến tính |
| Scilab, `lqg` — LQG compensator | https://help.scilab.org/docs/current/en_US/lqg.html | Ghép LQR + LQE, kiểm tra separation principle |
| D. G. Luenberger, *An introduction to observers*, IEEE Trans. Autom. Control, 1971 | https://doi.org/10.1109/TAC.1971.1099826 | Nền tảng lý thuyết Luenberger observer |
| R. E. Kalman, *A New Approach to Linear Filtering and Prediction Problems*, 1960 | https://doi.org/10.1115/1.3662552 | Nền tảng Kalman filter |

## 5. Thực hành xe hai bánh

| Tài liệu | Đường link | Ghi chú |
|---|---|---|
| Pololu, *7.1. Sensor measurements* | https://www.pololu.com/docs/0J70/7.1 | Đọc góc/tốc độ góc từ IMU, encoder |
| Pololu, *Balancer example code* | https://github.com/pololu/balboa-32u4-arduino-library/tree/master/examples/Balancer | Code cân bằng thực tế của Balboa |
| Pololu, *Balboa 32U4 User's Guide* | https://www.pololu.com/docs/0J70 | Toàn bộ hướng dẫn phần cứng/thuật toán |
| LQR-BalanceBot — mô hình và báo cáo | https://github.com/iamAkshayrao/LQR-BalanceBot/tree/master/Model | Tham khảo cách lập mô hình và trình bày |

## 6. Sách tham khảo

1. B. D. O. Anderson and J. B. Moore, *Optimal Control: Linear Quadratic Methods*. Prentice-Hall, 1990.
2. G. F. Franklin, J. D. Powell, and A. Emami-Naeini, *Feedback Control of Dynamic Systems*, 7th ed. Pearson, 2015.
3. D. G. Luenberger, *Introduction to Dynamic Systems: Theory, Models, and Applications*. Wiley, 1979.
4. R. E. Kalman, “A New Approach to Linear Filtering and Prediction Problems,” *Journal of Basic Engineering*, vol. 82, no. 1, pp. 35–45, 1960.
5. K. Ogata, *Modern Control Engineering*, 5th ed. Pearson, 2010.

## 7. Trích dẫn IEEE mẫu

```text
[1] A. Rao et al., "LQR-BalanceBot," GitHub repository. [Online].
    Available: https://github.com/iamAkshayrao/LQR-BalanceBot
[2] Pololu Robotics & Electronics, "7.2. An example balancing algorithm,"
    in Balboa 32U4 Balancing Robot User's Guide. [Online].
    Available: https://www.pololu.com/docs/0J70/7.2
[3] R. Tedrake, "Linear Quadratic Regulators," in Underactuated Robotics.
    [Online]. Available: https://underactuated.mit.edu/lqr.html
[4] Scilab Enterprises, "lqr — LQ compensator (full state)," Scilab Help.
    [Online]. Available: https://help.scilab.org/docs/current/en_US/lqr.html
[5] D. G. Luenberger, "An introduction to observers," IEEE Transactions
    on Automatic Control, vol. 16, no. 6, pp. 596–602, 1971.
[6] B. D. O. Anderson and J. B. Moore, Optimal Control: Linear Quadratic
    Methods. Englewood Cliffs, NJ: Prentice-Hall, 1990.
```

## 8. Ghi chú kiểm chứng

- Các link ngoài được kiểm tra ngày **12/12/2026**.
- `LQR-BalanceBot` hiện dùng nhánh `master`; link `main` có thể 404.
- Pololu 7.2 là **ví dụ cân bằng**, không phải bài báo LQR; không nên ghi “Pololu dùng LQR”.
- Observer 14 trạng thái không có nguồn ngoài trùng khớp; khi báo cáo nên tách rõ:
  - lý thuyết LQR/observer: MIT, Scilab, Anderson & Moore, Luenberger;
  - mô hình 14 trạng thái: mã nguồn `phase1_catalog_params.h` và tài liệu nội bộ của nhóm.
