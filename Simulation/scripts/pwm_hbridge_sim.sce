// =====================================================================
//  Mô phỏng xung PWM qua cầu H A4950  -  TIM1, f = 20 kHz, duty = 60 %
//
//  Mô hình: bộ so sánh sóng mang tam giác (tương đương TIM1 ở chế độ
//  COUNTERMODE_CENTERALIGNED1, PSC = 0, ARR = 2499) -> IN1/IN2 của
//  module A4950 -> điện áp đặt lên động cơ -> giá trị trung bình.
//
//  Ba trường hợp: TIẾN (IN1 = 1, IN2 = PWM đảo), LÙI (IN1 = PWM đảo,
//  IN2 = 1), PHANH (IN1 = IN2 = 1).
//
//  Chạy:  mở file trong Scilab rồi Execute, hoặc
//         scilab -f pwm_hbridge_sim.sce
//  Xuất:  Docs/images/PWM_3_truong_hop.png
// =====================================================================

function pwm_hbridge_demo()

  // ---- thông số đúng với firmware: TIM1, 100 MHz, ARR = 2499 ----
  f_tim = 100e6;             // xung nhịp timer (APB1 timer clock)
  arr   = 2499;              // Period của TIM1
  fsw   = f_tim/(2*(arr+1)); // 20 kHz (chế độ center-aligned)
  Tsw   = 1/fsw;             // 50 us
  duty  = 0.6;               // duty 60 %

  Nps  = 500;                // số mẫu trong 1 chu kỳ
  Ncyc = 2;                  // vẽ 2 chu kỳ
  t    = (0:Ncyc*Nps-1)'*(1/(Nps*fsw));

  phase   = modulo(t, Tsw)/Tsw;         // pha 0..1 trong mỗi chu kỳ
  carrier = 1 - 2*abs(phase - 0.5);     // sóng mang tam giác 0..1

  // ---- 3 trường hợp ----
  in1_t = ones(t);                       // TIẾN
  in2_t = double(carrier > duty);

  in1_l = double(carrier > duty);        // LÙI
  in2_l = ones(t);

  in1_p = ones(t);                       // PHANH
  in2_p = ones(t);

  // điện áp đặt lên động cơ, chuẩn hoá theo V_bat
  v_t = in1_t - in2_t;
  v_l = in1_l - in2_l;
  v_p = in1_p - in2_p;

  mprintf("Mô phỏng PWM cầu H A4950\n");
  mprintf("  f_timer = %.0f MHz, ARR = %d -> f_PWM = %.1f kHz (T = %.1f us)\n", ..
          f_tim/1e6, arr, fsw/1e3, Tsw*1e6);
  mprintf("  duty = %.0f %%\n", 100*duty);
  mprintf("  V trung bình: TIẾN %+.3f V_bat | LÙI %+.3f V_bat | PHANH %+.3f V_bat\n", ..
          mean(v_t), mean(v_l), mean(v_p));

  f = figure();
  f.figure_size = [1000 960];
  f.background = 8;

  titles = ["a) TIẾN : IN1 = 1, IN2 = PWM đảo   (f = 20 kHz, duty = 60 %)   |   V_tb = +0,6 V_bat"; ..
            "b) LÙI : IN1 = PWM đảo, IN2 = 1   |   V_tb = −0,6 V_bat"; ..
            "c) PHANH : IN1 = 1, IN2 = 1   |   V_tb = 0"];
  sig = list([v_t, in2_t, in1_t], [v_l, in2_l, in1_l], [v_p, in2_p, in1_p]);
  avg = [mean(v_t), mean(v_l), mean(v_p)];

  for k = 1:3
    subplot(3, 1, k);
    M = sig(k);
    x = 1e6*t;

    Y = [1.5*M(:,1), 2.9 + 0.7*M(:,2), 4.6 + 0.7*M(:,3)];
    plot2d(x, Y, style = [3 5 2]);

    // đường trung bình (nét đứt, màu tím)
    h = plot2d(x, 1.5*avg(k)*ones(size(x,1),1), style = 6);
    h.line_style = 2;

    a = gca();
    a.axes_bounds = [0.09, 0.05 + (k-1)*0.30, 0.87, 0.21];
    a.data_bounds = [0, Ncyc*1e6*Tsw, -1.9, 5.6];
    a.background = 8;
    a.y_ticks = tlist(["ticks", "locations", "labels"], ..
                       [0; 2.9; 4.6], ["V_motor"; "IN2"; "IN1"]);
    a.x_ticks = tlist(["ticks", "locations", "labels"], ..
                      0:20:100, string(0:20:100));

    if k == 3 then
      xtitle(titles(k), "t (µs)", "");
    else
      xtitle(titles(k), "", "");
    end
  end

  root = get_absolute_file_path("pwm_hbridge_sim.sce");
  out  = root + "../../Docs/images/PWM_3_truong_hop.png";
  xs2png(f, out);
  mprintf("  Đã xuất ảnh: %s\n", out);
endfunction

try
  pwm_hbridge_demo();
catch
  mprintf("ERROR: %s\n", lasterror());
end

// Không gọi quit ở đây để dùng được cả trong GUI (Edit > Execute).
// Chạy batch: xem run_pwm_sim_batch.sce

