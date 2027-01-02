// KHỐI DÒ ĐIỂM (KLT), mô phỏng bằng SystemC. Cùng công thức với python/klt_nguyen.py, đọc file đó trước.
//
//            (kho đang trống)
//        +-----------------------+
//        v                       |
//     KhoiLay --(kho đã đầy)--> KhoiDo
//
// KhoiLay lấy ô ảnh từ RAM vào một kho nhỏ trong mạch. KhoiDo dò điểm trên kho đó.
// Luôn có dư một kho: trong lúc KhoiDo dò điểm này thì KhoiLay lấy sẵn ảnh cho điểm sau.
// KhoiDo làm XEN KẼ được nhiều điểm: điểm này đang chờ phép chia thì mạch đọc ảnh làm cho điểm kia.
// Thứ tự làm: xong một cỡ hình cho MỌI điểm rồi mới sang cỡ to hơn.

#pragma once

#define SC_INCLUDE_DYNAMIC_PROCESSES   // cho phép dùng sc_spawn, tạo luồng theo số lượng tùy ý

#include <cmath>     // sqrt: căn bậc hai
#include <cstdint>   // int64_t: số nguyên 64 bit, int32_t: 32 bit

#include "thu_nho.h"   // mượn soi_guong và các phần dùng chung

const int W = 752, H = 480;   // cỡ hình của bộ EuRoC
const int SO_TANG = 4;        // 4 cỡ hình
const int LE = 12;            // viền thêm quanh hình, giống Python

// Ba số này phải giống python/klt_nguyen.py.
const int O = 21;             // ô mẫu rộng 21 x 21
const int SO_LAN_DOI = 10;    // mỗi cỡ hình dời ô nhiều nhất 10 lần
const double DU_NHO = 0.03;   // dời ít hơn mức này thì dừng

const int BIT_VT = 16, BIT_TRON = 10, BIT_SANG = 5;
const int N = O * O;
const int CANH_MAU = O + 3;   // ô mẫu cần thêm 1 điểm mỗi bên để tính độ dốc, và 1 điểm nữa để trộn
const int DU_RA = 5;          // vùng tìm lấy dư 5 điểm mỗi bên, điểm trôi xa hơn thì phải lấy lại
const int CANH_VUNG = O + 1 + 2 * DU_RA;

typedef int64_t So;           // số nguyên to, dùng cho các tổng

// Cỡ mạch và tốc độ. Đây là GIẢ ĐỊNH để ước lượng thời gian, không ảnh hưởng tới kết quả tính.
struct CoMach {
    int diem_moi_nhip = 8;    // mỗi nhịp xử lý mấy điểm ảnh
    double nhip_ns = 5;       // 5 ns là 200 MHz
    int xen_ke = 1;           // làm xen kẽ mấy điểm cùng lúc
    int nhip_chia = 70;       // mỗi lần dời phải chờ thêm phép chia, căn bậc hai
    int byte_moi_nhip = 16;   // mỗi nhịp RAM đưa được 16 byte
    int nhip_cho_ram = 60;    // xin RAM xong phải chờ 60 nhịp mới có byte đầu tiên
};

int chia_len(int a, int b) { return (a + b - 1) / b; }   // chia rồi làm tròn lên

struct Hinh {                 // một hình ở một cỡ
    int rong, cao;
    std::vector<Byte> diem;
    // Lấy điểm ảnh theo tọa độ đã tính viền. Chỗ nằm trong viền thì soi gương từ trong hình ra.
    Byte lay(int x, int y) const {
        return diem[soi_guong(y - LE, cao) * rong + soi_guong(x - LE, rong)];
    }
};

struct ViTri { So x, y; };    // vị trí đã nhân 65536

struct Kho {                  // kho nhỏ trong mạch, đủ dữ liệu để dò một điểm ở một cỡ hình
    int so;                   // điểm số mấy
    Byte mau[CANH_MAU][CANH_MAU];       // ảnh quanh điểm ở hình trước
    Byte vung[CANH_VUNG][CANH_VUNG];    // vùng tìm ở hình này
    ViTri goc_mau;            // góc trên bên trái của ô mẫu
    int vung_x, vung_y;       // góc trên bên trái của vùng tìm
};

// Góc trên bên trái của ô canh x canh có tâm ở vt. Kéo vào trong nếu ô thò ra khỏi hình.
ViTri goc_o(ViTri vt, int canh, const Hinh& h) {
    So them = (So)(LE - canh / 2) << BIT_VT;
    So xa_x = ((So)(h.rong + 2 * LE - canh - 1) << BIT_VT) - 1;
    So xa_y = ((So)(h.cao + 2 * LE - canh - 1) << BIT_VT) - 1;
    return {std::min(std::max(vt.x + them, (So)0), xa_x), std::min(std::max(vt.y + them, (So)0), xa_y)};
}

// Trộn 4 điểm ảnh quanh một vị trí lẻ. le_x, le_y từ 0 tới 1023. Kết quả đã nhân 32.
int tron_4(int a, int b, int c, int d, int le_x, int le_y) {
    So tren = (a << BIT_TRON) + (b - a) * le_x;
    So duoi = (c << BIT_TRON) + (d - c) * le_x;
    const int bo = 2 * BIT_TRON - BIT_SANG;
    return ((tren << BIT_TRON) + (duoi - tren) * le_y + (1 << (bo - 1))) >> bo;
}

int phan_le(So vt) { return (vt >> (BIT_VT - BIT_TRON)) & ((1 << BIT_TRON) - 1); }


SC_MODULE(KhoiKLT) {
    CoMach co;
    Hinh truoc[SO_TANG], nay[SO_TANG];
    std::vector<ViTri> diem;              // vị trí các điểm ở hình trước

    // Kết quả. [0] là dò tới, [1] là dò ngược.
    std::vector<ViTri> moi[2];
    std::vector<char> ro[2];
    std::vector<int> lan[2][SO_TANG];     // số lần dời ô
    int so_lan_lay_lai = 0;               // điểm trôi khỏi vùng đã lấy, phải lấy lại mấy lần
    sc_time xong;

    std::vector<Kho> kho;
    sc_fifo<int> kho_trong, kho_day;      // chỉ chuyền số thứ tự của kho
    sc_mutex mach_anh;                    // mạch đọc ảnh chỉ có một, ai dùng thì khóa lại, xong thì mở
    size_t da_xong = 0;                   // cỡ hình đang làm đã xong mấy điểm
    sc_fifo<bool> xong_tang;              // KhoiDo báo đã xong một cỡ hình

    void doi(int nhip) { wait(nhip * co.nhip_ns, SC_NS); }

    // Số nhịp để đọc một ô canh x canh từ RAM, chưa tính lúc chờ byte đầu tiên.
    int nhip_doc(int canh) {
        return canh * (chia_len(canh, co.byte_moi_nhip) + 1);   // + 1: ô ít khi bắt đầu đúng ranh giới của RAM
    }

    void lay_vung(Kho& k, const Hinh& h, ViTri goc) {
        k.vung_x = (goc.x >> BIT_VT) - DU_RA;
        k.vung_y = (goc.y >> BIT_VT) - DU_RA;
        // Kéo vùng vào trong hình, kẻo đọc ra ngoài viền.
        k.vung_x = std::min(std::max(k.vung_x, 0), h.rong + 2 * LE - CANH_VUNG);
        k.vung_y = std::min(std::max(k.vung_y, 0), h.cao + 2 * LE - CANH_VUNG);
        for (int y = 0; y < CANH_VUNG; y++)
            for (int x = 0; x < CANH_VUNG; x++) k.vung[y][x] = h.lay(k.vung_x + x, k.vung_y + y);
    }

    // ---- Khối 1: lấy ảnh từ RAM ----
    void chay_lay() {
        for (size_t i = 0; i < kho.size(); i++) kho_trong.write(i);
        for (int chieu = 0; chieu < 2; chieu++) {
            // Dò ngược: bắt đầu từ chỗ vừa dò tới, và đổi vai hai hình.
            const std::vector<ViTri>& tu = chieu == 0 ? diem : moi[0];
            const Hinh* hinh_mau = chieu == 0 ? truoc : nay;
            const Hinh* hinh_tim = chieu == 0 ? nay : truoc;
            moi[chieu] = tu;
            for (ViTri& v : moi[chieu]) { v.x >>= SO_TANG; v.y >>= SO_TANG; }   // >> 4 là chia 16
            ro[chieu].assign(tu.size(), 0);

            for (int t = SO_TANG - 1; t >= 0; t--) {       // từ hình nhỏ nhất tới hình to nhất
                lan[chieu][t].assign(tu.size(), 0);
                dang_tim = &hinh_tim[t];
                dang_chieu = chieu;
                dang_tang = t;
                for (size_t i = 0; i < tu.size(); i++) {
                    Kho& k = kho[kho_trong.read()];        // chờ tới khi có kho trống
                    k.so = i;
                    moi[chieu][i].x *= 2;                  // sang hình to gấp đôi thì vị trí nhân đôi
                    moi[chieu][i].y *= 2;
                    k.goc_mau = goc_o({tu[i].x >> t, tu[i].y >> t}, O + 2, hinh_mau[t]);
                    for (int y = 0; y < CANH_MAU; y++)
                        for (int x = 0; x < CANH_MAU; x++)
                            k.mau[y][x] = hinh_mau[t].lay((k.goc_mau.x >> BIT_VT) + x, (k.goc_mau.y >> BIT_VT) + y);
                    lay_vung(k, hinh_tim[t], goc_o(moi[chieu][i], O, hinh_tim[t]));
                    doi(co.nhip_cho_ram + nhip_doc(CANH_MAU) + nhip_doc(CANH_VUNG));
                    kho_day.write(&k - kho.data());               // &k - kho: kho này là kho số mấy
                }
                if (!tu.empty()) xong_tang.read();         // cỡ to hơn cần kết quả của cỡ này, nên phải chờ
            }
        }
        xong = sc_time_stamp();
    }

    const Hinh* dang_tim = nullptr;   // KhoiLay cho KhoiDo biết đang làm tới đâu
    int dang_chieu = 0, dang_tang = 0;

    // ---- Khối 2: dò điểm ----
    void chay_do() {
        while (true) {
            int so_kho = kho_day.read();
            do_mot_diem(kho[so_kho]);
            da_xong++;
            bool het = da_xong == diem.size();
            if (het) da_xong = 0;
            kho_trong.write(so_kho);      // trả kho
            if (het) xong_tang.write(true);
        }
    }

    // Đọc một ô canh x canh trong kho. Mạch đọc ảnh bận thì phải xếp hàng. Phép chia thì không phải xếp hàng,
    // vì mạch chia làm theo dây chuyền, nhận được việc mới trong lúc việc cũ chưa xong.
    void doc_roi_chia(int canh) {
        mach_anh.lock();
        doi(canh * chia_len(canh, co.diem_moi_nhip));
        mach_anh.unlock();
        doi(co.nhip_chia);
    }

    void do_mot_diem(Kho& k) {
        int o[O + 2][O + 2];              // ô mẫu sau khi trộn
        int lx = phan_le(k.goc_mau.x), ly = phan_le(k.goc_mau.y);
        for (int y = 0; y < O + 2; y++)
            for (int x = 0; x < O + 2; x++)
                o[y][x] = tron_4(k.mau[y][x], k.mau[y][x + 1], k.mau[y + 1][x], k.mau[y + 1][x + 1], lx, ly);

        int dx[O][O], dy[O][O];           // độ dốc ngang và dọc
        So s_m = 0, s_x = 0, s_y = 0, s_mm = 0, s_mx = 0, s_my = 0, s_xx = 0, s_xy = 0, s_yy = 0;
        for (int y = 0; y < O; y++)
            for (int x = 0; x < O; x++) {
                int m = o[y + 1][x + 1];
                int a = (3 * (o[y][x + 2] - o[y][x]) + 10 * (o[y + 1][x + 2] - o[y + 1][x])
                         + 3 * (o[y + 2][x + 2] - o[y + 2][x]) + 16) >> 5;
                int b = (3 * (o[y + 2][x] - o[y][x]) + 10 * (o[y + 2][x + 1] - o[y][x + 1])
                         + 3 * (o[y + 2][x + 2] - o[y][x + 2]) + 16) >> 5;
                dx[y][x] = a;
                dy[y][x] = b;
                s_m += m;  s_x += a;  s_y += b;
                s_mm += m * m;  s_mx += m * a;  s_my += m * b;
                s_xx += a * a;  s_xy += a * b;  s_yy += b * b;
            }
        doc_roi_chia(CANH_MAU);

        const So it_nhat = (So)(N * 32) * (N * 32);
        float sang_m = std::max(N * s_mm - s_m * s_m, it_nhat);
        float mx = N * s_mx - s_m * s_x, my = N * s_my - s_m * s_y;
        float xx = s_xx, xy = s_xy, yy = s_yy;
        float hieu = xx - yy;
        // Ô trơn quá thì không dò được, giữ nguyên vị trí đoán.
        if (!((xx + yy) - std::sqrt(hieu * hieu + 4.0f * (xy * xy)) > (float)(0.1 * 2 * N * 1024))) {
            ro[dang_chieu][k.so] = 0;
            return;
        }
        ro[dang_chieu][k.so] = 1;
        float chia = (xx * yy - xy * xy) * (float)N;

        ViTri& vt = moi[dang_chieu][k.so];
        for (int lan_thu = 1; lan_thu <= SO_LAN_DOI; lan_thu++) {
            lan[dang_chieu][dang_tang][k.so] = lan_thu;
            ViTri goc = goc_o(vt, O, *dang_tim);
            int cx = (goc.x >> BIT_VT) - k.vung_x, cy = (goc.y >> BIT_VT) - k.vung_y;
            if (cx < 0 || cy < 0 || cx > 2 * DU_RA || cy > 2 * DU_RA) {   // điểm trôi khỏi vùng đã lấy
                lay_vung(k, *dang_tim, goc);
                doi(co.nhip_cho_ram + nhip_doc(CANH_VUNG));
                so_lan_lay_lai++;
                cx = (goc.x >> BIT_VT) - k.vung_x;
                cy = (goc.y >> BIT_VT) - k.vung_y;
            }
            lx = phan_le(goc.x);
            ly = phan_le(goc.y);
            So s_o = 0, s_oo = 0, s_ox = 0, s_oy = 0;   // bốn tổng cộng dồn trong lúc đọc ô
            for (int y = 0; y < O; y++)
                for (int x = 0; x < O; x++) {
                    const Byte* p = &k.vung[cy + y][cx + x];          // p[0], p[1]: điểm này và điểm bên phải
                    const Byte* q = &k.vung[cy + y + 1][cx + x];      // hàng ngay bên dưới
                    int g = tron_4(p[0], p[1], q[0], q[1], lx, ly);
                    s_o += g;  s_oo += g * g;  s_ox += g * dx[y][x];  s_oy += g * dy[y][x];
                }
            doc_roi_chia(O + 1);

            float sang_o = std::max(N * s_oo - s_o * s_o, it_nhat);
            float bu = std::sqrt(sang_m / sang_o);                    // bù tương phản
            float tx = mx - bu * (float)(N * s_ox - s_o * s_x);
            float ty = my - bu * (float)(N * s_oy - s_o * s_y);
            float doi_x = (yy * tx - xy * ty) / chia;
            float doi_y = (xx * ty - xy * tx) / chia;
            vt.x += (So)std::nearbyint(std::min(std::max(doi_x, -64.0f), 64.0f) * 65536.0f);
            vt.y += (So)std::nearbyint(std::min(std::max(doi_y, -64.0f), 64.0f) * 65536.0f);
            if (!(doi_x * doi_x + doi_y * doi_y > (float)(DU_NHO * DU_NHO))) break;   // đã tới nơi
        }
    }

    SC_HAS_PROCESS(KhoiKLT);   // khối này cần biết cỡ mạch lúc tạo, nên viết đầy đủ thay vì dùng SC_CTOR
    KhoiKLT(sc_module_name ten, CoMach c)
        : sc_module(ten), co(c), kho(c.xen_ke + 1), kho_trong(c.xen_ke + 1), kho_day(c.xen_ke + 1), xong_tang(1) {
        SC_THREAD(chay_lay);
        for (int i = 0; i < co.xen_ke; i++) sc_spawn([this] { chay_do(); });   // mỗi luồng lo một điểm
    }
};
