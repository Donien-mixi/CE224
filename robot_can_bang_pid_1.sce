// Mo phong R12 bang Scilab: Execute file nay la ra ket qua.
// Kernel native da build san trong Simulation/current/*.dll - khong can Node/PowerShell/GCC.
twip_root = get_absolute_file_path("robot_can_bang_pid_1.sce");
exec(twip_root + "Simulation/current/review.sce", -1);
