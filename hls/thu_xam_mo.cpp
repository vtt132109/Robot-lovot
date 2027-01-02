// BÀI THỬ cho hls/xam_mo.cpp. Phần này chỉ chạy trên laptop, không đưa lên FPGA.
//
// Ảnh mẫu thì so với kết quả của Python (data/mau). Các ảnh tự tạo thì so với cách tính thẳng
// ở dưới: với mỗi điểm, lấy đủ 9 điểm quanh nó, không dùng hàng đợi hay nhớ hàng.
// argv[1]: thư mục dữ liệu mẫu. argv[2] = "mot": chỉ thử ảnh mẫu (giả lập mạch rất chậm).

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "xam_mo.h"

typedef std::vector<unsigned char> Anh;   // vector: mảng dài bao nhiêu cũng được


static Anh doc_file(const std::string& ten, size_t so_byte) {
    Anh a(so_byte);
    FILE* f = fopen(ten.c_str(), "rb");   // rb: mở để đọc từng byte
    if (!f || fread(a.data(), 1, so_byte, f) != so_byte) {
        printf("Khong doc duoc %s\n", ten.c_str());
        exit(1);
    }
    fclose(f);
    return a;
}


static int soi_guong(int i, int n) {      // ra ngoài mép thì quay ngược lại: -1 thành 1, n thành n-2
    return i < 0 ? -i : i >= n ? 2 * n - 2 - i : i;
}


static Anh tinh_thang(const Anh& mau) {
    std::vector<int> xam(SO_DIEM);
    for (int i = 0; i < SO_DIEM; i++)
        xam[i] = (mau[3 * i] * 3735 + mau[3 * i + 1] * 19235 + mau[3 * i + 2] * 9798 + 16384) >> 15;

    Anh mo(SO_DIEM);
    const int he_so[3] = {1, 2, 1};
    for (int y = 0; y < CAO; y++)
        for (int x = 0; x < RONG; x++) {
            int tong = 8;                 // cộng trước một nửa của 16 để làm tròn
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++)
                    tong += he_so[dy + 1] * he_so[dx + 1]
                            * xam[soi_guong(y + dy, CAO) * RONG + soi_guong(x + dx, RONG)];
            mo[y * RONG + x] = tong >> 4;
        }
    return mo;
}


static Anh chay_khoi(const Anh& mau) {
    std::vector<Tu> vao(SO_TU_VAO), ra(SO_TU_RA);
    for (size_t i = 0; i < mau.size(); i++) vao[i / 8].range(i % 8 * 8 + 7, i % 8 * 8) = mau[i];
    xam_mo(vao.data(), ra.data());
    Anh mo(SO_DIEM);
    for (int i = 0; i < SO_DIEM; i++) mo[i] = ra[i / 8].range(i % 8 * 8 + 7, i % 8 * 8).to_uint();
    return mo;
}


static int dem_lech(const Anh& a, const Anh& b) {
    int lech = 0;
    for (size_t i = 0; i < a.size(); i++) lech += a[i] != b[i];
    return lech;
}


int main(int argc, char* argv[]) {
    std::string thu_muc = argc > 1 ? argv[1] : "data/mau";
    bool mot_anh = argc > 2 && !strcmp(argv[2], "mot");

    Anh mau = doc_file(thu_muc + "/doi_xam.vao.bin", SO_DIEM * 3);
    Anh python = doc_file(thu_muc + "/lam_mo.ra.bin", SO_DIEM);
    Anh mo = chay_khoi(mau);
    int hong = dem_lech(mo, python);
    printf("Anh mau, so voi Python: %d/%d diem lech\n", hong, SO_DIEM);

    if (!mot_anh) {
        // Cố tình sửa sai 1 điểm trong đáp án, xem phép so sánh có phát hiện không.
        python[12345] ^= 1;               // ^= 1 là lật bit cuối cùng
        int bat = dem_lech(mo, python);
        printf("Sua sai 1 diem trong dap an: phat hien them %d diem\n", bat - hong);
        hong += bat - hong != 1;

        const char* ten[] = {"ngau nhien", "trang het", "den het", "soc doc", "soc ngang", "o co", "doc dan"};
        srand(1);                         // cố định số ngẫu nhiên, để lần nào cũng thử như nhau
        for (int loai = 0; loai < 7; loai++) {
            Anh a(SO_DIEM * 3);
            for (int i = 0; i < SO_DIEM * 3; i++) {
                int x = i / 3 % RONG, y = i / 3 / RONG;
                int gia_tri[] = {rand() & 255, 255, 0, x % 2 * 255, y % 2 * 255, (x + y) % 2 * 255, (x + y + i % 3 * 40) & 255};
                a[i] = gia_tri[loai];
            }
            int lech = dem_lech(chay_khoi(a), tinh_thang(a));
            printf("Anh %s: %d diem lech\n", ten[loai], lech);
            hong += lech;
        }
    }
    printf(hong ? "CHUA DAT\n" : "DAT: giong het\n");
    return hong != 0;                     // trả về 0 thì Vitis HLS mới coi là đạt
}
