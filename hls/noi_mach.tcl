# Nối một khối với ARM và RAM của PYNQ-Z1, rồi tạo file nạp. Dành cho Vivado.
# Đừng chạy thẳng file này, chạy: .venv\Scripts\python.exe hls\chay.py klt export noi_mach
#
#   ARM --(ra lệnh, GP0)--> khối --(đọc, ghi, các cổng HP)--> RAM

set khoi $::env(LOVOT_KHOI)
# Đường đọc ghi nào của khối đi qua cổng RAM nào: {số cổng HP, các đường}. Mỗi cổng chở được 8 byte mỗi nhịp,
# nên hai đường đọc hình của klt phải có cổng riêng.
set cac_cong [dict get {xam_mo {{0 doc ghi}}  klt {{0 mau} {1 vung} {2 diem}}} $khoi]

create_project -force noi_mach noi_mach -part xc7z020clg400-1
set_property ip_repo_paths $khoi/bai/impl/ip [current_project]   ;# nơi để khối do Vitis HLS tạo ra
update_ip_catalog
create_bd_design mach                                             ;# bảng vẽ để nối các khối

# Hàm nhỏ: lấy một khối có sẵn ra bảng vẽ, không cần nhớ số phiên bản
proc lay_khoi {loai ten} { create_bd_cell -type ip -vlnv [lindex [get_ipdefs -all "*:$loai:*"] end] $ten }

# ps: phần ARM của chip. Thạch anh của PYNQ-Z1 là 50 MHz, RAM 512 MB đi dây 16 bit.
lay_khoi processing_system7 ps
set_property -dict [list \
    CONFIG.PCW_CRYSTAL_PERIPHERAL_FREQMHZ 50 \
    CONFIG.PCW_UIPARAM_DDR_BUS_WIDTH {16 Bit} \
    CONFIG.PCW_UIPARAM_DDR_PARTNO {MT41J256M16 RE-125} \
    CONFIG.PCW_FPGA0_PERIPHERAL_FREQMHZ 100 \
    CONFIG.PCW_USE_M_AXI_GP0 1 ] [get_bd_cells ps]
foreach cong $cac_cong {
    set so [lindex $cong 0]
    set_property -dict [list CONFIG.PCW_USE_S_AXI_HP$so 1 CONFIG.PCW_S_AXI_HP${so}_DATA_WIDTH 64] [get_bd_cells ps]
}
apply_bd_automation -rule xilinx.com:bd_rule:processing_system7 \
    -config {make_external "FIXED_IO, DDR" apply_board_preset 0} [get_bd_cells ps]

lay_khoi $khoi khoi
lay_khoi proc_sys_reset khoi_dong_lai      ;# tạo tín hiệu khởi động lại cho đúng nhịp
lay_khoi smartconnect lenh                 ;# nối đường ra lệnh
set_property CONFIG.NUM_SI 1 [get_bd_cells lenh]

connect_bd_intf_net [get_bd_intf_pins ps/M_AXI_GP0] [get_bd_intf_pins lenh/S00_AXI]
connect_bd_intf_net [get_bd_intf_pins lenh/M00_AXI] [get_bd_intf_pins khoi/s_axi_control]

# Mọi khối dùng chung một nhịp 100 MHz và một tín hiệu khởi động lại
connect_bd_net [get_bd_pins ps/FCLK_CLK0] [get_bd_pins {ps/M_AXI_GP0_ACLK khoi/ap_clk lenh/aclk khoi_dong_lai/slowest_sync_clk}]
connect_bd_net [get_bd_pins ps/FCLK_RESET0_N] [get_bd_pins khoi_dong_lai/ext_reset_in]
connect_bd_net [get_bd_pins khoi_dong_lai/peripheral_aresetn] [get_bd_pins {khoi/ap_rst_n lenh/aresetn}]

# Mỗi cổng RAM một bộ nối, gộp các đường đi chung cổng đó
foreach cong $cac_cong {
    set so [lindex $cong 0]
    set cac_duong [lrange $cong 1 end]
    lay_khoi smartconnect ram$so
    set_property CONFIG.NUM_SI [llength $cac_duong] [get_bd_cells ram$so]
    set i 0
    foreach duong $cac_duong {
        connect_bd_intf_net [get_bd_intf_pins khoi/m_axi_$duong] [get_bd_intf_pins ram$so/S0${i}_AXI]
        incr i
    }
    connect_bd_intf_net [get_bd_intf_pins ram$so/M00_AXI] [get_bd_intf_pins ps/S_AXI_HP$so]
    connect_bd_net [get_bd_pins ps/FCLK_CLK0] [get_bd_pins ps/S_AXI_HP${so}_ACLK] [get_bd_pins ram$so/aclk]
    connect_bd_net [get_bd_pins khoi_dong_lai/peripheral_aresetn] [get_bd_pins ram$so/aresetn]
}

assign_bd_address                          ;# chia địa chỉ cho từng khối
validate_bd_design                         ;# kiểm tra nối đúng chưa
save_bd_design

# Đổi bảng vẽ thành mạch thật trên chip rồi tạo file nạp. -jobs 4: dùng 4 luồng, chừa máy cho việc khác
add_files -norecurse [make_wrapper -files [get_files mach.bd] -top]
launch_runs impl_1 -to_step write_bitstream -jobs 4
wait_on_run impl_1
if {[get_property PROGRESS [get_runs impl_1]] ne "100%"} { puts "LOI: chua tao duoc file nap"; exit 1 }

open_run impl_1
report_utilization -file co_mach.rpt       ;# mạch chiếm bao nhiêu chỗ
report_timing_summary -file thoi_gian.rpt  ;# mạch có kịp 100 MHz không
report_power -file dien.rpt
# WNS, WHS: còn dư bao nhiêu nano giây. Số âm là không kịp.
set wns [get_property STATS.WNS [get_runs impl_1]]
set whs [get_property STATS.WHS [get_runs impl_1]]
puts "KET QUA: WNS $wns ns, WHS $whs ns"
file copy -force noi_mach/noi_mach.runs/impl_1/mach_wrapper.bit $khoi.bit
file copy -force [lindex [glob noi_mach/noi_mach.gen/sources_1/bd/mach/hw_handoff/mach.hwh] 0] $khoi.hwh
exit [expr {$wns < 0 || $whs < 0}]
