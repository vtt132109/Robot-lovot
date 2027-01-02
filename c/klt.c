// KHỐI THU NHỎ HÌNH VÀ DÒ ĐIỂM (KLT), viết bằng C. Cùng công thức với python/klt_nguyen.py, đọc file đó trước.
//
// Mỗi hình mới thì làm hai việc:
//   1. thu nhỏ hình còn 1/2, 1/4, 1/8
//   2. dò từng điểm của hình trước trôi đi đâu ở hình này, rồi dò ngược về để kiểm tra
//
// Cần có dữ liệu mẫu trước:  .venv\Scripts\python.exe python\do_klt.py
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "gcc -O3 -fopenmp -ffp-contract=off c/klt.c -o /tmp/klt_c -lm && OMP_NUM_THREADS=1 /tmp/klt_c"
// OMP_NUM_THREADS là số nhân được dùng.
//
// -ffp-contract=off: cấm máy gộp phép nhân với phép cộng. Gộp thì số lẻ làm tròn khác đi một chút,
// kết quả sẽ không giống hệt Python nữa. ARM của KV260 có phép gộp này.

#include <math.h>     // sqrtf: căn bậc hai, lrintf: làm tròn
#include <stdint.h>   // int32_t, int64_t: số nguyên 32 bit và 64 bit
#include <string.h>   // memcpy: chép một đoạn bộ nhớ

#include "chung.h"

#define W 752               // cỡ hình của bộ EuRoC
#define H 480
#define SO_TANG 4           // hình gốc và 3 hình thu nhỏ
#define LE 12               // viền thêm quanh hình, để ô của điểm sát mép không thò ra ngoài
#define TOI_DA 200          // nhiều nhất 200 điểm

// Ba số này phải giống python/klt_nguyen.py.
#define O 21                // ô mẫu rộng 21 x 21
#define SO_LAN_DOI 10
#define DU_NHO 0.03
#define LECH_VE 1.0         // dò ngược về lệch chỗ cũ quá 1 điểm ảnh thì bỏ, giống python/theo_doi.py

#define BIT_VT 16           // vị trí được nhân 65536
#define BIT_TRON 10         // phần lẻ của vị trí lấy 10 bit
#define BIT_SANG 5          // độ sáng được nhân 32
#define N (O * O)

typedef struct { int32_t x, y; } VtNguyen;   // struct: gói nhiều số lại thành một. Vị trí đã nhân 65536

// Một hình ở một cỡ, đã có viền. Mảng lúc nào cũng rộng bằng cỡ to nhất, hình nhỏ chỉ dùng một góc.
typedef struct {
    int rong, cao;          // cỡ hình thật, không tính viền
    Byte d[H + 2 * LE][W + 2 * LE];
} Hinh;


// ---------------- Việc 1: thu nhỏ hình ----------------

static int soi_guong(int i, int n) {      // hàng -1 lấy hàng 1, hàng n lấy hàng n - 2
    return i < 0 ? -i : i >= n ? 2 * n - 2 - i : i;
}

// Thêm viền bằng cách soi gương. Hình thật đã nằm sẵn ở giữa.
static void them_vien(Hinh* h) {
    for (int y = LE; y < LE + h->cao; y++)            // h->cao: lấy số "cao" trong gói mà h chỉ tới
        for (int x = 1; x <= LE; x++) {
            h->d[y][LE - x] = h->d[y][LE + x];
            h->d[y][LE + h->rong - 1 + x] = h->d[y][LE + h->rong - 1 - x];
        }
    for (int y = 1; y <= LE; y++) {                   // rồi chép cả hàng, gồm viền hai bên vừa thêm
        memcpy(h->d[LE - y], h->d[LE + y], h->rong + 2 * LE);
        memcpy(h->d[LE + h->cao - 1 + y], h->d[LE + h->cao - 1 - y], h->rong + 2 * LE);
    }
}

// Trộn 5 cột rồi 5 hàng theo tỉ lệ 1-4-6-4-1, chỉ giữ một nửa số hàng và số cột.
// Hình to đã có viền, nên lấy quá mép vẫn đúng mà không phải soi gương nữa.
static void thu_nho(const Hinh* to, Hinh* nho) {
    static uint16_t hang[H][W / 2];       // kết quả trộn cột, tối đa 255 x 16 = 4080 nên 16 bit là đủ
    nho->rong = to->rong / 2;
    nho->cao = to->cao / 2;
    for (int y = 0; y < to->cao; y++) {
        const Byte* p = &to->d[LE + y][LE];           // p[0] là điểm đầu hàng, p[-1] là điểm bên trái nó
        for (int x = 0; x < nho->rong; x++)
            hang[y][x] = p[2 * x - 2] + 4 * p[2 * x - 1] + 6 * p[2 * x] + 4 * p[2 * x + 1] + p[2 * x + 2];
    }
    for (int y = 0; y < nho->cao; y++) {
        const uint16_t* h[5];                         // 5 hàng cần trộn
        for (int k = 0; k < 5; k++) h[k] = hang[soi_guong(2 * y + k - 2, to->cao)];
        for (int x = 0; x < nho->rong; x++)
            nho->d[LE + y][LE + x] = (h[0][x] + 4 * h[1][x] + 6 * h[2][x] + 4 * h[3][x] + h[4][x] + 128) >> 8;
    }
}

// tang[0] đã có hình gốc. Tính nốt viền và 3 hình nhỏ.
static void tao_cac_tang(Hinh tang[SO_TANG]) {
    them_vien(&tang[0]);
    for (int t = 1; t < SO_TANG; t++) {
        thu_nho(&tang[t - 1], &tang[t]);
        them_vien(&tang[t]);
    }
}


// ---------------- Việc 2: dò điểm ----------------

static int kep(int v, int toi_da) { return v < 0 ? 0 : v > toi_da ? toi_da : v; }

// Cắt ô canh x canh có tâm ở vt, ghi vào o. Độ sáng đã nhân 32.
// Mỗi giá trị trộn từ 4 điểm ảnh: trộn trái với phải trước, rồi trộn hàng trên với hàng dưới.
static void cat_o(const Hinh* h, VtNguyen vt, int canh, int32_t o[O + 2][O + 2]) {
    int them = (LE - canh / 2) << BIT_VT;
    int gx = kep(vt.x + them, ((h->rong + 2 * LE - canh - 1) << BIT_VT) - 1);   // góc trên bên trái của ô
    int gy = kep(vt.y + them, ((h->cao + 2 * LE - canh - 1) << BIT_VT) - 1);
    int le_x = (gx >> (BIT_VT - BIT_TRON)) & ((1 << BIT_TRON) - 1);             // phần lẻ, từ 0 tới 1023
    int le_y = (gy >> (BIT_VT - BIT_TRON)) & ((1 << BIT_TRON) - 1);
    const int bo = 2 * BIT_TRON - BIT_SANG;

    int32_t tren[O + 2], duoi[O + 2];
    for (int y = 0; y <= canh; y++) {
        const Byte* p = &h->d[(gy >> BIT_VT) + y][gx >> BIT_VT];
        for (int x = 0; x < canh; x++) duoi[x] = (p[x] << BIT_TRON) + (p[x + 1] - p[x]) * le_x;
        if (y > 0)
            for (int x = 0; x < canh; x++)
                o[y - 1][x] = ((tren[x] << BIT_TRON) + (duoi[x] - tren[x]) * le_y + (1 << (bo - 1))) >> bo;
        memcpy(tren, duoi, sizeof tren);              // hàng dưới của lượt này là hàng trên của lượt sau
    }
}

static float lon_hon(float a, float b) { return a > b ? a : b; }
static float trong_64(float v) { return v < -64 ? -64 : v > 64 ? 64 : v; }

// Dò một điểm trên một cỡ hình. vt: lúc vào là vị trí đoán, lúc ra là vị trí tìm được.
// Trả về số lần đã dời, 0 nghĩa là ô trơn quá nên không dò được.
static int do_mot_diem(const Hinh* truoc, const Hinh* nay, VtNguyen vt_mau, VtNguyen* vt) {
    int32_t o[O + 2][O + 2], dx[O][O], dy[O][O];
    int64_t s_m = 0, s_x = 0, s_y = 0, s_mm = 0, s_mx = 0, s_my = 0, s_xx = 0, s_xy = 0, s_yy = 0;

    cat_o(truoc, vt_mau, O + 2, o);
    for (int y = 0; y < O; y++) {
        // Tổng của một hàng vừa 32 bit, tổng cả ô thì không. Cộng từng hàng trước thì ARM tính nhanh hơn.
        int32_t m1 = 0, x1 = 0, y1 = 0, mm = 0, mx = 0, my = 0, xx = 0, xy = 0, yy = 0;
        for (int x = 0; x < O; x++) {
            int m = o[y + 1][x + 1];
            int a = (3 * (o[y][x + 2] - o[y][x]) + 10 * (o[y + 1][x + 2] - o[y + 1][x])
                     + 3 * (o[y + 2][x + 2] - o[y + 2][x]) + 16) >> 5;        // độ dốc ngang
            int b = (3 * (o[y + 2][x] - o[y][x]) + 10 * (o[y + 2][x + 1] - o[y][x + 1])
                     + 3 * (o[y + 2][x + 2] - o[y][x + 2]) + 16) >> 5;        // độ dốc dọc
            dx[y][x] = a;
            dy[y][x] = b;
            m1 += m;  x1 += a;  y1 += b;
            mm += m * m;  mx += m * a;  my += m * b;
            xx += a * a;  xy += a * b;  yy += b * b;
        }
        s_m += m1;  s_x += x1;  s_y += y1;
        s_mm += mm;  s_mx += mx;  s_my += my;
        s_xx += xx;  s_xy += xy;  s_yy += yy;
    }

    const float it_nhat = (float)((int64_t)(N * 32) * (N * 32));
    float sang_m = lon_hon((float)(N * s_mm - s_m * s_m), it_nhat);
    float mx = N * s_mx - s_m * s_x, my = N * s_my - s_m * s_y;
    float xx = s_xx, xy = s_xy, yy = s_yy, hieu = xx - yy;
    if (!((xx + yy) - sqrtf(hieu * hieu + 4.0f * (xy * xy)) > (float)(0.1 * 2 * N * 1024))) return 0;
    float chia = (xx * yy - xy * xy) * (float)N;

    for (int lan = 1; lan <= SO_LAN_DOI; lan++) {
        int64_t s_o = 0, s_oo = 0, s_ox = 0, s_oy = 0;
        cat_o(nay, *vt, O, o);
        for (int y = 0; y < O; y++) {
            int32_t o1 = 0, oo = 0, ox = 0, oy = 0;
            for (int x = 0; x < O; x++) {
                int g = o[y][x];
                o1 += g;  oo += g * g;  ox += g * dx[y][x];  oy += g * dy[y][x];
            }
            s_o += o1;  s_oo += oo;  s_ox += ox;  s_oy += oy;
        }
        float bu = sqrtf(sang_m / lon_hon((float)(N * s_oo - s_o * s_o), it_nhat));   // bù tương phản
        float tx = mx - bu * (float)(N * s_ox - s_o * s_x);
        float ty = my - bu * (float)(N * s_oy - s_o * s_y);
        float doi_x = (yy * tx - xy * ty) / chia, doi_y = (xx * ty - xy * tx) / chia;
        vt->x += lrintf(trong_64(doi_x) * 65536.0f);
        vt->y += lrintf(trong_64(doi_y) * 65536.0f);
        if (!(doi_x * doi_x + doi_y * doi_y > (float)(DU_NHO * DU_NHO))) return lan;  // đã tới nơi
    }
    return SO_LAN_DOI;
}

// Dò n điểm qua 4 cỡ hình, từ nhỏ tới to. lan[i][0] là số lần dời ở hình nhỏ nhất, lan[i][3] ở hình to nhất.
static void theo_doi(const Hinh truoc[], const Hinh nay[], const VtNguyen* diem, int n, VtNguyen* moi, int lan[][SO_TANG]) {
    // Lời dặn cho gcc: các điểm không dính nhau nên chia cho mọi nhân cùng làm. Chỉ có tác dụng khi có -fopenmp.
    #pragma omp parallel for schedule(dynamic, 4)
    for (int i = 0; i < n; i++) {
        VtNguyen v = {diem[i].x >> SO_TANG, diem[i].y >> SO_TANG};     // >> 4 là chia 16
        for (int t = SO_TANG - 1; t >= 0; t--) {
            VtNguyen mau = {diem[i].x >> t, diem[i].y >> t};
            v.x *= 2;                                               // sang hình to gấp đôi
            v.y *= 2;
            lan[i][SO_TANG - 1 - t] = do_mot_diem(&truoc[t], &nay[t], mau, &v);
        }
        moi[i] = v;
    }
}


static int trong_hinh(VtNguyen v) {
    return v.x >= 0 && v.y >= 0 && v.x <= (W - 1) << BIT_VT && v.y <= (H - 1) << BIT_VT;
}

// Chép hình xám vào giữa mảng có viền.
static void chep_hinh(const Byte* hinh, Hinh* ra) {
    ra->rong = W;
    ra->cao = H;
    for (int y = 0; y < H; y++) memcpy(&ra->d[LE + y][LE], hinh + y * W, W);
}


// ---------------- Hai hàm cho c/tu_di.c gọi ----------------

#ifdef GOP   // chỉ có khi ghép chương trình

static Hinh hai_hinh[2][SO_TANG];   // hình này và hình trước, mỗi hình 4 cỡ
static int cua_nay;                 // hình này nằm ở chỗ số 0 hay số 1

// Nhận hình mới rồi thu nhỏ. Hình đang giữ thành hình trước, khỏi phải chép đi chép lại.
void nhan_hinh(const Byte* hinh) {
    cua_nay = !cua_nay;             // ! là "không phải": 0 thành 1, 1 thành 0
    chep_hinh(hinh, &hai_hinh[cua_nay][0]);
    tao_cac_tang(hai_hinh[cua_nay]);
}

// Dò n điểm của hình trước sang hình này, rồi dò ngược về. Giống theo_doi_chac trong python/theo_doi.py,
// trừ bước bỏ điểm sai. moi: chỗ tìm được. giu: 1 nếu dò được và dò ngược về đúng chỗ cũ.
void do_hai_chieu(const double diem[][2], int n, double moi[][2], Byte* giu) {
    static VtNguyen dau[TOI_DA], toi[TOI_DA], ve[TOI_DA];
    static int lan_toi[TOI_DA][SO_TANG], lan_ve[TOI_DA][SO_TANG];
    const Hinh *nay = hai_hinh[cua_nay], *truoc = hai_hinh[!cua_nay];
    for (int i = 0; i < n; i++) {                          // nhân 65536, lrint là làm tròn
        dau[i].x = lrint(diem[i][0] * (1 << BIT_VT));
        dau[i].y = lrint(diem[i][1] * (1 << BIT_VT));
    }
    theo_doi(truoc, nay, dau, n, toi, lan_toi);
    theo_doi(nay, truoc, toi, n, ve, lan_ve);
    for (int i = 0; i < n; i++) {
        moi[i][0] = toi[i].x / 65536.0;
        moi[i][1] = toi[i].y / 65536.0;
        // Số lần dời ở hình to nhất là 0 thì ô đó trơn quá, không dò được.
        int duoc = lan_toi[i][SO_TANG - 1] > 0 && trong_hinh(toi[i]) && lan_ve[i][SO_TANG - 1] > 0 && trong_hinh(ve[i]);
        giu[i] = duoc && hypot(ve[i].x - dau[i].x, ve[i].y - dau[i].y) < LECH_VE * 65536;   // hypot: cạnh huyền
    }
}

#else        // không ghép thì file này tự chạy được một mình để kiểm tra


// ---------------- Phần kiểm tra và đo giờ ----------------

// static: mảng to thì để ở đây, không để trong hàm, vì chỗ nhớ dành cho hàm rất nhỏ.
static Hinh truoc[SO_TANG], nay[SO_TANG];
static VtNguyen diem[TOI_DA], toi[TOI_DA], ve[TOI_DA];
static int lan_toi[TOI_DA][SO_TANG], lan_ve[TOI_DA][SO_TANG];

static void nap_hinh(const char* thu_muc, int cap, const char* loai, Hinh tang[SO_TANG]) {
    static Byte tam[W * H];
    char ten[100];
    snprintf(ten, sizeof ten, "klt%d.%s0.bin", cap, loai);
    doc_file(thu_muc, ten, tam, W * H);
    chep_hinh(tam, &tang[0]);
}

// So 3 hình thu nhỏ với Python. Trả về số điểm ảnh lệch.
static int so_hinh(const char* thu_muc, int cap, const char* loai, const Hinh tang[SO_TANG]) {
    static Byte tam[W * H];
    char ten[100];
    int lech = 0;
    for (int t = 1; t < SO_TANG; t++) {
        snprintf(ten, sizeof ten, "klt%d.%s%d.bin", cap, loai, t);
        doc_file(thu_muc, ten, tam, (W >> t) * (H >> t));
        for (int y = 0; y < H >> t; y++)
            for (int x = 0; x < W >> t; x++) lech += tang[t].d[LE + y][LE + x] != tam[y * (W >> t) + x];
    }
    return lech;
}

// Đọc file số nguyên 32 bit, nhiều nhất toi_da số. Trả về số lượng đọc được.
static int doc_so(const char* thu_muc, int cap, const char* loai, int32_t* so, int toi_da) {
    char ten[1000];
    snprintf(ten, sizeof ten, "%s/klt%d.%s.bin", thu_muc, cap, loai);
    FILE* f = fopen(ten, "rb");
    int n = f ? (int)fread(so, 4, toi_da, f) : 0;
    if (n == 0 || fgetc(f) != EOF) {
        printf("Thieu file hoac sai kich thuoc: %s\nChay python/do_klt.py truoc.\n", ten);
        exit(1);
    }
    fclose(f);
    return n;
}

int main(int argc, char** argv) {
    const char* thu_muc = argc > 1 ? argv[1] : "data/mau";
    static int32_t ra[TOI_DA * 6], lan[TOI_DA * 8];
    int dat = 1;

    for (int cap = 0; cap < 3; cap++) {
        int n = doc_so(thu_muc, cap, "diem", (int32_t*)diem, TOI_DA * 2) / 2;
        if (doc_so(thu_muc, cap, "ra", ra, TOI_DA * 6) != n * 6 || doc_so(thu_muc, cap, "lan", lan, TOI_DA * 8) != n * 8) {
            printf("Cac file cua cap %d khong khop so diem\n", cap);
            return 1;
        }
        nap_hinh(thu_muc, cap, "truoc", truoc);
        nap_hinh(thu_muc, cap, "nay", nay);
        tao_cac_tang(truoc);

        double ms_hinh = 0, ms_do = 0;
        for (int i = 0; i < SO_LAN; i++) {
            double a = bay_gio();
            tao_cac_tang(nay);                                // mỗi hình mới chỉ phải thu nhỏ một lần
            double b = bay_gio();
            theo_doi(truoc, nay, diem, n, toi, lan_toi);      // dò tới
            theo_doi(nay, truoc, toi, n, ve, lan_ve);         // dò ngược
            ms_hinh += b - a;
            ms_do += bay_gio() - b;
        }

        int lech_hinh = so_hinh(thu_muc, cap, "truoc", truoc) + so_hinh(thu_muc, cap, "nay", nay), lech = 0;
        for (int i = 0; i < n; i++) {
            const int32_t* r = &ra[i * 6];
            lech += (toi[i].x != r[0]) + (toi[i].y != r[1]) + (ve[i].x != r[2]) + (ve[i].y != r[3]);
            // Số lần dời ở hình to nhất là 0 thì ô đó không dò được.
            lech += (lan_toi[i][SO_TANG - 1] > 0 && trong_hinh(toi[i])) != r[4];
            lech += (lan_ve[i][SO_TANG - 1] > 0 && trong_hinh(ve[i])) != r[5];
            for (int t = 0; t < SO_TANG; t++)
                lech += (lan_toi[i][t] != lan[i * 8 + t]) + (lan_ve[i][t] != lan[i * 8 + 4 + t]);
        }
        dat &= lech_hinh == 0 && lech == 0;
        printf("Cap %d: %d diem | lech %d diem anh, %d so | thu nho hinh %.2f ms | do toi va nguoc %.2f ms, quy ve 200 diem %.2f ms\n",
               cap, n, lech_hinh, lech, ms_hinh / SO_LAN, ms_do / SO_LAN, ms_do / SO_LAN * 200 / n);
    }
    printf(dat ? "DAT: giong het Python\n" : "CHUA DAT\n");
    return dat ? 0 : 1;
}

#endif
