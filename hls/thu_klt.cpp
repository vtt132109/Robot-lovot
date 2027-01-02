// Bài thử khối KLT cho FPGA: dùng dữ liệu mẫu của python/do_klt.py, phải giống hệt từng con số.
// argv[1]: thư mục dữ liệu. argv[2]: "mot" thì chỉ thử 48 điểm của cặp 2, vì giả lập mạch rất chậm.
#include "klt.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

static std::vector<unsigned char> doc(std::string ten) {
    FILE* f = fopen(ten.c_str(), "rb");
    if (!f) { printf("Thieu file %s. Chay python/do_klt.py truoc.\n", ten.c_str()); exit(1); }
    std::vector<unsigned char> d;
    int c;
    while ((c = fgetc(f)) != EOF) d.push_back(c);
    fclose(f);
    return d;
}

static int soi(int i, int n) { return i < 0 ? -i : i >= n ? 2 * n - 2 - i : i; }

static Tu ram[2 * TU_MOI_HINH], diem[TOI_DA], ra[TOI_DA * 3];

// Xếp 4 cỡ hình đã có viền vào RAM, bo là 0 hoặc 1.
static void xep(std::string dau, int bo) {
    unsigned char* p = (unsigned char*)(ram + bo * TU_MOI_HINH);
    for (int t = 0; t < SO_TANG; t++) {
        int w = W >> t, h = H >> t;
        std::vector<unsigned char> d = doc(dau + std::to_string(t) + ".bin");
        if ((int)d.size() != w * h) { printf("Sai co hinh\n"); exit(1); }
        for (int y = 0; y < h + 2 * LE; y++)
            for (int x = 0; x < w + 2 * LE; x++)
                p[(HANG_DAU[t] + y) * BYTE_HANG + x] = d[soi(y - LE, h) * w + soi(x - LE, w)];
    }
}

int main(int argc, char** argv) {
    std::string thu_muc = argc > 1 ? argv[1] : "mau";
    bool mot = argc > 2;
    int sai = 0;
    for (int cap = mot ? 2 : 0; cap < 3; cap++) {
        std::string dau = thu_muc + "/klt" + std::to_string(cap);
        int bo_truoc = cap % 2;                       // đổi chỗ hai bộ hình, để thử cả hai cách
        xep(dau + ".truoc", bo_truoc);
        xep(dau + ".nay", 1 - bo_truoc);
        std::vector<unsigned char> d = doc(dau + ".diem.bin"), r = doc(dau + ".ra.bin"), l = doc(dau + ".lan.bin");
        const int *dd = (int*)d.data(), *rr = (int*)r.data(), *ll = (int*)l.data();
        int n = d.size() / 8;
        if (n == 0 || n > TOI_DA || (int)r.size() != n * 24 || (int)l.size() != n * 32) { printf("Sai so diem\n"); return 1; }
        if (mot && n > 48) n = 48;
        for (int i = 0; i < n; i++) diem[i] = (ap_uint<32>(dd[i * 2 + 1]), ap_uint<32>(dd[i * 2]));

        klt(ram, ram, diem, ra, bo_truoc, 1 - bo_truoc, n);

        int lech = 0;
        for (int i = 0; i < n; i++) {
            ap_uint<64> them = ra[i * 3 + 2];
            for (int c = 0; c < 2; c++) {
                int x = ap_int<32>(ra[i * 3 + c](31, 0)), y = ap_int<32>(ra[i * 3 + c](63, 32));
                bool trong = x >= 0 && y >= 0 && x <= (W - 1) << 16 && y <= (H - 1) << 16;
                lech += (x != rr[i * 6 + c * 2]) + (y != rr[i * 6 + c * 2 + 1]);
                lech += (trong && them[32 + c]) != rr[i * 6 + 4 + c];
            }
            for (int k = 0; k < 8; k++) lech += (int)them(k * 4 + 3, k * 4) != ll[i * 8 + k];
        }
        printf("Cap %d: %d diem, %d so lech\n", cap, n, lech);
        sai += lech;
    }
    printf(sai ? "CHUA DAT\n" : "DAT: giong het Python\n");
    return sai != 0;
}
