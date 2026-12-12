pair_no_load_curve=[.000417,-.0332; ..
 .000396,-.0279; ..
 .000394,-.0187; ..
 .000432,-.0593];
pair_no_load_fit_PWM=[200 600];
pair_loaded_torque_identified=%f;
pair_feedforward_positive=[23.220000077847235,-.01271658079024256];
pair_feedforward_negative=[17.772434415517104,-.021906868909677874];
pair_feedforward_weight=.5;
pair_controller=[500 40 .95 24 pair_feedforward_weight pair_feedforward_positive pair_feedforward_negative 2];
