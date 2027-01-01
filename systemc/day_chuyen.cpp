// CẢ DÂY CHUYỀN KHUÔN MẶT, mô phỏng bằng SystemC.
//
//   ảnh 640x480 -> đổi cỡ (FPGA) -> tìm mặt (DPU) -> lọc khung, căn mặt (ARM)
//               -> đổi từng mặt thành dãy số (DPU) -> so với 5 người (ARM)
//
// Câu hỏi cần trả lời: một lượt như vậy có xong trong 100 ms như plan không?
//
// Khối đổi cỡ chạy THẬT từng điểm ảnh. DPU và ARM chỉ giả lập thời gian, nên chương trình này
// không cho biết robot nhận ra ai. Chưa tính: đọc camera, Linux, và phần tự đi chạy cùng lúc.
//
// Cần có dữ liệu mẫu trước:  .venv\Scripts\python.exe python\do_khoi.py
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "g++ -O2 systemc/day_chuyen.cpp -o /tmp/day_chuyen -lsystemc && /tmp/day_chuyen"

#include "doi_co.h"
#include "gia_lap.h"
#include <algorithm>  // std::min: lấy số nhỏ hơn
#include <cmath>      // fabs: bỏ dấu âm của số lẻ
#include <cstdio>     // printf: in có căn cột

const double MUC_MS = 100;      // plan: mỗi lượt khuôn mặt tối đa 100 ms
const int MAT_TOI_DA = 2;       // plan: mỗi lượt chỉ nhận diện 2 mặt to nhất
const std::vector<int> SO_MAT = {0, 1, 2, 5};   // thử 4 lượt, mỗi lượt thấy bấy nhiêu mặt

// enum: đặt tên cho các số 0, 1, 2... Đây là số thứ tự của việc trong bảng DPU và bảng ARM.
enum { TIM_MAT, DOI_SO };
enum { LOC_KHUNG, CAN_MAT, SO_SANH };


// Một cách bố trí robot muốn thử.
struct CauHinh {
    std::string ten;
    int phep_moi_nhip;   // cỡ DPU
    double mhz;
    bool thu_nho;        // true: tìm mặt trên ảnh 320x240, false: trên ảnh 640x480
    double cham;         // 1 là bình thường, XAU_NHAT là trường hợp xấu
};


// Bộ nhớ chung (DDR): đưa ảnh vào khối đổi cỡ, và cất ảnh nhỏ nhận về.
SC_MODULE(KhoiBoNho) {
    sc_fifo_in<int> lenh;         // có số gửi tới là bắt đầu
    sc_fifo_out<int> xong;        // báo đã cất xong ảnh nhỏ
    sc_fifo_out<unsigned> ra;
    sc_fifo_in<unsigned> vao;
    std::vector<Byte> anh, anh_nho;
    double nhip_ns;

    void doc() {
        while (true) {
            lenh.read();
            for (int i = 0; i < SO_DIEM; i++) {
                wait(nhip_ns, SC_NS);
                ra.write(anh[3 * i] | anh[3 * i + 1] << 8 | anh[3 * i + 2] << 16);
            }
        }
    }
    void ghi() {
        while (true) {
            std::vector<Byte> moi;    // gom vào đây trước, đủ cả ảnh mới thay ảnh cũ,
                                      // kẻo bên kia đang xem thì ảnh bị xóa mất
            for (int i = 0; i < RONG_MOI * CAO_MOI; i++) {
                unsigned mau = vao.read();
                for (int dich = 0; dich < 24; dich += 8) moi.push_back(mau >> dich & 255);
            }
            anh_nho = moi;
            xong.write(1);
        }
    }
    SC_CTOR(KhoiBoNho) { SC_THREAD(doc); SC_THREAD(ghi); }
};


// Chương trình chính trên ARM: giao từng việc rồi đợi xong mới giao việc kế tiếp.
SC_MODULE(KhoiDieuKhien) {
    sc_fifo_out<int> giao_dpu, giao_arm, giao_doi_co;
    sc_fifo_in<int> dpu_xong, arm_xong, doi_co_xong;
    CauHinh ch;
    KhoiBoNho* bo_nho;             // dấu *: con trỏ, tức "địa chỉ" của khối bộ nhớ, để xem ảnh nhỏ
    std::vector<Byte> anh_dung;    // ảnh nhỏ của Python, để so
    std::vector<double> ms_moi_luot;
    bool anh_nho_dung = true;

    void lam_dpu(int viec) { giao_dpu.write(viec); dpu_xong.read(); }
    void lam_arm(int viec) { giao_arm.write(viec); arm_xong.read(); }

    void chay() {
        for (int so_mat : SO_MAT) {
            sc_time bat_dau = sc_time_stamp();

            if (ch.thu_nho) {
                giao_doi_co.write(1);
                doi_co_xong.read();
                if (bo_nho->anh_nho != anh_dung) anh_nho_dung = false;
            } else {
                // Không thu nhỏ thì FPGA vẫn phải đọc hết ảnh để đổi sang dạng số DPU cần.
                wait(SO_DIEM * NHIP_NS * ch.cham, SC_NS);
            }
            lam_dpu(TIM_MAT);
            lam_arm(LOC_KHUNG);    // không thấy mặt nào thì vẫn phải lọc mới biết

            int so_lam = std::min(so_mat, MAT_TOI_DA);
            for (int i = 0; i < so_lam; i++) lam_arm(CAN_MAT);
            for (int i = 0; i < so_lam; i++) lam_dpu(DOI_SO);
            for (int i = 0; i < so_lam; i++) lam_arm(SO_SANH);

            ms_moi_luot.push_back((sc_time_stamp() - bat_dau).to_seconds() * 1000);
        }
    }
    SC_CTOR(KhoiDieuKhien) { SC_THREAD(chay); }
};


// Mạng tìm mặt quét đều cả ảnh: ảnh nhỏ đi 4 lần thì số phép tính cũng ít đi 4 lần.
double ms_tim(const CauHinh& c) {
    double ti_le = c.thu_nho ? double(RONG_MOI * CAO_MOI) / SO_DIEM : 1;
    return ms_tim_mat(c.phep_moi_nhip, c.mhz) * ti_le * c.cham;
}
double ms_doi(const CauHinh& c) { return ms_doi_so(c.phep_moi_nhip, c.mhz) * c.cham; }


// Nối tất cả các khối của một robot lại với nhau.
struct Robot {
    CauHinh ch;
    sc_fifo<int> d1, d2, a1, a2, c1, c2;     // hàng đợi giao việc và báo xong
    sc_fifo<unsigned> mau_vao, mau_ra;       // dây chở điểm ảnh
    KhoiBoNho bo_nho;
    KhoiDoiCo doi_co;
    KhoiGiaLap dpu, arm;
    KhoiDieuKhien dieu_khien;

    Robot(CauHinh c, const std::vector<Byte>& anh, const std::vector<Byte>& anh_dung)
        : ch(c), mau_vao(4), mau_ra(4),
          bo_nho((c.ten + "_bo_nho").c_str()), doi_co((c.ten + "_doi_co").c_str()),
          dpu((c.ten + "_dpu").c_str(), {{"Tim mat", ms_tim(c)}, {"Doi so", ms_doi(c)}}),
          arm((c.ten + "_arm").c_str(), {{"Loc khung", LOC_KHUNG_MS * ARM_CHAM_HON_LAPTOP * c.cham},
                                         {"Can 1 mat", CAN_MAT_MS * ARM_CHAM_HON_LAPTOP * c.cham},
                                         {"So 1 mat", SO_SANH_MS * ARM_CHAM_HON_LAPTOP * c.cham}}),
          dieu_khien((c.ten + "_dieu_khien").c_str()) {
        KhoiDieuKhien& dk = dieu_khien;      // dấu &: tên gọi khác, ngắn hơn, của cùng một khối
        dk.giao_dpu(d1);     dpu.vao(d1);     dpu.ra(d2);       dk.dpu_xong(d2);
        dk.giao_arm(a1);     arm.vao(a1);     arm.ra(a2);       dk.arm_xong(a2);
        dk.giao_doi_co(c1);  bo_nho.lenh(c1); bo_nho.xong(c2);  dk.doi_co_xong(c2);
        bo_nho.ra(mau_vao);  doi_co.vao(mau_vao);
        doi_co.ra(mau_ra);   bo_nho.vao(mau_ra);
        bo_nho.anh = anh;
        bo_nho.nhip_ns = NHIP_NS * c.cham;
        dk.ch = c;
        dk.bo_nho = &bo_nho;                 // & ở đây là lấy địa chỉ
        dk.anh_dung = anh_dung;
    }

    // Cộng tay thời gian một lượt, để kiểm tra bản giả lập có bỏ sót việc nào không.
    double tinh_tay(int so_mat) {
        int n = std::min(so_mat, MAT_TOI_DA);
        double arm_ms = (LOC_KHUNG_MS + n * (CAN_MAT_MS + SO_SANH_MS)) * ARM_CHAM_HON_LAPTOP * ch.cham;
        return SO_DIEM * NHIP_NS * ch.cham / 1e6 + ms_tim(ch) + arm_ms + n * ms_doi(ch);
    }

    // In một dòng kết quả. Trả về true khi đủ lượt, đúng giờ và ảnh nhỏ giống hệt Python.
    bool in() {
        const std::vector<double>& ms = dieu_khien.ms_moi_luot;
        bool dung = ms.size() == SO_MAT.size() && dieu_khien.anh_nho_dung;
        double lau_nhat = 0;
        printf("%-24s", ch.ten.c_str());
        for (size_t i = 0; i < ms.size(); i++) {
            printf(" %7.1f", ms[i]);
            // Cho lệch 0,02 ms, vì điểm ảnh cuối ra sớm hoặc trễ vài nhịp.
            if (fabs(ms[i] - tinh_tay(SO_MAT[i])) > 0.02) dung = false;
            lau_nhat = std::max(lau_nhat, ms[i]);
        }
        printf("   %s\n", lau_nhat > MUC_MS ? "QUA MUC" : "kip");
        return dung;
    }
};


// argv[1] là thư mục dữ liệu, không ghi thì dùng data/mau.
int sc_main(int argc, char* argv[]) {
    std::string thu_muc = argc > 1 ? argv[1] : "data/mau";
    std::vector<Byte> anh = doc_file(thu_muc + "/doi_co.vao.bin", SO_DIEM * 3);
    std::vector<Byte> anh_dung = doc_file(thu_muc + "/doi_co.ra.bin", RONG_MOI * CAO_MOI * 3);

    // Tám robot chạy cùng lúc trong một lần giả lập, mỗi robot một cách bố trí.
    std::vector<CauHinh> cac_cau_hinh = {
        {"B512_640x480", 512, 300, false, 1},   {"B512_640x480_xau", 512, 300, false, XAU_NHAT},
        {"B512_320x240", 512, 300, true, 1},    {"B512_320x240_xau", 512, 300, true, XAU_NHAT},
        {"B1152_640x480", 1152, 275, false, 1}, {"B1152_640x480_xau", 1152, 275, false, XAU_NHAT},
        {"B1152_320x240", 1152, 275, true, 1},  {"B1152_320x240_xau", 1152, 275, true, XAU_NHAT},
    };
    std::vector<Robot*> cac_robot;
    // new: tạo một robot và giữ nó tới hết chương trình.
    for (const CauHinh& c : cac_cau_hinh) cac_robot.push_back(new Robot(c, anh, anh_dung));

    sc_start();

    printf("Mot luot mat bao nhieu ms (plan cho phep %.0f ms)\n%-24s", MUC_MS, "co DPU, anh tim mat");
    for (int n : SO_MAT) printf("  %d mat ", n);
    printf("\n");
    bool dung = true;
    for (Robot* r : cac_robot) dung = r->in() && dung;

    std::cout << (dung ? "DAT: day chuyen chay du viec, dung gio, anh nho giong het Python\n" : "CHUA DAT\n");
    return dung ? 0 : 1;
}
