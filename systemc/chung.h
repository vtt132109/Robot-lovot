// Những phần mà nhiều khối SystemC cùng dùng, để khỏi chép đi chép lại.
//
// File đuôi .h không chạy một mình. File khác viết #include "chung.h" là dùng được,
// giống như import trong Python.

#pragma once         // chỉ lấy file này một lần, dù bị include nhiều lần

#include <systemc>
#include <cstdlib>   // abs: bỏ dấu âm
#include <fstream>   // đọc file
#include <iostream>  // in ra màn hình
#include <string>
#include <vector>    // vector: danh sách dài bao nhiêu cũng được, giống list của Python

using namespace sc_core;

// const: giá trị cố định, không đổi được khi chạy.
const int RONG = 640;
const int CAO = 480;
const int SO_DIEM = RONG * CAO;

// Mỗi nhịp đồng hồ dài 10 nano giây, tức đồng hồ 100 MHz. Mỗi khối xử lý 1 điểm mỗi nhịp.
// Đây là GIẢ ĐỊNH để ước lượng, số thật chỉ có khi tổng hợp bằng Vitis HLS.
const double NHIP_NS = 10;

// "unsigned char" là số nguyên 8 bit, từ 0 tới 255, giống uint8 của numpy. Đặt tên ngắn là Byte.
typedef unsigned char Byte;


// Đưa từng điểm màu vào dây chuyền, đóng vai camera hoặc bộ nhớ.
SC_MODULE(KhoiDoc) {
    // Một điểm màu gói trong 24 bit: 8 bit xanh dương, 8 bit xanh lá, 8 bit đỏ.
    sc_fifo_out<unsigned> ra;
    std::vector<Byte> anh;  // ảnh màu, cứ 3 số liền nhau là một điểm

    void chay() {
        for (int i = 0; i < SO_DIEM; i++) {
            wait(NHIP_NS, SC_NS);
            // << 8 là dịch trái 8 bit để ba màu không đè lên nhau. | là ghép các bit lại.
            ra.write(anh[3 * i] | anh[3 * i + 1] << 8 | anh[3 * i + 2] << 16);
        }
    }
    SC_CTOR(KhoiDoc) { SC_THREAD(chay); }
};


// Đọc một file .bin. Sai kích thước thì dừng, vì so tiếp cũng vô nghĩa.
std::vector<Byte> doc_file(std::string ten, int so_byte) {
    std::ifstream file(ten, std::ios::binary);
    std::vector<Byte> du_lieu(so_byte);
    file.read((char*)du_lieu.data(), so_byte);
    // gcount: số byte đọc được. peek xem còn thừa byte nào không, EOF là hết file.
    if (file.gcount() != so_byte || file.peek() != EOF) {
        std::cout << "Thieu file hoac sai kich thuoc: " << ten << "\nChay python/do_khoi.py truoc.\n";
        exit(1);
    }
    return du_lieu;
}


// So với kết quả của Python. Trả về true (đúng) khi giống hệt từng điểm.
bool so_sanh(std::string ten, const std::vector<Byte>& cua_minh, const std::vector<Byte>& python) {
    if (cua_minh.size() != python.size()) {
        std::cout << ten << ": SAI, ra " << cua_minh.size() << " gia tri, can " << python.size() << "\n";
        return false;
    }
    int so_diem_lech = 0, lech_nhat = 0;
    for (size_t i = 0; i < python.size(); i++) {
        int lech = abs(cua_minh[i] - python[i]);
        if (lech > 0) so_diem_lech++;
        if (lech > lech_nhat) lech_nhat = lech;
    }
    std::cout << ten << ": " << so_diem_lech << " gia tri lech, lech nhieu nhat " << lech_nhat << "\n";
    return so_diem_lech == 0;
}
