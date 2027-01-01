// KHỐI GIẢ LẬP THỜI GIAN cho DPU và ARM, bằng SystemC.
//
// DPU là mạch chạy mạng AI, ARM là con chip chạy phần mềm. Khối này KHÔNG tính kết quả thật,
// nó chỉ đợi đúng bằng thời gian mà việc đó dự kiến mất. Nhờ vậy biết trước robot có kịp không.
//
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot), không cần dữ liệu mẫu:
//   wsl -d Lovot -- bash -c "g++ -O2 systemc/gia_lap.cpp -o /tmp/gia_lap -lsystemc && /tmp/gia_lap"

#include "chung.h"
#include <cmath>     // fabs: bỏ dấu âm của số lẻ
#include <cstdio>    // printf: in có căn cột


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
    double muc_ms;   // mức cho phép trong plan (CLAUDE.md, mục Thời gian)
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


// Khối thử: đưa vào một loạt việc cùng lúc, ghi lại giờ xong của từng việc.
SC_MODULE(KhoiThu) {
    sc_fifo_out<int> giao;
    sc_fifo_in<int> nhan;
    std::vector<int> cac_viec;
    std::vector<int> thu_tu_xong;
    std::vector<double> gio_xong;

    void gui() { for (int so : cac_viec) giao.write(so); }  // "for (x : danh sách)" như for của Python

    void ghi() {
        while (true) {
            thu_tu_xong.push_back(nhan.read());
            gio_xong.push_back(sc_time_stamp().to_seconds() * 1000);
        }
    }
    SC_CTOR(KhoiThu) { SC_THREAD(gui); SC_THREAD(ghi); }
};


// Một bộ xử lý nối sẵn với khối thử của nó.
struct BoThu {
    std::string ten;
    sc_fifo<int> di, ve;    // hàng đợi đi và về
    KhoiGiaLap khoi;
    KhoiThu thu;

    // Phần sau dấu hai chấm là giá trị ban đầu của từng thành phần. c_str: đổi sang chuỗi kiểu C.
    BoThu(std::string t, std::vector<Viec> bang, std::vector<int> viec)
        : ten(t), di(8), ve(8), khoi((t + "_khoi").c_str(), bang), thu((t + "_thu").c_str()) {
        khoi.vao(di);  thu.giao(di);
        khoi.ra(ve);   thu.nhan(ve);
        thu.cac_viec = viec;
    }

    // In kết quả. Trả về true khi các việc xong đúng thứ tự và đúng giờ tính tay.
    bool in() {
        printf("\n%s\n  %-16s %9s %9s %9s\n", ten.c_str(), "viec", "mat (ms)", "xong luc", "muc plan");
        bool dung = thu.thu_tu_xong == thu.cac_viec;
        double tong = 0;  // làm lần lượt nên giờ xong phải bằng tổng các việc đã làm
        for (size_t i = 0; i < thu.gio_xong.size(); i++) {
            const Viec& v = khoi.bang[thu.thu_tu_xong[i]];
            tong += v.ms;
            if (fabs(tong - thu.gio_xong[i]) > 0.001) dung = false;
            printf("  %-16s %9.2f %9.2f %9.0f%s\n", v.ten.c_str(), v.ms, thu.gio_xong[i], v.muc_ms,
                   v.ms > v.muc_ms ? "  QUA MUC" : "");
        }
        return dung;
    }
};


// Bảng việc của DPU. "cham" = 1 là bình thường, XAU_NHAT là trường hợp xấu.
std::vector<Viec> bang_dpu(int phep_moi_nhip, double mhz, double cham) {
    return {
        {"Tim mat", thoi_gian_dpu(0.516, 0.165, phep_moi_nhip, mhz) * cham, 30},
        {"Doi thanh so", thoi_gian_dpu(1.148, 0.395, phep_moi_nhip, mhz) * cham, 20},
    };
}

// Bảng việc của ARM khi có 2 mặt: lấy thời gian đo trên laptop nhân lên. Chia dòng giống plan.
std::vector<Viec> bang_arm(double cham) {
    double nhan = ARM_CHAM_HON_LAPTOP * cham;
    return {
        {"Loc khung + can", (LOC_KHUNG_MS + 2 * CAN_MAT_MS) * nhan, 10},
        {"So voi 5 nguoi", 2 * SO_SANH_MS * nhan, 15},
    };
}


int sc_main(int, char*[]) {
    // Một lượt có 2 mặt: DPU tìm mặt 1 lần rồi đổi số 2 lần. ARM lọc khung + căn 2 mặt, rồi so 2 mặt.
    // Mỗi bộ xử lý thử RIÊNG, mọi việc giao cùng lúc. Chưa nối DPU với ARM.
    std::vector<int> viec_dpu = {0, 1, 1};
    std::vector<int> viec_arm = {0, 1};

    // DPU B512 làm 512 phép tính mỗi nhịp, B1152 làm 1152. Đây là hai cỡ plan đang nhắm.
    BoThu b512("DPU_B512_300MHz", bang_dpu(512, 300, 1), viec_dpu);
    BoThu b512_xau("DPU_B512_300MHz_xau_nhat", bang_dpu(512, 300, XAU_NHAT), viec_dpu);
    BoThu b1152("DPU_B1152_275MHz", bang_dpu(1152, 275, 1), viec_dpu);
    BoThu b1152_xau("DPU_B1152_275MHz_xau_nhat", bang_dpu(1152, 275, XAU_NHAT), viec_dpu);
    BoThu arm("ARM_1_nhan", bang_arm(1), viec_arm);
    BoThu arm_xau("ARM_1_nhan_xau_nhat", bang_arm(XAU_NHAT), viec_arm);

    sc_start();  // sáu bộ chạy cùng lúc trong một lần giả lập

    bool dung = true;
    for (BoThu* b : {&b512, &b512_xau, &b1152, &b1152_xau, &arm, &arm_xau}) dung = b->in() && dung;

    std::cout << (dung ? "\nDAT: khoi gia lap xep hang va tinh gio dung\n" : "\nCHUA DAT\n");
    return dung ? 0 : 1;
}
