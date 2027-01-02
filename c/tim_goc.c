// KHỐI TÌM GÓC FAST viết bằng C. Cùng công thức với python/tim_goc.py,
// cùng cách nhớ 6 hàng ảnh với systemc/tim_goc.cpp. Đọc hai file đó trước.
//
// Hàm tim_goc chỉ dùng số nguyên, mảng cố định, vòng lặp có giới hạn,
// để sau này đưa lên FPGA bằng Vitis HLS được.
//
// Cần có dữ liệu mẫu trước:  .venv\Scripts\python.exe python\tim_goc.py
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "gcc -O3 c/tim_goc.c -o /tmp/tim_goc_c && /tmp/tim_goc_c"

#include "chung.h"   // các phần dùng chung: kiểu Byte, đọc file, so sánh, đo giờ

#define W 752        // cỡ hình của bộ EuRoC
#define H 480
#define SO_HINH 7    // python/tim_goc.py lưu 7 hình
#define NGUONG 10    // phải sáng hơn hoặc tối hơn QUÁ 10 mức
#define VIEN 3       // 3 hàng, 3 cột sát mép không xét

// 16 điểm của vòng tròn: lệch ngang và lệch dọc so với tâm. Giống bảng VONG trong Python.
static const int VONG_X[16] = {0, 1, 2, 3, 3, 3, 2, 1, 0, -1, -2, -3, -3, -3, -2, -1};
static const int VONG_Y[16] = {3, 3, 2, 1, 0, -1, -2, -3, -3, -3, -2, -1, 0, 1, 2, 3};

// "static" là hàm chỉ dùng trong file này. "a ? b : c": nếu a đúng thì lấy b, sai thì lấy c.
static int nho_hon(int a, int b) { return a < b ? a : b; }
static int lon_hon(int a, int b) { return a > b ? a : b; }


// Độ rõ của điểm nằm giữa ô 7 x 7. Trả về 0 nếu không phải góc.
static Byte do_ro(const Byte o[7][7]) {
    // Đoạn 9 điểm nào cũng chứa ít nhất một trong hai điểm đối diện nhau trên vòng. Cả hai gần bằng tâm thì chắc chắn
    // không phải góc, khỏi tính tiếp. Xét 2 đôi: trên - dưới, trái - phải. Kết quả không đổi, chỉ nhanh hơn trên ARM.
    for (int k = 0; k < 8; k += 4)
        if (abs(o[3 + VONG_Y[k]][3 + VONG_X[k]] - o[3][3]) <= NGUONG && abs(o[3 - VONG_Y[k]][3 - VONG_X[k]] - o[3][3]) <= NGUONG)
            return 0;
    // Chép thêm 8 số đầu vào cuối danh sách (16 + 8 = 24), để đoạn 9 điểm đi hết vòng vẫn liền nhau.
    int lech[24], nho[24], lon[24];
    for (int i = 0; i < 24; i++) {
        int k = i % 16;       // % là lấy phần dư: 16 thành 0, 17 thành 1...
        lech[i] = nho[i] = lon[i] = o[3 + VONG_Y[k]][3 + VONG_X[k]] - o[3][3];
    }
    // Gộp 2 số liền nhau, rồi 4, rồi 8. Xong thì nho[i] là số nhỏ nhất trong 8 số bắt đầu từ i.
    for (int buoc = 1; buoc <= 4; buoc *= 2) {
        for (int i = 0; i < 24 - buoc; i++) {
            nho[i] = nho_hon(nho[i], nho[i + buoc]);
            lon[i] = lon_hon(lon[i], lon[i + buoc]);
        }
    }
    int ro = 0;
    for (int i = 0; i < 16; i++) {                  // 16 chỗ có thể bắt đầu một đoạn 9 điểm
        int sang = nho_hon(nho[i], lech[i + 8]);    // thêm số thứ 9: cả 9 điểm đều sáng hơn chừng này
        int toi = -lon_hon(lon[i], lech[i + 8]);    // cả 9 điểm đều tối hơn chừng này
        ro = lon_hon(ro, lon_hon(sang, toi));
    }
    return ro > NGUONG ? ro - 1 : 0;
}


// Cả khối. Đầu vào: hình xám. Đầu ra: bảng độ rõ cùng cỡ, 0 là không phải góc.
void tim_goc(const Byte hinh[W * H], Byte ra[W * H]) {
    // "= {0}" là cho tất cả bằng 0 lúc đầu, kẻo chứa số rác.
    Byte hang[6][W] = {0};       // 6 hàng ảnh vừa đi qua, hang[0] là cũ nhất
    Byte hang_ro[2][W] = {0};    // 2 hàng độ rõ vừa tính
    Byte o[7][7] = {0};          // ô 7 x 7 đang xét, trượt dần sang phải
    Byte r[3][3] = {0};          // ô 3 x 3 độ rõ

    // Kết quả ra trễ 4 hàng và 4 cột, nên hai vòng lặp chạy thêm 4 lượt để tính nốt phần cuối.
    for (int y = 0; y < H + 4; y++) {
        for (int x = 0; x < W + 4; x++) {
            Byte moi = y < H && x < W ? hinh[y * W + x] : 0;    // && nghĩa là "và"

            // Trượt ô 7 x 7 sang phải một cột, rồi lấp cột mới: 6 điểm đã nhớ và điểm vừa tới.
            for (int i = 0; i < 7; i++) {
                for (int j = 0; j < 6; j++) o[i][j] = o[i][j + 1];
                o[i][6] = i == 6 ? moi : x < W ? hang[i][x] : 0;
            }
            // Đẩy các hàng lùi lại một bậc. o[i + 1][6] chính là điểm của hàng kế tiếp.
            if (x < W)
                for (int i = 0; i < 6; i++) hang[i][x] = o[i + 1][6];

            int cy = y - 3, cx = x - 3;             // tâm ô 7 x 7
            if (cy < 0 || cx < 0) continue;         // || nghĩa là "hoặc". continue: sang điểm kế tiếp
            int xet = cy >= VIEN && cy < H - VIEN && cx >= VIEN && cx < W - VIEN;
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
            int giu = 1;
            for (int i = 0; i < 3; i++)
                for (int j = 0; j < 3; j++)
                    if ((i != 1 || j != 1) && r[i][j] >= r[1][1]) giu = 0;
            ra[(cy - 1) * W + cx - 1] = giu ? r[1][1] : 0;
        }
    }
}


// ----- Từ đây trở xuống chỉ để kiểm tra và đo giờ, không đưa lên FPGA. -----

#ifndef GOP   // ghép vào c/tu_di.c (gcc có -DGOP) thì bỏ phần kiểm tra này, vì một chương trình chỉ được có một main

// Để các mảng lớn ở ngoài hàm, vì để trong hàm có thể tràn bộ nhớ tạm (stack).
static Byte hinh[W * H], ra[W * H], ra_python[W * H];


int main(void) {
    int dat = 1;
    for (int so = 0; so < SO_HINH; so++) {
        char ten[50];
        snprintf(ten, sizeof ten, "goc%d.vao.bin", so);    // điền số vào tên file
        doc_file("data/mau", ten, hinh, sizeof hinh);
        snprintf(ten, sizeof ten, "goc%d.ra.bin", so);
        doc_file("data/mau", ten, ra_python, sizeof ra_python);

        double bat_dau = bay_gio();
        for (int lan = 0; lan < SO_LAN; lan++) tim_goc(hinh, ra);
        double ms = (bay_gio() - bat_dau) / SO_LAN;

        snprintf(ten, sizeof ten, "Hinh %d, %.1f ms", so, ms);
        dat &= so_sanh(ten, ra, ra_python, W * H);
    }
    printf(dat ? "DAT: giong het Python\n" : "CHUA DAT\n");
    return dat ? 0 : 1;   // trả về 0 nghĩa là chương trình chạy tốt
}

#endif
