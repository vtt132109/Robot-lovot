// NHẬN LẠI CHỖ CŨ, viết bằng C để chạy trên ARM. Cùng cách tính với python/cho_cu.py, đọc file đó trước.
//
// Dùng hai hàm, theo thứ tự này:
//   1. can_nho: cộng phần đã kéo về vào vị trí của việc 12, và cho biết có cần nhớ hình này không.
//   2. nho_hinh: chỉ gọi khi can_nho trả về 1. Nhận các điểm ORB của hình, tìm chỗ cũ, kéo vị trí về, rồi nhớ.
// Việc tìm điểm và tính mô tả không nằm trong file này: lúc kiểm tra thì OpenCV làm, trong c/tu_di.c thì tự viết.
// Thêm hai hàm để tắt máy bật lại vẫn nhớ: luu_moc ghi các mốc ra file, doc_moc đọc lại (gọi trước hai hàm trên).
//
// Cần có dữ liệu mẫu trước:  .venv\Scripts\python.exe python\do_cho_cu.py V1_02_medium
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "gcc -O3 c/cho_cu.c -o /tmp/cho_cu_c -lm && /tmp/cho_cu_c V1_02_medium"
// Thử tắt máy bật lại, dùng các mốc đã nhớ ở bài V1_01_easy (tạo mẫu bằng do_cho_cu.py V1_02_medium V1_01_easy):
//   ... && /tmp/cho_cu_c V1_02_medium-sau-V1_01_easy data/mau V1_01_easy"
//
// Chạy trên ARM nên dùng số thực 64 bit (double). Mảng cố định, không xin thêm bộ nhớ lúc chạy.

#include <math.h>     // sqrt, sin, cos, isnan
#include <stdint.h>   // uint32_t: số nguyên không âm, đúng 32 bit
#include <string.h>   // memcpy: chép bộ nhớ
#include <unistd.h>   // fsync: đợi dữ liệu nằm hẳn trong thẻ nhớ

#include "chung.h"

#define TOI_DA 500          // một hình nhiều nhất 500 điểm ORB
#define TOI_DA_MOC 1000     // nhớ nhiều nhất 1000 mốc, hết khoảng 36 MB. Ba bài thử chỉ cần 197 đến 248

// Các số này phải giống python/cho_cu.py.
#define DI_XA 0.3
#define XOAY_NHIEU 15
#define CACH_LAU 10
#define SO_DIEM_TIM 150
#define SO_UNG_VIEN_MOC 3
#define SO_LAN_THU 200
#define LECH_TOI_DA 4.0
#define IT_DIEM_NHAT 30
#define DU_TIN 60
#define GAN_NHAU 0.5
#define GAN_GOC 10
#define CACH_NHAU 1.0
#define KHAC_TOI_DA 50      // python/so_diem.py
#define TIEU_CU 458.654     // python/loai_sai.py

// Camera gắn lệch so với IMU thế nào, giống c/ghep.c. Robot khác thì phải đo lại.
static const double XOAY_CAM[3][3] = {{0.0148655429818, -0.999880929698, 0.00414029679422},
                                      {0.999557249008, 0.0149672133247, 0.025715529948},
                                      {-0.0257744366974, 0.00375618835797, 0.999660727178}};
static const double CHO_CAM[3] = {-0.0216401454975, -0.064676986768, 0.00981073058949};

// Một mốc: những gì cần nhớ về một hình.
typedef struct {
    double gio;                 // chụp lúc nào, tính bằng nano giây
    ViTri o;                    // lúc đó đứng ở đâu
    int n, da_gon;              // có mấy điểm, và đã bỏ các điểm không biết chỗ hay chưa
    MoTa mo_ta[TOI_DA];
    double tia[TOI_DA][2];      // hướng nhìn từ camera tới điểm
    double diem[TOI_DA][3];     // điểm nằm ở đâu trong phòng. Số đầu là nan nghĩa là chưa biết
} Moc;

// Toàn bộ trí nhớ. static ở đầu file: chỉ file này dùng, và ban đầu toàn số 0.
static struct {
    double goc, doi[3];         // phép xoay và dời đang cộng thêm
    int so_moc;                 // đã nhớ mấy mốc
    int so_cu;                  // mấy mốc đầu là đọc từ file, của lần bật máy trước
    int lac;                    // 1: vừa bật máy lại, chưa biết mình đứng đâu trong bản đồ cũ
    int co_cuoi;                // từ lúc bật máy đã xét hình nào chưa
    ViTri cuoi;                 // chỗ đứng ở mốc gần nhất
    struct { int co; double goc, doi[3], giua[3]; } nghi;   // chỗ đang ngờ, chờ xác nhận. co = 0 là không có
    Moc moc[TOI_DA_MOC + 1];    // dư một chỗ để chứa tạm hình đang xét khi đã đầy
    double ms[3];               // hình vừa rồi mất mấy mili giây cho: tìm mốc giống, tính chỗ đứng, đặt điểm
} m;

// Bốc 200 lần, mỗi lần 3 số khác nhau từ 0 tới n - 1.
#ifdef GOP   // ghép vào c/tu_di.c thì tự bốc
static void boc(int n, int chon[SO_LAN_THU][3]) {
    uint32_t hat = 0;                                      // cùng hạt giống thì lần nào chạy cũng bốc ra cùng các số
    for (int lan = 0; lan < SO_LAN_THU; lan++) boc_khac_nhau(&hat, n, 3, chon[lan]);
}
#else        // chạy một mình thì hàm ở cuối file đọc lại đúng các số Python đã bốc, để so được kết quả
static void boc(int n, int chon[SO_LAN_THU][3]);
#endif


// ----- Phép tính nhỏ với bảng 3 x 3 -----

// r = a x b. "const" là hứa không sửa bảng đó. r không được trùng với a hay b.
static void nhan3(const double a[3][3], const double b[3][3], double r[3][3]) {
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
}

static void xoay_vec(const double a[3][3], const double v[3], double r[3]) {
    for (int i = 0; i < 3; i++) r[i] = a[i][0] * v[0] + a[i][1] * v[1] + a[i][2] * v[2];
}

// Bảng xoay quanh trục đứng.
static void xoay_z(double goc, double r[3][3]) {
    double c = cos(goc), s = sin(goc), k[3][3] = {{c, -s, 0}, {s, c, 0}, {0, 0, 1}};
    memcpy(r, k, sizeof k);
}

// Độ dài của đoạn từ a tới b.
static double cach(const double a[3], const double b[3]) {
    double x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrt(x * x + y * y + z * z);
}


// ----- Giải phương trình S x y = v -----

// S là bảng đối xứng n x n, nằm liền nhau trong bộ nhớ. Ghi y đè lên v, S bị sửa.
// Cách Cholesky như c/ghep.c: tách S thành L x L lật, với L chỉ có nửa dưới. Trả về 0 nếu không giải được.
static int giai_he(double* S, int n, double* v) {
    for (int i = 0; i < n; i++)
        for (int j = 0; j <= i; j++) {
            double t = S[i * n + j];                     // hàng i, cột j
            for (int k = 0; k < j; k++) t -= S[i * n + k] * S[j * n + k];
            if (j < i) S[i * n + j] = t / S[j * n + j];
            else if (t > 0) S[i * n + i] = sqrt(t);
            else return 0;
        }
    for (int i = 0; i < n; i++) {                        // giải L x t = v, đi từ trên xuống
        for (int k = 0; k < i; k++) v[i] -= S[i * n + k] * v[k];
        v[i] /= S[i * n + i];
    }
    for (int i = n - 1; i >= 0; i--) {                   // rồi giải L lật x y = t, đi từ dưới lên
        for (int k = i + 1; k < n; k++) v[i] -= S[k * n + i] * v[k];
        v[i] /= S[i * n + i];
    }
    return 1;
}


// ----- So mô tả (việc 7) -----

// Hai mô tả khác nhau mấy bit.
static inline int dem_bit_khac(const MoTa a, const MoTa b) {
    int tong = 0;
    for (int i = 0; i < 8; i++) {
        uint32_t x = a[i] ^ b[i];                        // ^ là XOR: bit nào khác nhau thì thành 1
        // Đếm số bit 1 bằng cách cộng dồn: từng cặp bit, rồi từng 4 bit, rồi từng 8 bit, rồi cộng 4 byte.
        // Viết vậy để máy tính được nhiều số cùng lúc. >> là dời các bit sang phải, & là giữ lại các bit chọn sẵn.
        x = x - ((x >> 1) & 0x55555555);
        x = (x & 0x33333333) + ((x >> 2) & 0x33333333);
        x = (x + (x >> 4)) & 0x0F0F0F0F;
        tong += (x * 0x01010101) >> 24;
    }
    return tong;
}

// Ghép điểm của mốc a với điểm của mốc b: hai bên phải chọn lẫn nhau. Trả về số cặp.
// cap[k]: cặp thứ k gồm điểm số mấy của a, điểm số mấy của b.
static int so_diem(const Moc* a, const Moc* b, int cap[TOI_DA][2]) {
    int cua_b[TOI_DA], it_b[TOI_DA], cua_a[TOI_DA], it_a[TOI_DA], n = 0;   // chọn ai, và khác mấy bit
    for (int j = 0; j < b->n; j++) it_b[j] = 999;        // b->n: phần n của gói mà b đang trỏ tới
    for (int i = 0; i < a->n; i++) {
        it_a[i] = 999;
        for (int j = 0; j < b->n; j++) {
            int khac = dem_bit_khac(a->mo_ta[i], b->mo_ta[j]);
            if (khac < it_a[i]) {                        // dấu < nên bằng nhau thì lấy điểm gặp trước, như Python
                it_a[i] = khac;
                cua_a[i] = j;
            }
            if (khac < it_b[j]) {
                it_b[j] = khac;
                cua_b[j] = i;
            }
        }
    }
    for (int i = 0; i < a->n; i++)
        if (it_a[i] <= KHAC_TOI_DA && cua_b[cua_a[i]] == i) {
            cap[n][0] = i;
            cap[n++][1] = cua_a[i];                      // n++: dùng n rồi mới cộng 1
        }
    return n;
}


// ----- Bước 2: điểm nằm ở đâu trong phòng -----

// Đổi vị trí trên hình thành hướng nhìn, đã sửa méo ống kính. Chép từ c/ghep.c.
static void sua_meo(double x, double y, double ra[2]) {
    const double k1 = -0.28340811, k2 = 0.07395907, p1 = 0.00019359, p2 = 1.76187114e-05;
    double x0 = (x - 367.215) / TIEU_CU, y0 = (y - 248.375) / 457.296;
    x = x0;
    y = y0;
    for (int i = 0; i < 5; i++) {
        double r2 = x * x + y * y, chia = 1 / (1 + (k2 * r2 + k1) * r2);
        double dx = 2 * p1 * x * y + p2 * (r2 + 2 * x * x), dy = p1 * (r2 + 2 * y * y) + 2 * p2 * x * y;
        x = (x0 - dx) * chia;
        y = (y0 - dy) * chia;
    }
    ra[0] = x;
    ra[1] = y;
}

// Hai camera cùng thấy một điểm theo hai hướng nhìn thay[0], thay[1]. Trả về 0 nếu không tính chắc được.
// Giống tinh_cho trong c/ghep.c, nhưng ở đây luôn đúng hai hình nên viết gọn hơn.
static int tinh_cho(const ViTri cam[2], const double* const thay[2], double diem[3]) {
    double tong[3][3] = {{0}}, thu[3][3], ve[3] = {0}, khong[3] = {0};
    for (int k = 0; k < 2; k++) {
        double nhin[3] = {thay[k][0], thay[k][1], 1}, tia[3], dai = 0;
        xoay_vec(cam[k].xoay, nhin, tia);
        for (int i = 0; i < 3; i++) dai += tia[i] * tia[i];
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++) {
                double vuong = (i == j) - tia[i] * tia[j] / dai;     // chỉ lấy phần vuông góc với tia
                tong[i][j] += vuong;
                ve[i] += vuong * cam[k].cho[j];
            }
    }
    // Hai tia gần như song song thì không biết điểm xa bao nhiêu. Python xem số riêng nhỏ nhất của tong.
    // Cách tương đương: trừ bớt mức đó trên đường chéo, còn giải được thì là đủ lớn.
    memcpy(thu, tong, sizeof thu);
    for (int i = 0; i < 3; i++) thu[i][i] -= 1e-4 * 2;
    if (!giai_he(&thu[0][0], 3, khong) || !giai_he(&tong[0][0], 3, ve)) return 0;
    memcpy(diem, ve, sizeof ve);

    // Chỉnh 4 lần cho khớp với chỗ thấy trên hình. Lượt cuối (lan = 4) chỉ để đo xem còn lệch bao nhiêu.
    for (int lan = 0; lan <= 4; lan++) {
        double S[3][3] = {{0}}, t[3] = {0}, tong_lech = 0;
        int truoc_mat = 1;
        for (int k = 0; k < 2; k++) {
            const double (*R)[3] = cam[k].xoay;          // R: bảng xoay của camera đó
            double d[3], p[3], doc[2][3], lech[2];
            for (int i = 0; i < 3; i++) d[i] = diem[i] - cam[k].cho[i];
            for (int i = 0; i < 3; i++) p[i] = R[0][i] * d[0] + R[1][i] * d[1] + R[2][i] * d[2];   // nhân R lật
            double z = fabs(p[2]) < 1e-6 ? 1e-6 : p[2];  // điểm cách bao xa về phía trước, tránh chia cho 0
            truoc_mat &= p[2] >= 0.2 && p[2] <= 30;      // phải nằm trước camera, từ 0,2 tới 30 m
            for (int r = 0; r < 2; r++) {
                lech[r] = thay[k][r] - p[r] / z;         // thấy thật trừ đoán
                tong_lech += lech[r] * lech[r];
                for (int i = 0; i < 3; i++) doc[r][i] = (R[i][r] - p[r] / z * R[i][2]) / z;   // đổi thế nào khi điểm dời
            }
            for (int i = 0; i < 3; i++) {
                t[i] += doc[0][i] * lech[0] + doc[1][i] * lech[1];
                for (int j = 0; j < 3; j++) S[i][j] += doc[0][i] * doc[0][j] + doc[1][i] * doc[1][j];
            }
        }
        if (lan == 4) return truoc_mat && sqrt(tong_lech / 4) <= 3 / TIEU_CU;   // khớp trong khoảng 3 điểm ảnh
        if (!giai_he(&S[0][0], 3, t)) return 0;
        for (int i = 0; i < 3; i++) diem[i] += t[i];
    }
    return 0;
}

// Điểm nào thấy ở cả hai mốc liền nhau thì tính chỗ của nó, ghi vào cả hai mốc.
static void dat_diem(Moc* truoc, Moc* nay) {
    static int cap[TOI_DA][2];
    ViTri cam[2];                                        // camera đứng đâu, quay hướng nào ở hai mốc
    for (int k = 0; k < 2; k++) {
        const ViTri* o = k == 0 ? &truoc->o : &nay->o;
        nhan3(o->xoay, XOAY_CAM, cam[k].xoay);
        xoay_vec(o->xoay, CHO_CAM, cam[k].cho);
        for (int i = 0; i < 3; i++) cam[k].cho[i] += o->cho[i];
    }
    int n = so_diem(truoc, nay, cap);
    for (int k = 0; k < n; k++) {
        int i = cap[k][0], j = cap[k][1];
        const double* thay[2] = {truoc->tia[i], nay->tia[j]};
        double cho[3];
        if (tinh_cho(cam, thay, cho)) {
            memcpy(truoc->diem[i], cho, sizeof cho);
            memcpy(nay->diem[j], cho, sizeof cho);
        }
    }
}


// ----- Bước 4: tính chỗ đang đứng -----

// Tìm góc xoay quanh trục đứng và chỗ đứng của camera, chỉ dùng so điểm có số thứ tự nằm trong ds.
// Cách lập phương trình: xem hàm giai trong python/cho_cu.py. 5 ẩn: cos, sin của góc, và 3 số của chỗ đứng.
static int giai(const double tia[][3], const double diem[][3], const int* ds, int so, double* goc, double cho[3]) {
    double S[5][5] = {{0}}, v[5] = {0};
    for (int k = 0; k < so; k++) {
        double x = tia[ds[k]][0], y = tia[ds[k]][1], z = tia[ds[k]][2];
        double X = diem[ds[k]][0], Y = diem[ds[k]][1], Z = diem[ds[k]][2];
        // Mỗi điểm cho 3 phương trình: 5 số đầu là hệ số của 5 ẩn, số cuối là vế phải.
        double A[3][6] = {{-z * Y, z * X, 0, z, -y, -y * Z},
                          {z * X, z * Y, -z, 0, x, x * Z},
                          {x * Y - y * X, -x * X - y * Y, y, -x, 0, 0}};
        for (int h = 0; h < 3; h++)
            for (int i = 0; i < 5; i++) {
                v[i] += A[h][i] * A[h][5];
                for (int j = 0; j <= i; j++) S[i][j] += A[h][i] * A[h][j];   // giai_he chỉ cần nửa dưới
            }
    }
    for (int i = 0; i < 5; i++) S[i][i] += 1e-9;         // để bài thiếu dữ kiện cũng không chia cho 0
    if (!giai_he(&S[0][0], 5, v)) return 0;
    *goc = atan2(v[1], v[0]);                            // *goc: ghi vào chỗ mà goc trỏ tới
    memcpy(cho, v + 2, 3 * sizeof(double));              // chỗ đứng này còn tính theo phòng đã xoay
    return 1;
}

// Đứng như vậy thì thấy những điểm nào đúng chỗ thấy thật? Ghi 1 hoặc 0 vào khop, trả về có mấy điểm khớp.
static int khop_diem(const double tia_cam[][2], const double diem[][3], int n, const double huong_cam[3][3],
                     double goc, const double cho[3], Byte* khop) {
    double c = cos(goc), s = sin(goc);
    int dem = 0;
    for (int i = 0; i < n; i++) {
        const double* d = diem[i];
        double q[3] = {c * d[0] + s * d[1] - cho[0], c * d[1] - s * d[0] - cho[1], d[2] - cho[2]}, p[3];
        for (int k = 0; k < 3; k++)                      // p: điểm nằm ở đâu theo cách nhìn của camera
            p[k] = q[0] * huong_cam[0][k] + q[1] * huong_cam[1][k] + q[2] * huong_cam[2][k];
        double x = (p[0] / p[2] - tia_cam[i][0]) * TIEU_CU, y = (p[1] / p[2] - tia_cam[i][1]) * TIEU_CU;
        // So bình phương hai vế thì khỏi lấy căn. Điểm phải nằm trước camera.
        khop[i] = p[2] > 0.1 && x * x + y * y < LECH_TOI_DA * LECH_TOI_DA;
        dem += khop[i];
    }
    return dem;
}

// Từ các cặp điểm của mốc cũ và hình này, tính xem đang đứng đâu. huong_cam: hướng camera mình đang tưởng.
// Trả về số điểm khớp, 0 là không tính được. giua_khop: trung bình chỗ của các điểm khớp.
static int tinh_cho_dung(const Moc* cu, const Moc* nay, const int cap[][2], int n, const double huong_cam[3][3],
                         double* goc, double cho[3], double giua_khop[3]) {
    static double tia_cam[TOI_DA][2], tia[TOI_DA][3], diem[TOI_DA][3];
    static int chon[SO_LAN_THU][3], ds[TOI_DA];
    Byte khop[TOI_DA], theo[TOI_DA];
    double giua[3] = {0}, R[3][3], t[3];
    int nhieu_nhat = 0;
    if (n < IT_DIEM_NHAT) return 0;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 3; k++) giua[k] += cu->diem[cap[i][0]][k] / n;
    for (int i = 0; i < n; i++) {
        memcpy(tia_cam[i], nay->tia[cap[i][1]], sizeof tia_cam[i]);
        double nhin[3] = {tia_cam[i][0], tia_cam[i][1], 1};
        xoay_vec(huong_cam, nhin, tia[i]);
        // Dời gốc về giữa các điểm cho số nhỏ, tính chính xác hơn.
        for (int k = 0; k < 3; k++) diem[i][k] = cu->diem[cap[i][0]][k] - giua[k];
    }

    boc(n, chon);
    for (int lan = 0; lan < SO_LAN_THU; lan++) {         // RANSAC: giữ cách có nhiều điểm khớp nhất
        if (!giai(tia, diem, chon[lan], 3, goc, cho)) continue;
        int dem = khop_diem(tia_cam, diem, n, huong_cam, *goc, cho, theo);
        if (dem > nhieu_nhat) {
            nhieu_nhat = dem;
            memcpy(khop, theo, n);
        }
    }
    for (int lan = 0; lan < 3; lan++) {                  // giải lại bằng mọi điểm khớp, vài lần cho chắc
        int so = 0;
        if (nhieu_nhat < IT_DIEM_NHAT) return 0;
        for (int i = 0; i < n; i++)
            if (khop[i]) ds[so++] = i;
        if (!giai(tia, diem, ds, so, goc, cho)) return 0;
        nhieu_nhat = khop_diem(tia_cam, diem, n, huong_cam, *goc, cho, khop);
    }
    if (nhieu_nhat < IT_DIEM_NHAT) return 0;
    xoay_z(*goc, R);                                     // xoay lại để ra chỗ đứng trong phòng thật
    xoay_vec(R, cho, t);
    for (int k = 0; k < 3; k++) {
        cho[k] = t[k] + giua[k];
        giua_khop[k] = giua[k];
        for (int i = 0; i < n; i++) giua_khop[k] += khop[i] * diem[i][k] / nhieu_nhat;   // khop[i] là 0 thì không cộng gì
    }
    return nhieu_nhat;
}


// ----- Bước 3: tìm mốc cũ -----

// Mốc đã xong: chỉ giữ những điểm biết chỗ, dồn lên đầu.
static void lam_gon(Moc* c) {
    int con = 0;
    for (int i = 0; i < c->n; i++) {
        if (isnan(c->diem[i][0])) continue;
        memmove(c->mo_ta[con], c->mo_ta[i], sizeof c->mo_ta[i]);   // memmove: như memcpy, nhưng được chép đè chính nó
        memmove(c->diem[con++], c->diem[i], sizeof c->diem[i]);
    }
    c->n = con;
    c->da_gon = 1;
}

// Tìm mốc cũ giống hình này nhất, rồi tính chỗ đứng. huong: hướng mình đang tưởng.
static NhanRa tim_moc_cu(const Moc* nay, const double huong[3][3]) {
    int nhat[SO_UNG_VIEN_MOC], phieu[SO_UNG_VIEN_MOC], co = 0;     // 3 mốc giống nhất, xếp từ nhiều phiếu tới ít
    static int cap[TOI_DA][2];
    double huong_cam[3][3], bat_dau = bay_gio();
    NhanRa tot = {.so = -1};                             // .so = -1: đặt riêng phần so, các phần khác bằng 0
    // so_moc - 1: trừ mốc gần nhất. Đứng yên lâu thì nó cũng cũ hơn 10 giây, nhưng dat_diem còn cần đủ điểm của nó.
    for (int so = 0; so < m.so_moc - 1 && nay->gio - m.moc[so].gio >= CACH_LAU * 1e9; so++) {
        Moc* c = &m.moc[so];
        if (!c->da_gon) lam_gon(c);
        if (c->n < IT_DIEM_NHAT) continue;
        // Bao nhiêu điểm của hình này tìm được điểm giống nó ở mốc cũ? Tìm được một điểm là đủ, khỏi xem tiếp.
        int giong = 0;
        for (int i = 0; i < nay->n && i < SO_DIEM_TIM; i++) {
            int j = 0;
            while (j < c->n && dem_bit_khac(nay->mo_ta[i], c->mo_ta[j]) > KHAC_TOI_DA) j++;
            giong += j < c->n;
        }
        // Chen vào danh sách. Bằng phiếu thì mốc mới hơn đứng trước, như Python.
        int cho = co < SO_UNG_VIEN_MOC ? co++ : SO_UNG_VIEN_MOC;
        while (cho > 0 && giong >= phieu[cho - 1]) {
            if (cho < SO_UNG_VIEN_MOC) {                 // đẩy mốc kém hơn xuống một bậc, hết chỗ thì bỏ
                nhat[cho] = nhat[cho - 1];
                phieu[cho] = phieu[cho - 1];
            }
            cho--;
        }
        if (cho < SO_UNG_VIEN_MOC) {
            nhat[cho] = so;
            phieu[cho] = giong;
        }
    }
    nhan3(huong, XOAY_CAM, huong_cam);
    for (int k = 0; k < co; k++) {
        NhanRa kq = {.so = nhat[k]};
        int n = so_diem(&m.moc[kq.so], nay, cap);
        double giua_chung = bay_gio();
        m.ms[0] += giua_chung - bat_dau;
        kq.khop = tinh_cho_dung(&m.moc[kq.so], nay, cap, n, huong_cam, &kq.goc, kq.cho, kq.giua);
        if (kq.khop > tot.khop) tot = kq;
        bat_dau = bay_gio();
        m.ms[1] += bat_dau - giua_chung;
    }
    m.ms[0] += bay_gio() - bat_dau;
    return tot;
}


// ----- Có tin chỗ vừa nhận ra không -----

// Hai chỗ đứng có gần như trùng nhau không? So cos để góc 359 độ cũng được coi là gần 0 độ.
static int la_mot_cho(const double a[3], const double b[3], double lech_goc) {
    return cach(a, b) < GAN_NHAU && cos(lech_goc) > cos(GAN_GOC * M_PI / 180);      // M_PI là số pi
}

// Nên kéo về mấy phần quãng lệch? 0 là chưa tin, 1 là kéo hết. Giải thích: bước 6 trong python/cho_cu.py.
// that: chỗ vừa tính. v: chỗ đang tưởng. vi_tri: chỗ của việc 12, chưa sửa.
static double keo_may_phan(const NhanRa* cu, const double that[3], const double v[3], const double vi_tri[3]) {
    double R[3][3], doan[3], goc_moi = m.goc + cu->goc;
    int lac = m.lac && cu->so < m.so_cu;                 // đang lạc thì chỗ đang tưởng không dùng để so được
    if (!lac && la_mot_cho(that, v, cu->goc)) {
        if (!m.lac) m.nghi.co = 0;                       // vẫn thấy đúng chỗ mình tưởng, vậy lần ngờ trước là nhầm
        return (double)cu->khop / (cu->khop + DU_TIN);   // không kéo hết, vì phép đo này cũng có sai số
    }
    if (m.nghi.co) {
        // Nếu lần ngờ trước đúng thì bây giờ mình phải đứng ở đâu? Có trùng với chỗ vừa tính không?
        xoay_z(m.nghi.goc, R);
        xoay_vec(R, vi_tri, doan);
        for (int k = 0; k < 3; k++) doan[k] += m.nghi.doi[k];
        if (la_mot_cho(doan, that, goc_moi - m.nghi.goc)) {
            if (cach(cu->giua, m.nghi.giua) < CACH_NHAU) return 0;   // vẫn là thứ lúc nãy, nhìn thêm cũng không chắc hơn
            m.nghi.co = 0;
            return 1;
        }
    }
    // Nhớ lại để chờ xác nhận. Phép xoay và dời này đổi thẳng từ việc 12 sang bản đồ.
    m.nghi.co = 1;
    m.nghi.goc = goc_moi;
    xoay_z(goc_moi, R);
    xoay_vec(R, vi_tri, doan);
    for (int k = 0; k < 3; k++) m.nghi.doi[k] = that[k] - doan[k];
    memcpy(m.nghi.giua, cu->giua, sizeof m.nghi.giua);
    return 0;
}

// Vừa tìm lại được mình trong bản đồ cũ: đổi các mốc nhớ từ lúc bật máy sang bản đồ cũ, xoay R rồi dời doi.
static void doi_goc(const double R[3][3], const double doi[3]) {
    for (int so = m.so_cu; so < m.so_moc; so++) {
        Moc* c = &m.moc[so];
        ViTri o = c->o;                                  // chép ra, vì nhan3 và xoay_vec không cho ghi đè đầu vào
        nhan3(R, o.xoay, c->o.xoay);
        xoay_vec(R, o.cho, c->o.cho);
        for (int k = 0; k < 3; k++) c->o.cho[k] += doi[k];
        for (int i = 0; i < c->n; i++) {                 // điểm chưa biết chỗ là nan, tính xong vẫn là nan
            double d[3];
            memcpy(d, c->diem[i], sizeof d);
            xoay_vec(R, d, c->diem[i]);
            for (int k = 0; k < 3; k++) c->diem[i][k] += doi[k];
        }
    }
    m.lac = 0;
}


// ----- Lưu các mốc ra file và đọc lại -----

// File: số mốc, rồi từng mốc: số điểm n, n mô tả, n chỗ trong phòng. Python ghi và đọc đúng kiểu này.

// Trả về 1 nếu ghi xong. 0 là không ghi, file cũ vẫn còn nguyên.
static int luu_moc(const char* ten) {
    char tam[1000];
    int32_t so = 0;                                      // int32_t: số nguyên đúng 32 bit, máy nào cũng vậy
    if (m.lac) return 0;                                 // mốc mới và mốc cũ đang khác gốc, trộn vào là hỏng bản đồ
    if (snprintf(tam, sizeof tam, "%s.tam", ten) >= (int)sizeof tam) return 0;   // tên dài quá
    FILE* f = fopen(tam, "wb");
    if (f == NULL) return 0;
    fwrite(&so, sizeof so, 1, f);                        // chưa biết có mấy mốc, ghi tạm số 0
    for (int k = 0; k < m.so_moc; k++) {
        const Moc* c = &m.moc[k];
        int32_t n = 0;
        for (int i = 0; i < c->n; i++) n += !isnan(c->diem[i][0]);
        if (n < IT_DIEM_NHAT) continue;                  // ít điểm quá thì không bao giờ nhận ra được, khỏi lưu
        fwrite(&n, sizeof n, 1, f);
        for (int i = 0; i < c->n; i++)
            if (!isnan(c->diem[i][0])) fwrite(c->mo_ta[i], sizeof c->mo_ta[i], 1, f);
        for (int i = 0; i < c->n; i++)
            if (!isnan(c->diem[i][0])) fwrite(c->diem[i], sizeof c->diem[i], 1, f);
        so++;
    }
    rewind(f);                                           // quay về đầu file, ghi lại số mốc cho đúng
    fwrite(&so, sizeof so, 1, f);
    // Đẩy hết xuống thẻ nhớ rồi mới đi tiếp. ferror: có lần ghi nào bị lỗi không, ví dụ hết chỗ.
    int hong = fflush(f) != 0 || fsync(fileno(f)) != 0 || ferror(f);
    hong |= fclose(f) != 0;
    // Ghi ra file tạm rồi mới đổi tên. Mất điện giữa chừng thì file cũ vẫn còn nguyên.
    return !hong && rename(tam, ten) == 0;
}

// Gọi một lần, lúc mới bật máy. Trả về 1 nếu đọc được. File thiếu hoặc hỏng thì trả về 0 và không nhớ gì.
static int doc_moc(const char* ten) {
    int32_t so = 0;
    FILE* f = fopen(ten, "rb");
    if (f == NULL) return 0;
    int duoc = fread(&so, sizeof so, 1, f) == 1 && so >= 0 && so <= TOI_DA_MOC;
    for (int k = 0; duoc && k < so; k++) {
        Moc* c = &m.moc[k];
        int32_t n;
        duoc = fread(&n, sizeof n, 1, f) == 1 && n >= 0 && n <= TOI_DA
            && fread(c->mo_ta, sizeof c->mo_ta[0], n, f) == (size_t)n
            && fread(c->diem, sizeof c->diem[0], n, f) == (size_t)n;
        c->n = duoc ? n : 0;
        c->da_gon = 1;
        c->gio = -INFINITY;                              // vô cùng cũ, nên không phải đợi 10 giây
    }
    fclose(f);
    m.so_moc = m.so_cu = duoc ? so : 0;
    m.lac = m.so_cu > 0;
    return duoc;
}


// ----- Hai hàm cho bên ngoài gọi -----

// Cộng thêm phép xoay và dời hiện tại.
static void sua(const ViTri* vao, ViTri* ra) {
    double R[3][3];
    xoay_z(m.goc, R);
    nhan3(R, vao->xoay, ra->xoay);
    xoay_vec(R, vao->cho, ra->cho);
    for (int k = 0; k < 3; k++) ra->cho[k] += m.doi[k];
}

// vao: vị trí của việc 12. ra: vị trí đã kéo về. Trả về 1 nếu đã đi đủ xa, cần tìm điểm ORB rồi gọi nho_hinh.
int can_nho(const ViTri* vao, ViTri* ra) {
    double vet = 0;
    sua(vao, ra);
    if (!m.co_cuoi) return 1;
    for (int i = 0; i < 9; i++) vet += m.cuoi.xoay[i / 3][i % 3] * ra->xoay[i / 3][i % 3];
    double xoay = acos(fmax(-1, fmin(1, (vet - 1) / 2))) * 180 / M_PI;
    return cach(ra->cho, m.cuoi.cho) >= DI_XA || xoay >= XOAY_NHIEU;
}

// diem: n vị trí trên hình, mo_ta: n mô tả. vao, ra: như can_nho. Trả về mốc cũ nhận ra được.
// Nhận ra mà chưa tin thì cũng trả về so = -1.
// Đầy mốc thì vẫn nhận ra chỗ cũ và kéo về, chỉ không nhớ thêm.
NhanRa nho_hinh(double gio, int n, const double diem[][2], const MoTa* mo_ta, const ViTri* vao, ViTri* ra) {
    NhanRa cu = {.so = -1};
    Moc* nay = &m.moc[m.so_moc];
    memset(m.ms, 0, sizeof m.ms);
    if (n == 0) return cu;                               // hình tối đen hoặc trắng trơn
    nay->gio = gio;
    nay->n = n;
    nay->da_gon = 0;
    memcpy(nay->mo_ta, mo_ta, n * sizeof(MoTa));
    for (int i = 0; i < n; i++) {
        sua_meo(diem[i][0], diem[i][1], nay->tia[i]);
        nay->diem[i][0] = NAN;                           // chưa biết điểm nằm ở đâu
    }

    cu = tim_moc_cu(nay, ra->xoay);
    if (cu.so >= 0) {
        double R[3][3], t[3], that[3], doi[3];
        // cu.cho là chỗ của camera. Trừ đi đoạn lệch giữa camera và IMU thì ra chỗ của IMU.
        xoay_vec(ra->xoay, CHO_CAM, t);
        xoay_z(cu.goc, R);
        xoay_vec(R, t, that);
        for (int k = 0; k < 3; k++) that[k] = cu.cho[k] - that[k];
        double keo = keo_may_phan(&cu, that, ra->cho, vao->cho);   // kéo mấy phần, từ 0 tới 1
        if (keo > 0) {
            // Xoay quanh chính chỗ mình đang đứng, rồi dời một phần (hoặc hết) về chỗ vừa tính.
            xoay_z(keo * cu.goc, R);
            xoay_vec(R, ra->cho, t);
            for (int k = 0; k < 3; k++) doi[k] = ra->cho[k] + keo * (that[k] - ra->cho[k]) - t[k];
            xoay_vec(R, m.doi, t);
            for (int k = 0; k < 3; k++) m.doi[k] = t[k] + doi[k];
            m.goc += keo * cu.goc;
            if (m.lac && cu.so < m.so_cu) doi_goc(R, doi);
            sua(vao, ra);
        } else cu = (NhanRa){.so = -1};                  // chưa tin thì coi như không nhận ra
    }
    nay->o = m.cuoi = *ra;                               // *ra: cả gói mà ra trỏ tới
    m.co_cuoi = 1;
    if (m.so_moc == TOI_DA_MOC) return cu;
    double bat_dau = bay_gio();
    // nay - 1: mốc nằm ngay trước trong mảng. Mốc đọc từ file không liền với mốc này nên không ghép.
    if (m.so_moc > m.so_cu) dat_diem(nay - 1, nay);
    m.ms[2] = bay_gio() - bat_dau;
    if (++m.so_moc == TOI_DA_MOC) printf("DAY: da nho du %d moc, tu day khong nho them cho moi\n", TOI_DA_MOC);
    return cu;
}


// ----- Từ đây trở xuống chỉ để kiểm tra và đo giờ -----

#ifndef GOP   // ghép vào c/tu_di.c (gcc có -DGOP) thì bỏ phần kiểm tra này, vì một chương trình chỉ được có một main

static FILE *f_vao, *f_mo_ta, *f_boc, *f_ra;             // 4 file mẫu, mở sẵn rồi đọc dần

static FILE* mo(const char* thu_muc, const char* bai, const char* loai) {
    char ten[1000];
    snprintf(ten, sizeof ten, "%s/cho-cu-%s.%s.bin", thu_muc, bai, loai);
    FILE* f = fopen(ten, "rb");
    if (f == NULL) {
        printf("Thieu file: %s\nChay python/do_cho_cu.py %s truoc.\n", ten, bai);
        exit(1);
    }
    return f;
}

// Đọc tiếp so_byte từ file. Thiếu thì dừng, vì so tiếp cũng vô nghĩa. void*: địa chỉ của bất cứ loại nào.
static void doc(FILE* f, void* vao_dau, size_t so_byte) {
    if (fread(vao_dau, 1, so_byte, f) == so_byte) return;
    printf("File mau hong hoac bi cut\nCHUA DAT\n");
    exit(1);
}

static void boc(int n, int chon[SO_LAN_THU][3]) {
    static double so[1 + SO_LAN_THU * 3];
    // Python bốc trong bao nhiêu điểm thì C cũng phải đúng bấy nhiêu, không thì hai bên đã khác nhau từ trước.
    if (fread(so, sizeof so, 1, f_boc) != 1 || so[0] != n) {
        printf("Boc trong %d diem, Python thi khac\nCHUA DAT\n", n);
        exit(1);
    }
    for (int i = 0; i < SO_LAN_THU * 3; i++) chon[i / 3][i % 3] = so[1 + i];
}

// So hai số thực, cho hàm qsort dùng để xếp từ nhỏ tới lớn.
static int nho_hon(const void* a, const void* b) {
    double x = *(const double*)a, y = *(const double*)b;
    return (x > y) - (x < y);
}

// Lưu ra file rồi so với file Python đã lưu: số mốc, số điểm, mô tả phải y hệt, chỗ của điểm lệch dưới 0,001 cm.
// Trả về 1 nếu khớp.
static int so_file_nho(const char* thu_muc, const char* bai) {
    char ten[1000];
    int32_t so[2], n[2];
    FILE* f[2];
    snprintf(ten, sizeof ten, "%s/cho-cu-%s.nho-c.bin", thu_muc, bai);
    if (!luu_moc(ten)) return 0;
    f[0] = mo(thu_muc, bai, "nho-c");
    f[1] = mo(thu_muc, bai, "nho");
    for (int b = 0; b < 2; b++) doc(f[b], &so[b], sizeof so[b]);
    int khop = so[0] == so[1];
    for (int k = 0; khop && k < so[0]; k++) {
        static MoTa mo_ta[2][TOI_DA];
        static double diem[2][TOI_DA][3];
        for (int b = 0; b < 2; b++) {
            doc(f[b], &n[b], sizeof n[b]);
            if (n[b] < 0 || n[b] > TOI_DA) return 0;
            doc(f[b], mo_ta[b], n[b] * sizeof mo_ta[b][0]);
            doc(f[b], diem[b], n[b] * sizeof diem[b][0]);
        }
        khop = n[0] == n[1] && memcmp(mo_ta[0], mo_ta[1], n[0] * sizeof mo_ta[0][0]) == 0;   // memcmp: 0 là giống hệt
        for (int i = 0; khop && i < n[0]; i++) khop = cach(diem[0][i], diem[1][i]) < 1e-5;
    }
    for (int b = 0; b < 2; b++) khop &= fgetc(f[b]) == EOF;   // cả hai phải vừa hết
    for (int b = 0; b < 2; b++) fclose(f[b]);
    return khop;
}

int main(int argc, char** argv) {
    const char* bai = argc > 1 ? argv[1] : "V1_01_easy";
    const char* thu_muc = argc > 2 ? argv[2] : "data/mau";
    f_vao = mo(thu_muc, bai, "vao");
    f_mo_ta = mo(thu_muc, bai, "mota");
    f_boc = mo(thu_muc, bai, "boc");
    f_ra = mo(thu_muc, bai, "ra");
    if (argc > 3) {                                      // có tên bài trước thì làm như vừa bật máy lại
        char ten[1000];
        snprintf(ten, sizeof ten, "%s/cho-cu-%s.nho.bin", thu_muc, argv[3]);
        if (!doc_moc(ten)) {
            printf("Khong doc duoc cac moc da luu: %s\nCHUA DAT\n", ten);
            return 1;
        }
        printf("Da nho san %d moc cua lan truoc\n", m.so_cu);
    }

    // Mỗi hình trong file vao: giờ, vị trí (3), hướng (9), số điểm. Trong file ra: 15 số, xem do_cho_cu.py.
    double v[14], dung[15], lech_cho = 0, lech_goc = 0;
    static double ms[4][TOI_DA_MOC + 1];                 // giờ của từng mốc: tìm, tính chỗ đứng, đặt điểm, tổng
    int so_hinh = 0, khac = 0, so_lan = 0, da_do = 0;
    while (fread(v, sizeof v, 1, f_vao) == 1) {          // đọc tới khi hết file
        static double diem[TOI_DA][2];
        static MoTa mo_ta[TOI_DA];
        ViTri vao, ra;
        NhanRa cu = {.so = -1};
        int n = v[13], biet = 0, so_moc = m.so_moc;
        if (n > TOI_DA) {
            printf("File mau hong: mot hinh co %d diem\nCHUA DAT\n", n);
            exit(1);
        }
        memcpy(vao.cho, v + 1, sizeof vao.cho);
        memcpy(vao.xoay, v + 4, sizeof vao.xoay);
        int can = can_nho(&vao, &ra);
        if (n > 0) {                                     // đọc cả khi C không cần, để còn đọc đúng hình sau
            doc(f_vao, diem, n * sizeof diem[0]);
            doc(f_mo_ta, mo_ta, n * sizeof mo_ta[0]);
        }
        khac += can != (n >= 0);                         // Python và C phải cùng nhớ hoặc cùng bỏ qua
        if (can && n >= 0) cu = nho_hinh(v[0], n, diem, mo_ta, &vao, &ra);
        if (m.so_moc > so_moc) {
            for (int i = 0; i < n; i++) biet += !isnan(m.moc[so_moc].diem[i][0]);
            for (int k = 0; k < 3; k++) ms[k][da_do] = m.ms[k];
            ms[3][da_do++] = m.ms[0] + m.ms[1] + m.ms[2];
        }

        doc(f_ra, dung, sizeof dung);
        khac += cu.so != dung[12] || cu.khop != dung[13] || biet != dung[14];
        double d = cach(ra.cho, dung), vet = 0;
        for (int i = 0; i < 9; i++) vet += pow(ra.xoay[i / 3][i % 3] - dung[3 + i], 2);
        // !(x <= y) chứ không viết x > y, để số hỏng (nan) cũng bị tính là lệch.
        if (!(d <= lech_cho)) lech_cho = d;
        if (!(sqrt(vet / 2) <= lech_goc)) lech_goc = sqrt(vet / 2);
        so_lan += cu.so >= 0;
        so_hinh++;
    }
    // File đáp án và file số đã bốc cũng phải vừa hết, không thì C đã làm thiếu việc.
    khac += fgetc(f_ra) != EOF || fgetc(f_boc) != EOF;

    printf("%s: %d hinh, nho %d moc (%.0f MB cho %d moc), nhan ra cho cu %d lan\n",
           bai, so_hinh, m.so_moc, sizeof m / 1e6, TOI_DA_MOC, so_lan);
    printf("Lech Python nhieu nhat %.2g cm va %.2g do, %d cho khac Python\n", lech_cho * 100, lech_goc * 57.29578, khac);
    int file_khop = so_file_nho(thu_muc, bai);
    printf("File cac moc da luu: %s\n", file_khop ? "giong Python" : "KHAC Python");
    const char* ten[4] = {"Tim moc giong", "Tinh cho dung", "Dat diem", "Ca moc"};
    for (int k = 0; k < 4 && da_do > 0; k++) {
        double tong = 0;
        for (int i = 0; i < da_do; i++) tong += ms[k][i];
        qsort(ms[k], da_do, sizeof(double), nho_hon);
        printf("%-14s trung binh %.2f ms, 99%% duoi %.2f ms, lau nhat %.2f ms\n",
               ten[k], tong / da_do, ms[k][da_do * 99 / 100], ms[k][da_do - 1]);
    }
    int dat = so_hinh > 0 && lech_cho < 1e-5 && lech_goc < 1e-6 && khac == 0 && file_khop;   // 1e-5 m là 0,001 cm
    printf(dat ? "DAT\n" : "CHUA DAT\n");
    return dat ? 0 : 1;
}

#endif
