# Mô phỏng Scilab — xe TWIP R12

Mô phỏng chạy bằng **Scilab**, dùng chính header C của firmware nên kết quả luôn khớp luật đang nạp.
Các kernel tính toán đã biên dịch sẵn trong `current/*.dll` — **không cần Node, PowerShell hay GCC**.

## Cách chạy

1. Mở Scilab (SciNotes).
2. Mở `robot_can_bang_pid_1.sce` ở **gốc repo**.
3. Bấm **Execute** (Ctrl+E).

Kết quả: biểu đồ quỹ đạo + thư mục `results/runs/<thời điểm>/` gồm `summary.csv`, `caseNN_policyN.csv`,
`guardNN.csv`. `results/` là đầu ra, xoá lúc nào cũng được.

## Cấu trúc

| Thư mục | Nội dung |
|---|---|
| `config/` | tham số xe và loader: `vehicle_baseline.sce`, `motor_supply.sce`, `motor_pair_r8_20261011.sce`, `run_settings.sce`, `load_native_kernel.sce` |
| `current/` | mô hình R12: `review.sce` (12 ca + biểu đồ), `review_cli.sce` (không biểu đồ), `study_model.sci`, `control.sci`, `observer.sci`, `motor.sci`, `contact.sci` + 9 `.dll` |
| `model/` | mô hình cũ R7 (`robot_can_bang_pid_1.sce`) và các `.sci` hình học/động lực học |
| `scripts/` | `new_run.sci` (tạo thư mục kết quả), `run_team.sce` (bộ R7 cũ), 2 script mô phỏng cầu H PWM |

## Ghi chú

- `.dll` build từ header firmware `RT47-SLIM`. Firmware đã đóng băng nên không cần build lại.
- Mô hình là plant phẳng: chưa có trượt bánh, tụt áp theo tải, tư thế trung tính +1,5° — chỉ dùng so
  sánh tương đối giữa các lần chạy, không thay cho chạy xe thật.
