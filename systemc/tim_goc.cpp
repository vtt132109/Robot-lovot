// BƯỚC N3: khối tìm góc FAST, mô phỏng bằng SystemC. Cùng công thức với python/tim_goc.py, đọc file đó trước.
//
//   DocXam --(điểm xám)--> KhoiTimGoc --(độ rõ, 0 là không phải góc)--> NhanGoc
//
// Hình đi qua từng điểm một, mỗi nhịp 1 điểm. Khối chỉ nhớ 6 hàng cũ, cộng hàng đang tới là đủ 7 hàng
// cho vòng tròn bán kính 3. Thêm 2 hàng độ rõ để lọc trong ô 3 x 3. Không nhớ cả hình.
//
// Cần có dữ liệu mẫu trước:  .venv\Scripts\python.exe python\tim_goc.py
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "g++ -O2 systemc/tim_goc.cpp -o /tmp/tim_goc -lsystemc && /tmp/tim_goc"

#include <algorithm>   // std::min, std::max: số nhỏ hơn, số lớn hơn
#include <cstring>     // memset: điền một số vào cả mảng

#include "chung.h"   // các phần dùng chung: kiểu Byte, độ dài một nhịp, đọc file, so sánh

const int W = 752, H = 480;   // cỡ hình của bộ EuRoC
const int SO_HINH = 7;        // python/tim_goc.py lưu 7 hình
const int NGUONG = 10;        // phải sáng hơn hoặc tối hơn QUÁ 10 mức
const int VIEN = 3;           // 3 hàng, 3 cột sát mép không xét

// 16 điểm của vòng tròn: lệch ngang và lệch dọc so với tâm. Giống bảng VONG trong Python.
const int VONG_X[16] = {0, 1, 2, 3, 3, 3, 2, 1, 0, -1, -2, -3, -3, -3, -2, -1};
const int VONG_Y[16] = {3, 3, 2, 1, 0, -1, -2, -3, -3, -3, -2, -1, 0, 1, 2, 3};


// Độ rõ của điểm nằm giữa ô 7 x 7. Trả về 0 nếu không phải góc.
Byte do_ro(const Byte o[7][7]) {
    // Chép thêm 8 số đầu vào cuối danh sách (16 + 8 = 24), để đoạn 9 điểm đi hết vòng vẫn liền nhau.
    int lech[24], nho[24], lon[24];
    for (int i = 0; i < 24; i++) {
        int k = i % 16;       // % là lấy phần dư: 16 thành 0, 17 thành 1...
        lech[i] = nho[i] = lon[i] = o[3 + VONG_Y[k]][3 + VONG_X[k]] - o[3][3];
    }
    // Gộp 2 số liền nhau, rồi 4, rồi 8. Xong thì nho[i] là số nhỏ nhất trong 8 số bắt đầu từ i.
    for (int buoc = 1; buoc <= 4; buoc *= 2) {
        for (int i = 0; i < 24 - buoc; i++) {
            nho[i] = std::min(nho[i], nho[i + buoc]);
            lon[i] = std::max(lon[i], lon[i + buoc]);
        }
    }
    int ro = 0;
    for (int i = 0; i < 16; i++) {                      // 16 chỗ có thể bắt đầu một đoạn 9 điểm
        int sang = std::min(nho[i], lech[i + 8]);       // thêm số thứ 9: cả 9 điểm đều sáng hơn chừng này
        int toi = -std::max(lon[i], lech[i + 8]);       // cả 9 điểm đều tối hơn chừng này
        ro = std::max(ro, std::max(sang, toi));
    }
    return ro > NGUONG ? ro - 1 : 0;
}


// Khối chính.
SC_MODULE(KhoiTimGoc) {
    sc_fifo_in<Byte> vao;
    sc_fifo_out<Byte> ra;

    Byte hang[6][W];       // 6 hàng ảnh vừa đi qua, hang[0] là cũ nhất. Trên FPGA nằm trong BRAM
    Byte hang_ro[2][W];    // 2 hàng độ rõ vừa tính
    Byte o[7][7];          // ô 7 x 7 đang xét, trượt dần sang phải
    Byte r[3][3];          // ô 3 x 3 độ rõ

    // Xét điểm (y, x) thì phải chờ 3 hàng bên dưới và 3 cột bên phải tới. Lọc 3 x 3 phải chờ thêm 1.
    // Nên kết quả ra trễ 4 hàng và 4 cột, và hai vòng lặp phải chạy thêm 4 lượt để tính nốt phần cuối.
    void mot_hinh() {
        for (int y = 0; y < H + 4; y++) {
            for (int x = 0; x < W + 4; x++) {
                wait(NHIP_NS, SC_NS);                   // mỗi nhịp 1 điểm
                Byte moi = y < H && x < W ? vao.read() : 0;

                // Trượt ô 7 x 7 sang phải một cột, rồi lấp cột mới: 6 điểm đã nhớ và điểm vừa tới.
                for (int i = 0; i < 7; i++) {
                    for (int j = 0; j < 6; j++) o[i][j] = o[i][j + 1];
                    o[i][6] = i == 6 ? moi : x < W ? hang[i][x] : 0;
                }
                // Đẩy các hàng lùi lại một bậc. o[i + 1][6] chính là điểm của hàng kế tiếp.
                if (x < W)
                    for (int i = 0; i < 6; i++) hang[i][x] = o[i + 1][6];

                // Tâm ô 7 x 7 là điểm (cy, cx).
                int cy = y - 3, cx = x - 3;
                if (cy < 0 || cx < 0) continue;         // continue: bỏ qua, sang nhịp kế tiếp
                bool xet = cy >= VIEN && cy < H - VIEN && cx >= VIEN && cx < W - VIEN;
                Byte ro = xet ? do_ro(o) : 0;

                // Làm y như trên với ô 3 x 3 độ rõ.
                for (int i = 0; i < 3; i++) {
                    for (int j = 0; j < 2; j++) r[i][j] = r[i][j + 1];
                    r[i][2] = i == 2 ? ro : cx < W ? hang_ro[i][cx] : 0;
                }
                if (cx < W)
                    for (int i = 0; i < 2; i++) hang_ro[i][cx] = r[i + 1][2];

                // Tâm ô 3 x 3 là điểm (cy - 1, cx - 1). Chỉ giữ khi nó rõ hơn hẳn cả 8 điểm xung quanh.
                if (cy < 1 || cx < 1) continue;
                bool giu = true;
                for (int i = 0; i < 3; i++)
                    for (int j = 0; j < 3; j++)
                        if ((i != 1 || j != 1) && r[i][j] >= r[1][1]) giu = false;   // || nghĩa là "hoặc"
                ra.write(giu ? r[1][1] : 0);
            }
        }
    }
    // Chạy hết hình này tới hình khác, không xóa bộ nhớ ở giữa, như lúc chạy thật.
    void chay() { while (true) mot_hinh(); }

    SC_CTOR(KhoiTimGoc) {
        // memset: cho cả mảng bằng 0 lúc mới bật, kẻo chứa số rác.
        memset(hang, 0, sizeof hang);
        memset(hang_ro, 0, sizeof hang_ro);
        memset(o, 0, sizeof o);
        memset(r, 0, sizeof r);
        SC_THREAD(chay);
    }
};


SC_MODULE(DocXam) {           // đưa từng điểm xám vào, đóng vai RAM hoặc camera
    sc_fifo_out<Byte> ra;
    std::vector<Byte> hinh;
    void chay() {
        for (Byte d : hinh) { wait(NHIP_NS, SC_NS); ra.write(d); }   // lấy lần lượt từng điểm trong hình
    }
    SC_CTOR(DocXam) { SC_THREAD(chay); }
};

SC_MODULE(NhanGoc) {          // nhận kết quả, ghi lại giờ xong của từng hình
    sc_fifo_in<Byte> vao;
    std::vector<Byte> bang;
    std::vector<double> xong;   // tính bằng ms
    void chay() {
        while (true) {
            bang.push_back(vao.read());
            if (bang.size() % (W * H) == 0) xong.push_back(sc_time_stamp().to_seconds() * 1000);
        }
    }
    SC_CTOR(NhanGoc) { SC_THREAD(chay); }
};


int sc_main(int, char**) {
    sc_fifo<Byte> day_xam(4), day_goc(4);   // hai hàng đợi nối ba khối
    DocXam doc("doc");
    KhoiTimGoc tim_goc("tim_goc");
    NhanGoc nhan("nhan");
    doc.ra(day_xam);      tim_goc.vao(day_xam);
    tim_goc.ra(day_goc);  nhan.vao(day_goc);

    for (int so = 0; so < SO_HINH; so++) {  // nối 7 hình liền nhau thành một dòng dài
        std::vector<Byte> h = doc_file("data/mau/goc" + std::to_string(so) + ".vao.bin", W * H);
        doc.hinh.insert(doc.hinh.end(), h.begin(), h.end());
    }
    sc_start();   // chạy tới khi không còn điểm ảnh nào

    bool dat = nhan.xong.size() == SO_HINH;   // phải ra đủ 7 hình
    for (size_t so = 0; so < nhan.xong.size(); so++) {
        auto dau = nhan.bang.begin() + so * W * H;      // chỗ bắt đầu của hình này
        dat &= so_sanh("Hinh " + std::to_string(so), std::vector<Byte>(dau, dau + W * H),
                       doc_file("data/mau/goc" + std::to_string(so) + ".ra.bin", W * H));
    }
    if (dat) {
        // Số nhịp không đổi theo đồng hồ, nên ở 200 MHz thì thời gian còn một nửa.
        double ms = (nhan.xong.back() - nhan.xong.front()) / (SO_HINH - 1);
        std::cout << "Hinh dau xong luc " << nhan.xong[0] << " ms. Moi hinh " << ms * 1e6 / NHIP_NS << " nhip: "
                  << ms << " ms o 100 MHz, " << ms / 2 << " ms o 200 MHz\n";
    }
    std::cout << (dat ? "DAT: giong het Python\n" : "CHUA DAT\n");
    return dat ? 0 : 1;   // 0 là đạt, 1 là có lỗi
}
