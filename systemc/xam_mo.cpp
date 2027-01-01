// KHỐI ĐỔI XÁM + LÀM MỜ, mô phỏng bằng SystemC. Cùng công thức với python/khoi_anh.py.
//
//   KhoiDoc --(điểm màu)--> KhoiDoiXam --(điểm xám)--> KhoiLamMo --(điểm mờ)--> KhoiNhan
//
// Bốn khối chạy CÙNG LÚC như một dây chuyền: khối trước làm xong điểm nào thì chuyền ngay
// điểm đó cho khối sau, không đợi xong cả tấm ảnh. Đây là cách FPGA chạy nhanh.
//
// Cần có dữ liệu mẫu trước:  .venv\Scripts\python.exe python\do_khoi.py
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "g++ -O2 systemc/xam_mo.cpp -o /tmp/xam_mo -lsystemc && /tmp/xam_mo"

#include "chung.h"   // các phần dùng chung, có cả khối 1 (KhoiDoc), nằm cùng thư mục này


// Công thức cho MỘT điểm ảnh, giống hệt dòng "tong = ..." trong Python.
Byte tinh_xam(int xanh_duong, int xanh_la, int mau_do) {
    return (xanh_duong * 3735 + xanh_la * 19235 + mau_do * 9798 + 16384) >> 15;
}


// Khối 2: điểm màu thành điểm xám.
SC_MODULE(KhoiDoiXam) {
    sc_fifo_in<unsigned> vao;
    sc_fifo_out<Byte> ra;
    std::vector<Byte> dau_do;  // chép lại kết quả để kiểm tra, mạch thật không có phần này

    void chay() {
        while (true) {
            unsigned mau = vao.read();
            wait(NHIP_NS, SC_NS);
            // & 255 là lấy 8 bit cuối, tức tách từng màu ra.
            Byte xam = tinh_xam(mau & 255, mau >> 8 & 255, mau >> 16 & 255);
            dau_do.push_back(xam);  // push_back: thêm vào cuối, giống append
            ra.write(xam);
        }
    }
    SC_CTOR(KhoiDoiXam) { SC_THREAD(chay); }
};


// Khối 3: làm mờ bằng ô 3 x 3 (1 2 1 / 2 4 2 / 1 2 1, chia 16).
SC_MODULE(KhoiLamMo) {
    sc_fifo_in<Byte> vao;
    sc_fifo_out<Byte> ra;

    // Điểm ảnh tới lần lượt từng hàng, mà ô 3 x 3 cần 3 hàng. Nên phải nhớ 2 hàng trước đó.
    // Chỉ tốn 2 x 640 byte, trên FPGA sẽ nằm trong BRAM. Nhớ cả ảnh thì tốn 307.200 byte.
    Byte hang_truoc[RONG];   // hàng y - 1
    Byte hang_truoc_nua[RONG];  // hàng y - 2

    void chay() {
        // Muốn tính một điểm thì phải chờ điểm bên phải và hàng bên dưới nó tới.
        // Vì vậy kết quả ra trễ 1 hàng và 1 cột: lúc đọc điểm (y, x) thì tính điểm (y-1, x-1).
        // Cũng vì vậy hai vòng lặp chạy thêm 1 lượt (<= thay vì <) để tính nốt phần cuối.
        for (int y = 0; y <= CAO; y++) {
            int cot_trai = 0, cot_giua = 0;  // tổng của hai cột vừa đi qua

            for (int x = 0; x <= RONG; x++) {
                int cot_phai = 0;  // tổng của cột đang xét: trên + 2 x giữa + dưới

                if (x < RONG) {
                    int tren = hang_truoc_nua[x];
                    int giua = hang_truoc[x];
                    int duoi = y < CAO ? vao.read() : tren;  // hết ảnh: soi gương, dưới = trên
                    if (y == 1) tren = duoi;                 // hàng đầu tiên: trên = dưới
                    // "a ? b : c" nghĩa là: nếu a đúng thì lấy b, sai thì lấy c.
                    cot_phai = tren + 2 * giua + duoi;

                    // Đẩy các hàng lùi lại một bậc, chuẩn bị cho hàng kế tiếp.
                    hang_truoc_nua[x] = giua;
                    hang_truoc[x] = duoi;
                } else {
                    cot_phai = cot_trai;       // mép phải: soi gương, phải = trái
                }
                if (x == 1) cot_trai = cot_phai;  // mép trái: trái = phải

                wait(NHIP_NS, SC_NS);
                if (y > 0 && x > 0) {          // && nghĩa là "và"
                    ra.write((cot_trai + 2 * cot_giua + cot_phai + 8) >> 4);
                }
                cot_trai = cot_giua;           // trượt ô 3 x 3 sang phải một cột
                cot_giua = cot_phai;
            }
        }
    }
    SC_CTOR(KhoiLamMo) {
        // Xóa hai hàng về 0, kẻo chứa số rác lúc mới bật.
        for (int x = 0; x < RONG; x++) hang_truoc[x] = hang_truoc_nua[x] = 0;
        SC_THREAD(chay);
    }
};


// Khối 4: nhận kết quả và ghi lại giờ.
SC_MODULE(KhoiNhan) {
    sc_fifo_in<Byte> vao;
    std::vector<Byte> anh;
    sc_time diem_dau, diem_cuoi;  // giờ giả lập lúc nhận điểm đầu tiên và điểm cuối cùng

    void chay() {
        while (true) {
            anh.push_back(vao.read());
            diem_cuoi = sc_time_stamp();
            if (anh.size() == 1) diem_dau = diem_cuoi;
        }
    }
    SC_CTOR(KhoiNhan) { SC_THREAD(chay); }
};


// argv[1] là thư mục dữ liệu, không ghi thì dùng data/mau.
int sc_main(int argc, char* argv[]) {
    std::string thu_muc = argc > 1 ? argv[1] : "data/mau";

    sc_fifo<unsigned> day_mau(4);   // ba hàng đợi nối bốn khối, mỗi hàng đợi chứa 4 điểm
    sc_fifo<Byte> day_xam(4);
    sc_fifo<Byte> day_mo(4);

    KhoiDoc doc("doc");
    KhoiDoiXam doi_xam("doi_xam");
    KhoiLamMo lam_mo("lam_mo");
    KhoiNhan nhan("nhan");

    doc.anh = doc_file(thu_muc + "/doi_xam.vao.bin", SO_DIEM * 3);
    doc.ra(day_mau);      doi_xam.vao(day_mau);
    doi_xam.ra(day_xam);  lam_mo.vao(day_xam);
    lam_mo.ra(day_mo);    nhan.vao(day_mo);

    sc_start();  // chạy tới khi không còn điểm ảnh nào

    bool xam_dung = so_sanh("Doi xam", doi_xam.dau_do, doc_file(thu_muc + "/doi_xam.ra.bin", SO_DIEM));
    bool mo_dung = so_sanh("Lam mo ", nhan.anh, doc_file(thu_muc + "/lam_mo.ra.bin", SO_DIEM));

    std::cout << "Diem dau tien ra luc: " << nhan.diem_dau << "\n";
    std::cout << "Xong ca anh luc     : " << nhan.diem_cuoi << "\n";
    std::cout << (xam_dung && mo_dung ? "DAT: giong het Python\n" : "CHUA DAT\n");
    return xam_dung && mo_dung ? 0 : 1;  // 0 là đạt, 1 là có lỗi
}
