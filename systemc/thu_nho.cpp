// BƯỚC K4: chạy thử khối thu nhỏ hình. Ba khối nối nhau, khối sau nhận ngay điểm của khối trước:
//
//   hình 752x480 --> 1/2 --> 1/4 --> 1/8
//
// Cần có dữ liệu mẫu trước:  .venv\Scripts\python.exe python\do_klt.py
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "g++ -O2 systemc/thu_nho.cpp -o /tmp/thu_nho -lsystemc && /tmp/thu_nho"

#include "thu_nho.h"

const int W = 752, H = 480;   // cỡ hình của bộ EuRoC

SC_MODULE(DocXam) {           // đưa từng điểm xám vào, đóng vai RAM
    sc_fifo_out<Byte> ra;
    std::vector<Byte> hinh;
    void chay() {
        for (Byte d : hinh) { wait(NHIP_NS, SC_NS); ra.write(d); }   // lấy lần lượt từng điểm trong hình
    }
    SC_CTOR(DocXam) { SC_THREAD(chay); }
};

SC_MODULE(DoBo) {             // nhận hình nhỏ nhất rồi bỏ, vì không còn khối nào cần
    sc_fifo_in<Byte> vao;
    sc_time xong;
    void chay() { while (true) { vao.read(); xong = sc_time_stamp(); } }
    SC_CTOR(DoBo) { SC_THREAD(chay); }
};

// argv[1]: cặp hình nào (0, 1 hoặc 2), không ghi thì là 0.
int sc_main(int argc, char* argv[]) {
    std::string dau = std::string("data/mau/klt") + (argc > 1 ? argv[1] : "0");
    sc_fifo<Byte> day0(4), day1(4), day2(4), day3(4);
    DocXam doc("doc");
    KhoiThuNho<W, H> nua("nua");
    KhoiThuNho<W / 2, H / 2> phan_tu("phan_tu");
    KhoiThuNho<W / 4, H / 4> phan_tam("phan_tam");
    DoBo bo("bo");

    doc.hinh = doc_file(dau + ".truoc0.bin", W * H);
    doc.ra(day0);  nua.vao(day0);
    nua.ra(day1);  phan_tu.vao(day1);
    phan_tu.ra(day2);  phan_tam.vao(day2);
    phan_tam.ra(day3);  bo.vao(day3);
    sc_start();

    bool dat = so_sanh("Hinh 1/2", nua.hinh_nho, doc_file(dau + ".truoc1.bin", W * H / 4));
    dat &= so_sanh("Hinh 1/4", phan_tu.hinh_nho, doc_file(dau + ".truoc2.bin", W * H / 16));
    dat &= so_sanh("Hinh 1/8", phan_tam.hinh_nho, doc_file(dau + ".truoc3.bin", W * H / 64));
    std::cout << "Xong ca 3 hinh luc: " << bo.xong << "\n";
    std::cout << (dat ? "DAT: giong het Python\n" : "CHUA DAT\n");
    return dat ? 0 : 1;
}
