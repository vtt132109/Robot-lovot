// BƯỚC K5 và K6: chạy khối dò điểm trên 3 cặp hình mẫu, so với Python, rồi in bảng thời gian.
//
// Cần có dữ liệu mẫu trước:  .venv\Scripts\python.exe python\do_klt.py
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "g++ -O2 systemc/klt.cpp -o /tmp/klt -lsystemc && /tmp/klt"

#include <cstdio>    // printf: in ra có căn cột
#include <memory>    // unique_ptr: giữ một khối được tạo lúc chạy, tự dọn khi xong

#include "klt.h"

const std::string THU_MUC = "data/mau/klt";

// Đọc file số nguyên 32 bit, dài bao nhiêu cũng được.
std::vector<int32_t> doc_so(std::string ten) {
    std::ifstream file(ten, std::ios::binary | std::ios::ate);   // ate: nhảy tới cuối file để biết độ dài
    if (!file) {
        std::cout << "Thieu file: " << ten << "\nChay python/do_klt.py truoc.\n";
        exit(1);
    }
    std::vector<int32_t> so(file.tellg() / 4);
    file.seekg(0);                                               // quay về đầu file rồi mới đọc
    file.read((char*)so.data(), so.size() * 4);
    return so;
}

void nap(KhoiKLT& k, std::string dau) {
    for (int t = 0; t < SO_TANG; t++) {
        int w = W >> t, h = H >> t;
        k.truoc[t] = {w, h, doc_file(dau + ".truoc" + std::to_string(t) + ".bin", w * h)};
        k.nay[t] = {w, h, doc_file(dau + ".nay" + std::to_string(t) + ".bin", w * h)};
    }
    std::vector<int32_t> d = doc_so(dau + ".diem.bin");
    for (size_t i = 0; i < d.size(); i += 2) k.diem.push_back({d[i], d[i + 1]});
}

// So từng con số với Python: vị trí dò tới, dò ngược, dò được hay không, và số lần dời ô.
bool kiem_tra(KhoiKLT& k, std::string dau, bool in_ra) {
    std::vector<int32_t> ra = doc_so(dau + ".ra.bin"), lan = doc_so(dau + ".lan.bin");
    size_t n = k.diem.size();
    if (n == 0 || ra.size() != n * 6 || lan.size() != n * 8) return false;
    int sai = 0;
    for (size_t i = 0; i < n; i++)
        for (int c = 0; c < 2; c++) {
            ViTri v = k.moi[c][i];
            bool trong = v.x >= 0 && v.y >= 0 && v.x <= (So)(W - 1) << BIT_VT && v.y <= (So)(H - 1) << BIT_VT;
            sai += v.x != ra[i * 6 + c * 2] || v.y != ra[i * 6 + c * 2 + 1];
            sai += (k.ro[c][i] && trong) != ra[i * 6 + 4 + c];
            // Python xếp số lần dời từ hình nhỏ nhất, ở đây tầng 0 là hình to nhất, nên phải đảo lại.
            for (int t = 0; t < SO_TANG; t++) sai += k.lan[c][t][i] != lan[i * 8 + c * 4 + SO_TANG - 1 - t];
        }
    if (in_ra || sai) std::cout << dau << ": " << n << " diem, " << sai << " so lech, phai lay lai vung anh "
              << k.so_lan_lay_lai << " lan\n";
    return sai == 0;
}

int sc_main(int, char**) {
    sc_set_time_resolution(1, SC_PS);
    const int CO[] = {1, 4, 8, 22};      // mỗi nhịp mấy điểm ảnh
    const double NHIP[] = {10, 5};       // 100 MHz và 200 MHz
    const int XEN[] = {1, 2, 3};         // làm xen kẽ mấy điểm

    // Tạo sẵn mọi trường hợp rồi cho chạy cùng lúc. Các khối không đụng nhau nên thời gian vẫn đúng.
    std::vector<std::unique_ptr<KhoiKLT>> khoi;
    for (int cap = 0; cap < 3; cap++)
        for (double ns : NHIP)
            for (int xen : XEN)
                for (int p : CO) {
                    CoMach c;
                    c.diem_moi_nhip = p;
                    c.nhip_ns = ns;
                    c.xen_ke = xen;
                    khoi.emplace_back(new KhoiKLT(sc_gen_unique_name("klt"), c));
                    nap(*khoi.back(), THU_MUC + std::to_string(cap));
                }
    const int SO_CO = khoi.size() / 3;   // mỗi cặp hình thử bao nhiêu cỡ mạch
    sc_start();

    bool dat = true;
    // Cỡ mạch nào cũng phải ra cùng kết quả, nên kiểm tra hết.
    for (size_t i = 0; i < khoi.size(); i++)
        dat &= kiem_tra(*khoi[i], THU_MUC + std::to_string(i / SO_CO), i % SO_CO == 0);
    std::cout << (dat ? "DAT: giong het Python\n\n" : "CHUA DAT\n\n");

    std::cout << "Thoi gian (ms) cho 200 diem, do toi va do nguoc. Xau nhat = nhan 1,65\n";
    printf("%-8s%-8s%-12s%8s%8s%8s%10s\n", "MHz", "xen ke", "diem/nhip", "cap 0", "cap 1", "cap 2", "xau nhat");
    for (int i = 0; i < SO_CO; i++) {
        double ms[3], lau = 0;
        for (int cap = 0; cap < 3; cap++) {
            KhoiKLT& k = *khoi[cap * SO_CO + i];
            ms[cap] = k.xong.to_seconds() * 1000 * 200 / k.diem.size();   // quy về 200 điểm cho dễ so
            lau = std::max(lau, ms[cap]);
        }
        printf("%-8.0f%-8d%-12d%8.2f%8.2f%8.2f%10.2f\n", 1000 / khoi[i]->co.nhip_ns, khoi[i]->co.xen_ke, khoi[i]->co.diem_moi_nhip,
               ms[0], ms[1], ms[2], lau * 1.65);
    }
    return dat ? 0 : 1;
}
