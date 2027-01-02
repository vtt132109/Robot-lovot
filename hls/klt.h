// Cỡ hình, cỡ mảng và khai báo khối dò điểm (KLT) cho FPGA. Khối và bài thử cùng dùng file này.
#pragma once

#include <ap_int.h>          // ap_int<13>: số nguyên đúng 13 bit. FPGA cần mấy bit thì chỉ dùng chừng đó
#include <hls_burst_maxi.h>  // burst_maxi: tự tay xin RAM từng đoạn, xin trước nhiều đoạn cho đỡ phải chờ
#include <hls_stream.h>      // hàng đợi nối các khối nhỏ

const int W = 752, H = 480;  // cỡ hình của bộ EuRoC
const int SO_TANG = 4;       // hình gốc và 3 hình thu nhỏ
const int LE = 12;           // viền thêm quanh hình
const int TOI_DA = 200;      // nhiều nhất 200 điểm

// Cách xếp hình trong RAM: 4 cỡ hình đã có viền, xếp nối nhau. Hàng nào cũng dài 776 byte = 97 lần đọc.
const int BYTE_HANG = W + 2 * LE;
const int TU_HANG = BYTE_HANG / 8;
const int HANG_DAU[SO_TANG] = {0, 504, 768, 912};   // mỗi cỡ hình bắt đầu từ hàng nào
const int SO_HANG_RAM = 996;
const int TU_MOI_HINH = SO_HANG_RAM * TU_HANG;

typedef ap_uint<64> Tu;      // mỗi lần đọc RAM được 64 bit, tức 8 byte

// mau, vung: cùng chỉ tới chỗ để hai bộ hình (bộ 0 rồi bộ 1). Có hai đường để đọc được hai nơi cùng lúc.
// diem: mỗi điểm 1 số 64 bit, x ở 32 bit thấp, y ở 32 bit cao, đã nhân 65536.
// ra: mỗi điểm 3 số: vị trí dò tới; vị trí dò ngược; số lần dời (8 số x 4 bit) và 2 bit dò được hay không.
// truoc, nay: hình trước và hình này là bộ số mấy (0 hoặc 1). n: số điểm.
void klt(hls::burst_maxi<Tu> mau, hls::burst_maxi<Tu> vung, const Tu* diem, Tu* ra, int truoc, int nay, int n);
