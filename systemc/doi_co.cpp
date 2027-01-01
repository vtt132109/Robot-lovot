// KHỐI ĐỔI CỠ ẢNH (thu nhỏ), mô phỏng bằng SystemC. Cùng công thức với python/khoi_anh.py.
//
//   KhoiDoc --(điểm màu 640x480)--> KhoiDoiCo --(điểm màu 320x240)--> KhoiNhanMau
//
// Mỗi điểm của ảnh mới được pha từ 4 điểm cũ nằm cạnh nhau (2 x 2).
//
// Cần có dữ liệu mẫu trước:  .venv\Scripts\python.exe python\do_khoi.py
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "g++ -O2 systemc/doi_co.cpp -o /tmp/doi_co -lsystemc && /tmp/doi_co"

#include "chung.h"

const int RONG_MOI = 320;
const int CAO_MOI = 240;

// Khối này chỉ THU NHỎ: mỗi điểm đọc vào thì nhiều nhất một điểm mới đi ra.
// Phóng to thì một điểm vào phải sinh ra nhiều điểm, cần viết khác.
// static_assert: sai điều kiện thì báo lỗi ngay lúc biên dịch.
static_assert(RONG_MOI < RONG && CAO_MOI < CAO, "Khoi nay chi thu nho anh");


SC_MODULE(KhoiDoiCo) {
    sc_fifo_in<unsigned> vao;
    sc_fifo_out<unsigned> ra;

    // Bốn điểm cũ nằm ở 2 hàng, nên chỉ cần nhớ 1 hàng trước đó: 640 điểm x 3 byte.
    unsigned hang_truoc[RONG];

    // Điểm mới thứ i nằm ở đâu trên ảnh cũ. Tính sẵn một lần, trên FPGA là bảng nhớ cố định,
    // nhờ vậy lúc chạy không phải làm phép chia (phép chia rất tốn mạch).
    int bang_x[RONG_MOI];
    int bang_y[CAO_MOI];

    // Giống hàm vi_tri trong Python. Kết quả đã nhân 2048 để giữ phần lẻ bằng số nguyên.
    int vi_tri(int i, int cu, int moi) {
        return (2 * i + 1) * cu * 2048 / (2 * moi) - 1024;
    }

    // Pha 4 điểm thành 1, cho một màu. "dich" là số bit cần dịch để lấy đúng màu đó.
    int pha(unsigned tren_trai, unsigned tren_phai, unsigned duoi_trai, unsigned duoi_phai,
            int le_x, int le_y, int dich) {
        // Gần điểm nào thì lấy điểm đó nhiều hơn. Hai hệ số luôn cộng lại bằng 2048.
        int tren = (tren_trai >> dich & 255) * (2048 - le_x) + (tren_phai >> dich & 255) * le_x;
        int duoi = (duoi_trai >> dich & 255) * (2048 - le_x) + (duoi_phai >> dich & 255) * le_x;
        // Đã nhân 2048 hai lần nên chia lại cho 2 mũ 22, cộng trước một nửa để làm tròn.
        return (tren * (2048 - le_y) + duoi * le_y + (1 << 21)) >> 22;
    }

    void chay() {
        int hang_moi = 0, cot_moi = 0;  // điểm mới đang chờ được tính

        for (int y = 0; y < CAO; y++) {
            unsigned tren_trai = 0, duoi_trai = 0;  // hai điểm của cột vừa đi qua

            for (int x = 0; x < RONG; x++) {
                unsigned duoi_phai = vao.read();       // điểm vừa tới luôn là góc dưới bên phải
                unsigned tren_phai = hang_truoc[x];    // điểm ngay phía trên nó
                hang_truoc[x] = duoi_phai;             // nhớ lại cho hàng kế tiếp
                wait(NHIP_NS, SC_NS);

                // >> 11 là chia 2048, lấy phần nguyên: vị trí của điểm trên bên trái.
                // Điểm vừa tới là góc dưới phải, nên nó phải nằm sau vị trí đó đúng 1 ô.
                if (hang_moi < CAO_MOI && y == (bang_y[hang_moi] >> 11) + 1
                                       && x == (bang_x[cot_moi] >> 11) + 1) {
                    int le_x = bang_x[cot_moi] & 2047;   // & 2047: lấy phần lẻ
                    int le_y = bang_y[hang_moi] & 2047;
                    unsigned mau = 0;
                    for (int dich = 0; dich < 24; dich += 8) {  // 0, 8, 16: ba màu
                        mau |= pha(tren_trai, tren_phai, duoi_trai, duoi_phai, le_x, le_y, dich) << dich;
                    }
                    ra.write(mau);

                    cot_moi++;                    // chuyển sang điểm mới kế tiếp
                    if (cot_moi == RONG_MOI) {    // hết hàng thì xuống hàng mới
                        cot_moi = 0;
                        hang_moi++;
                    }
                }
                tren_trai = tren_phai;            // trượt ô 2 x 2 sang phải một cột
                duoi_trai = duoi_phai;
            }
        }
    }

    SC_CTOR(KhoiDoiCo) {
        for (int x = 0; x < RONG; x++) hang_truoc[x] = 0;
        for (int i = 0; i < RONG_MOI; i++) bang_x[i] = vi_tri(i, RONG, RONG_MOI);
        for (int i = 0; i < CAO_MOI; i++) bang_y[i] = vi_tri(i, CAO, CAO_MOI);
        SC_THREAD(chay);
    }
};


// Nhận điểm màu, tách lại thành 3 số liền nhau cho giống file của Python.
SC_MODULE(KhoiNhanMau) {
    sc_fifo_in<unsigned> vao;
    std::vector<Byte> anh;
    sc_time diem_dau, diem_cuoi;

    void chay() {
        while (true) {
            unsigned mau = vao.read();
            diem_cuoi = sc_time_stamp();
            if (anh.empty()) diem_dau = diem_cuoi;  // empty: danh sách còn rỗng
            for (int dich = 0; dich < 24; dich += 8) anh.push_back(mau >> dich & 255);
        }
    }
    SC_CTOR(KhoiNhanMau) { SC_THREAD(chay); }
};


// argv[1] là thư mục dữ liệu, không ghi thì dùng data/mau.
int sc_main(int argc, char* argv[]) {
    std::string thu_muc = argc > 1 ? argv[1] : "data/mau";

    sc_fifo<unsigned> day_vao(4);
    sc_fifo<unsigned> day_ra(4);

    KhoiDoc doc("doc");
    KhoiDoiCo doi_co("doi_co");
    KhoiNhanMau nhan("nhan");

    doc.anh = doc_file(thu_muc + "/doi_co.vao.bin", SO_DIEM * 3);
    doc.ra(day_vao);     doi_co.vao(day_vao);
    doi_co.ra(day_ra);   nhan.vao(day_ra);

    sc_start();

    bool dung = so_sanh("Doi co", nhan.anh, doc_file(thu_muc + "/doi_co.ra.bin", RONG_MOI * CAO_MOI * 3));
    std::cout << "Diem dau tien ra luc: " << nhan.diem_dau << "\n";
    std::cout << "Xong ca anh luc     : " << nhan.diem_cuoi << "\n";
    std::cout << (dung ? "DAT: giong het Python\n" : "CHUA DAT\n");
    return dung ? 0 : 1;
}
