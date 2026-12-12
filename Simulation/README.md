# Mô phỏng Scilab — xe TWIP R12

Mô phỏng chạy bằng **Scilab**, dùng chính header C của firmware (nên khi chạy là kiểm luôn bản đang
nạp). Các kernel tính toán đã được biên dịch sẵn thành `.dll` trong `current/`, **không cần cài Node,
PowerShell hay GCC**.

## Cách chạy

1. Mở Scilab (SciNotes).
2. Mở file `robot_can_bang_pid_1.sce` ở **thư mục gốc repo**.
3. Bấm **Execute** (Ctrl+E).

Kết quả: biểu đồ quỹ đạo và thư mục `results/runs/<thời điểm>/` chứa `summary.csv`, `caseNN_policyN.csv`,
`guardNN.csv`. `results/` và `reports/` là đầu ra, xoá lúc nào cũng được.

## Cấu trúc

| Thư mục | Nội dung |
|---|---|
| `config/` | tham số xe + loader: `vehicle_baseline.sce`, `motor_supply.sce`, `motor_pair_r8_20261011.sce`, `run_settings.sce`, `load_native_kernel.sce` |
| `current/` | mô hình R12: `review.sce` (chạy 12 ca + biểu đồ), `review_cli.sce` (không biểu đồ), `study_model.sci`, `control.sci`, `observer.sci`, `motor.sci`, `contact.sci`, `profiles.sce`, `cases.sce` + 9 `.dll` native |
| `model/` | mô hình cũ R7 (`robot_can_bang_pid_1.sce`) và các `.sci` hình học/động lực học |
| `scripts/` | `new_run.sci` (tạo thư mục kết quả), `run_team.sce` (bộ R7 cũ), 2 script mô phỏng cầu H PWM |

## Ghi chú

- `.dll` đã build từ đúng header firmware đang chốt (`RT47-SLIM`). Firmware đã đóng băng nên không cần
  build lại; nếu sau này sửa header firmware thì phải biên dịch lại các `.c` tương ứng (nguồn nằm trong
  git history) rồi thay `.dll`.
- Mô hình là plant phẳng: chưa có trượt bánh, tụt áp theo tải và tư thế trung tính +1,5°, nên chỉ dùng
  để so sánh tương đối giữa các lần chạy, không thay cho chạy xe thật.
- Ba mức tốc độ trong mô hình lấy từ `tuning.h`: 50 / 80 / 90 cm/s (preset 3 = 30 cm/s).
