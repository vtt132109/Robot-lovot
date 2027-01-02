# Lời dặn cho Vitis HLS. Đừng chạy thẳng file này, chạy hls/chay.py.
# Các bước muốn làm nằm trong biến LOVOT_BUOC: csim, csynth, cosim, export.

open_project xam_mo
set_top xam_mo                         ;# hàm nào sẽ thành khối mạch
add_files xam_mo.cpp
add_files -tb thu_xam_mo.cpp           ;# -tb: bài thử, không đưa vào mạch

open_solution bai
set_part xc7z020clg400-1               ;# chip của PYNQ-Z1
create_clock -period 10                ;# 10 nano giây mỗi nhịp, tức 100 MHz
config_interface -m_axi_addr64=0       ;# PYNQ-Z1 dùng địa chỉ 32 bit

set mau [file normalize mau]
set buoc $::env(LOVOT_BUOC)
if {"csim" in $buoc} { csim_design -argv $mau }              ;# chạy như chương trình C
if {"csynth" in $buoc} { csynth_design }                     ;# đổi thành mạch
if {"cosim" in $buoc} { cosim_design -argv "$mau mot" }      ;# giả lập chính mạch đó, 1 ảnh
if {"export" in $buoc} { export_design -format ip_catalog }   ;# đóng gói khối để Vivado dùng được
exit
