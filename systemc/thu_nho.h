// KHỐI THU NHỎ HÌNH còn một nửa, mô phỏng bằng SystemC. Cùng công thức với thu_nho trong
// python/theo_doi.py: trộn 5 cột, rồi 5 hàng, theo tỉ lệ 1-4-6-4-1, và chỉ giữ lại một nửa số điểm.

#pragma once

#include "chung.h"

// Soi gương ở mép hình: hàng -1 lấy hàng 1, hàng -2 lấy hàng 2. Mép bên kia cũng vậy.
int soi_guong(int i, int n) {
    if (i < 0) return -i;
    if (i >= n) return 2 * n - 2 - i;
    return i;
}

int tron_5(int a, int b, int c, int d, int e) { return a + 4 * b + 6 * c + 4 * d + e; }

// template: viết khối một lần, lúc dùng mới cho biết cỡ hình. W là số cột, H là số hàng, đều phải chẵn.
template <int W, int H>
SC_MODULE(KhoiThuNho) {
    sc_fifo_in<Byte> vao;
    sc_fifo_out<Byte> ra;
    std::vector<Byte> hinh_nho;   // trên mạch thật là phần ghi hình nhỏ ra RAM

    // Chỉ nhớ 5 hàng đã trộn cột, không nhớ cả hình. Mỗi số tối đa 255 x 16 = 4080, tức 12 bit.
    int hang[5][W / 2];

    void chay() {
        int diem[5] = {0, 0, 0, 0, 0};   // 5 điểm vừa tới của hàng đang đọc, để vòng tròn: cột x nằm ở ô x % 5
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                diem[x % 5] = vao.read();
                wait(NHIP_NS, SC_NS);    // mỗi nhịp 1 điểm

                // Trộn 5 cột quanh cột giua. Phải chờ tới cột giua + 2 mới đủ số.
                // Cột cuối cùng không có cột + 2, nên tính ngay khi hết hàng.
                int giua = x == W - 1 ? W - 2 : x - 2;
                if (giua < 0 || giua % 2 != 0) continue;    // continue: bỏ qua, sang điểm kế tiếp
                int c[5];
                for (int k = 0; k < 5; k++) c[k] = diem[soi_guong(giua + k - 2, W) % 5];
                hang[y % 5][giua / 2] = tron_5(c[0], c[1], c[2], c[3], c[4]);

                // Rồi trộn 5 hàng quanh hàng giữa, cách làm y như trên.
                int giua_y = y == H - 1 ? H - 2 : y - 2;
                if (giua_y < 0 || giua_y % 2 != 0) continue;
                for (int k = 0; k < 5; k++) c[k] = hang[soi_guong(giua_y + k - 2, H) % 5][giua / 2];
                // Tổng tỉ lệ là 256. >> 8 là chia 256, cộng 128 trước để làm tròn.
                Byte nho = (tron_5(c[0], c[1], c[2], c[3], c[4]) + 128) >> 8;
                hinh_nho.push_back(nho);
                ra.write(nho);
            }
        }
    }
    SC_CTOR(KhoiThuNho) { SC_THREAD(chay); }
};
