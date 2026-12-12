export_png=%t;
do_plot=%t;
animate=%f;
chi_khai_bao=%f;
sim_nsub=128;
use_provisional_accel_calibration=%t;
balance_objective=struct("name","bounded_balance","angle_band",2.0, ..
 "xmax",0.10,"xendmax",0.10,"vendmax",0.05,"rungmax",5.0, ..
 "drift_rate_max",0.002,"drift_window",10);
