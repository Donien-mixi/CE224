// Runner batch: chạy mô phỏng PWM rồi thoát (dùng cho script/CI).
//   "C:\Program Files\scilab-2026.1.0\bin\WScilex-cli.exe" -f run_pwm_sim_batch.sce
// Ảnh xuất ra: Docs/images/PWM_3_truong_hop.png

root = get_absolute_file_path("run_pwm_sim_batch.sce");
exec(root + "pwm_hbridge_sim.sce", -1);
quit;
