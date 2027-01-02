# Lời dặn cho Vitis HLS. Đừng chạy thẳng file này, chạy hls/chay.py.
# LOVOT_KHOI: tên khối. LOVOT_BUOC: các bước muốn làm. LOVOT_CHIP, LOVOT_NS: chip nào, mỗi nhịp mấy nano giây.

set khoi $::env(LOVOT_KHOI)
open_project $khoi
set_top $khoi                          ;# hàm nào sẽ thành khối mạch
add_files $khoi.cpp
add_files -tb thu_$khoi.cpp            ;# -tb: bài thử, không đưa vào mạch

open_solution bai
set_part $::env(LOVOT_CHIP)
create_clock -period $::env(LOVOT_NS)
config_interface -m_axi_addr64=[expr {![string match xc7z* $::env(LOVOT_CHIP)]}]   ;# PYNQ-Z1 dùng địa chỉ 32 bit, KV260 dùng 64 bit

set mau [file normalize mau]
set buoc $::env(LOVOT_BUOC)
if {"csim" in $buoc} { csim_design -argv $mau }              ;# chạy như chương trình C
if {"csynth" in $buoc} { csynth_design }                     ;# đổi thành mạch
if {"cosim" in $buoc} { cosim_design -argv "$mau mot" }      ;# giả lập chính mạch đó, bài thử ngắn
if {"impl" in $buoc} { export_design -flow impl -format ip_catalog }   ;# đặt mạch lên chip thật để biết cỡ và tốc độ
if {"export" in $buoc} { export_design -format ip_catalog }   ;# đóng gói khối để Vivado dùng được
exit
