// KHỐI ĐỔI CỠ ẢNH (thu nhỏ), mô phỏng bằng SystemC. Cùng công thức với python/khoi_anh.py.
//
//   KhoiDoc --(điểm màu 640x480)--> KhoiDoiCo --(điểm màu 320x240)--> KhoiNhanMau
//
// Mỗi điểm của ảnh mới được pha từ 4 điểm cũ nằm cạnh nhau (2 x 2).
//
// Cần có dữ liệu mẫu trước:  .venv\Scripts\python.exe python\do_khoi.py
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "g++ -O2 systemc/doi_co.cpp -o /tmp/doi_co -lsystemc && /tmp/doi_co"

#include "doi_co.h"   // KhoiDoiCo nằm trong đó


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
