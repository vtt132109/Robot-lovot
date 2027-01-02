// Phần khai báo dùng chung cho khối (xam_mo.cpp) và bài thử (thu_xam_mo.cpp).
#pragma once             // chỉ đọc file này một lần, dù có nhiều file gọi tới

#include <ap_int.h>      // kiểu số nguyên của Vitis HLS, muốn rộng bao nhiêu bit cũng được

const int RONG = 640, CAO = 480;
const int SO_DIEM = RONG * CAO;

// RAM của board đưa dữ liệu theo từng "từ" 64 bit, tức 8 byte một lần.
typedef ap_uint<64> Tu;                     // typedef: đặt tên mới cho một kiểu dữ liệu
const int SO_TU_VAO = SO_DIEM * 3 / 8;      // ảnh màu, mỗi điểm 3 byte
const int SO_TU_RA = SO_DIEM / 8;           // ảnh xám đã làm mờ, mỗi điểm 1 byte

void xam_mo(const Tu anh_mau[SO_TU_VAO], Tu anh_mo[SO_TU_RA]);
