// Số liệu ước lượng và khối giả lập thời gian, để gia_lap.cpp (thử khối) và day_chuyen.cpp cùng dùng.

#pragma once

#include "chung.h"


// ---- Số liệu để ước lượng. Có KV260 thì đo lại rồi sửa ở đây. ----

// Thời gian một việc trên DPU = số phép tính / (tốc độ lý thuyết x hiệu suất).
// Hiệu suất: DPU thật luôn phải đợi bộ nhớ nên không bao giờ chạy hết tốc độ lý thuyết.
// Lấy từ bảng AMD đo trên KV260 (DPU B4096, 300 MHz), chọn mạng giống mạng của mình nhất:
//   SFace nặng 1,148 tỉ phép tính, giống MobileNetV1 (1,14 tỉ, 425,57 ảnh/giây) -> 39,5 %
//   YuNet nặng 0,516 tỉ phép tính, giống MobileNetV2 (0,602 tỉ, 336,82 ảnh/giây) -> 16,5 %
double thoi_gian_dpu(double ti_phep_tinh, double hieu_suat, int phep_moi_nhip, double mhz) {
    double ti_phep_moi_giay = phep_moi_nhip * mhz / 1000;
    return ti_phep_tinh / (ti_phep_moi_giay * hieu_suat) * 1000;  // x 1000: giây thành mili giây
}

double ms_tim_mat(int phep_moi_nhip, double mhz) { return thoi_gian_dpu(0.516, 0.165, phep_moi_nhip, mhz); }
double ms_doi_so(int phep_moi_nhip, double mhz) { return thoi_gian_dpu(1.148, 0.395, phep_moi_nhip, mhz); }

// ARM của KV260 là Cortex-A53. Board Sunrise X3 cũng dùng A53, chạy chậm hơn laptop 11 tới 21 lần
// (so bảng của OpenCV với số đo trên laptop này), nên lấy 20 cho an toàn.
const double ARM_CHAM_HON_LAPTOP = 20;

// Thời gian đo trên laptop, bằng Python (mili giây).
const double LOC_KHUNG_MS = 0.26;  // tính vị trí 6300 khung rồi bỏ khung trùng
const double CAN_MAT_MS = 0.04;    // xoay thẳng và cắt MỘT mặt
const double SO_SANH_MS = 0.02;    // so MỘT mặt với 5 người

// Mô phỏng thường lạc quan, thực tế có thể chậm hơn tới 65 % (bài D2 trang 12).
const double XAU_NHAT = 1.65;


// struct: gom vài giá trị thành một nhóm, giống một dòng trong bảng.
struct Viec {
    std::string ten;
    double ms;       // dự kiến mất bao nhiêu mili giây
    double muc_ms = 0;   // mức cho phép trong plan (CLAUDE.md, mục Thời gian), 0 là không xét
};


// Một bộ xử lý làm từng việc một, việc tới sau phải xếp hàng. DPU và ARM đều chạy kiểu này,
// chỉ khác bảng việc, nên dùng chung một khối.
SC_MODULE(KhoiGiaLap) {
    sc_fifo_in<int> vao;    // nhận số thứ tự của việc trong bảng
    sc_fifo_out<int> ra;    // làm xong thì báo lại số đó
    std::vector<Viec> bang;

    void chay() {
        while (true) {
            int so = vao.read();
            wait(bang[so].ms, SC_MS);   // SC_MS: mili giây. Chỗ này thay cho việc tính thật.
            ra.write(so);
        }
    }

    // Khối này cần thêm bảng việc lúc tạo, nên viết đầy đủ thay vì dùng SC_CTOR.
    SC_HAS_PROCESS(KhoiGiaLap);
    KhoiGiaLap(sc_module_name ten, std::vector<Viec> bang_viec) : sc_module(ten), bang(bang_viec) {
        SC_THREAD(chay);
    }
};
