// PHẦN GHÉP CAMERA + IMU, viết bằng C để chạy trên ARM. Cùng cách tính với python/ghep.py, đọc file đó trước.
//
// Có hai phần:
//   1. loai_sai: lọc điểm dò sai bằng RANSAC (việc 8)
//   2. them_hinh: IMU đoán vị trí, camera sửa lại (việc 12)
//
// Cần có dữ liệu mẫu trước:  .venv\Scripts\python.exe python\do_ghep.py V1_02_medium
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "gcc -O3 c/ghep.c -o /tmp/ghep_c -lm && /tmp/ghep_c V1_02_medium"
// Thử bài giả lập có encoder bánh xe: chạy python\do_banh_xe.py trước, rồi thay V1_02_medium bằng banh_xe.
//
// Ba chỗ tính khác Python cho nhanh, nhưng kết quả như nhau:
//   - Giải phương trình bằng cách Cholesky: tách bảng S thành L x L lật, với L chỉ có nửa dưới.
//   - Mỗi vị trí đã nhớ chỉ dính tới 6 cột của bảng H, các cột khác bằng 0 nên không nhân.
//   - Gom phương trình dần theo từng điểm, không xếp hết thành một bảng to rồi mới gom.
//
// Chạy trên ARM nên dùng số thực 64 bit (double). Mảng cố định, không xin thêm bộ nhớ lúc chạy.

#include <math.h>     // sqrt, sin, cos, fabs
#include <string.h>   // memcpy: chép bộ nhớ, memset: điền số 0, memmove: dời bộ nhớ

#include "chung.h"

#define TOI_DA 200          // một hình nhiều nhất 200 điểm
#define CUA_SO 11           // nhớ vị trí của 11 hình gần nhất
#define IT_HINH_NHAT 4      // điểm phải thấy ở ít nhất 4 hình thì mới dùng
#define DIEM_MOI_HINH 12    // mỗi hình xét nhiều nhất 12 điểm đã theo dõi xong, để ARM kịp giờ
#define GOC 15              // 15 sai số đầu: hướng, vận tốc, vị trí, bias xoay, bias gia tốc
#define RONG_H (6 * CUA_SO)          // mỗi vị trí đã nhớ có 6 sai số: 3 hướng, 3 vị trí
#define RONG_P (GOC + RONG_H)        // 81
#define HANG (2 * CUA_SO)            // một điểm thấy ở 11 hình thì có 22 phương trình

// Mỗi thứ bắt đầu từ hàng nào trong bảng P.
enum { HUONG = 0, TOC = 3, VT = 6, B_XOAY = 9, B_GIA = 12 };

// Các số này phải giống python/ghep.py và python/loai_sai.py.
#define TIEU_CU 458.654
#define NHIEU_DIEM (1.0 / TIEU_CU)
#define NHIEU_DUNG 0.02
#define NHIEU_BANH_XE 0.01      // tốc độ bánh xe lệch khoảng 1 cm/giây
#define GIAY_DUNG_YEN 4
#define TROI_DUNG_YEN 0.3       // điểm trôi dưới 0,3 điểm ảnh thì coi như camera chưa nhúc nhích
#define CHO_DUNG_YEN 0.5        // chưa nhúc nhích suốt 0,5 giây thì mới chắc là đứng yên
#define TROI_MOI_NHO 6          // điểm trôi 6 điểm ảnh kể từ hình đã nhớ gần nhất thì mới nhớ thêm hình mới
#define CHO_MOI_NHO 0.3         // nhưng quá 0,3 giây thì vẫn nhớ
#define CHO_TIN_BANH_XE 3       // bánh xe nói khác hẳn bộ lọc suốt 3 giây mà camera không bênh bộ lọc thì tin bánh xe
#define TRONG_LUC 9.81
#define SO_LAN_THU 100
#define LECH_TOI_DA 2.0

// Camera gắn lệch so với IMU thế nào. Robot khác thì phải đo lại.
static const double XOAY_CAM[3][3] = {{0.0148655429818, -0.999880929698, 0.00414029679422},
                                      {0.999557249008, 0.0149672133247, 0.025715529948},
                                      {-0.0257744366974, 0.00375618835797, 0.999660727178}};
static const double CHO_CAM[3] = {-0.0216401454975, -0.064676986768, 0.00981073058949};
static const double NHIEU_IMU[4] = {1.6968e-4, 2.0e-3, 1.9393e-5, 3.0e-3};   // xoay, gia tốc, hai tốc độ trôi

// Sổ ghi một điểm: đã thấy ở những hình nào, theo hướng nào.
typedef struct { int so_hieu, n, hinh[CUA_SO]; double thay[CUA_SO][2]; } Vet;

// Một hình giữ lại để so xem điểm trôi bao xa: chụp lúc nào, có n điểm nào, ở đâu.
typedef struct { double gio; int n, so[TOI_DA]; double diem[TOI_DA][2]; } HinhGiu;

// Toàn bộ trí nhớ của phần ghép. static ở đầu file: chỉ file này dùng, và ban đầu toàn số 0.
static struct {
    int da_chay, i;                  // đã bắt đầu chưa, và lần đo IMU đang dùng tới
    ViTri o;                         // vị trí bây giờ
    double toc[3], b_xoay[3], b_gia[3];
    ViTri cu[CUA_SO];                // cửa sổ các vị trí cũ
    int so_cu;                       // đang nhớ mấy vị trí
    double P[RONG_P][RONG_P];        // độ không chắc, chỉ dùng GOC + 6 * so_cu hàng đầu
    Vet vet[2 * TOI_DA];             // điểm đang thấy, cộng điểm mất dấu ở các hình không nhớ
    int so_vet, so_dung;
    HinhGiu dung;                    // để biết có đang đứng yên không
    HinhGiu moc;                     // hình gần nhất nằm trong cửa sổ, để biết đã nên nhớ thêm chưa
    double gio_banh;                 // lần gần nhất biết chắc bộ lọc còn đúng: bánh xe hoặc camera nói giống nó
} m;


// ----- Phép tính nhỏ với bảng 3 x 3 -----

// r = a x b. "const" là hứa không sửa bảng đó. r không được trùng với a hay b.
static void nhan3(const double a[3][3], const double b[3][3], double r[3][3]) {
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
}

static void xoay_vec(const double a[3][3], const double v[3], double r[3]) {
    for (int i = 0; i < 3; i++) r[i] = a[i][0] * v[0] + a[i][1] * v[1] + a[i][2] * v[2];
}

// Bảng sao cho cheo(a) x b là tích có hướng của a và b.
static void cheo(const double v[3], double r[3][3]) {
    double k[3][3] = {{0, -v[2], v[1]}, {v[2], 0, -v[0]}, {-v[1], v[0], 0}};
    memcpy(r, k, sizeof k);
}

// Bảng xoay khi quay một góc nhỏ (công thức Rodrigues).
static void xoay_them(const double goc[3], double r[3][3]) {
    double lon = sqrt(goc[0] * goc[0] + goc[1] * goc[1] + goc[2] * goc[2]);
    double k[3][3], kk[3][3], truc[3] = {0, 0, 0};
    if (lon >= 1e-9)                                     // gần như không quay thì để trục bằng 0
        for (int i = 0; i < 3; i++) truc[i] = goc[i] / lon;
    cheo(truc, k);
    nhan3(k, k, kk);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r[i][j] = (i == j) + sin(lon) * k[i][j] + (1 - cos(lon)) * kk[i][j];
}


// ----- Giải phương trình -----

// Tách bảng đối xứng S (n x n, mỗi hàng cách nhau rong số) thành L x L lật, ghi L đè lên nửa dưới.
// Trả về 0 nếu S không "dương": có hướng mà bảng này cho ra số âm hoặc 0.
static int cholesky(double* S, int n, int rong) {
    for (int i = 0; i < n; i++) {
        double* a = S + i * rong;                        // a: địa chỉ của hàng i
        for (int j = 0; j <= i; j++) {
            const double* b = S + j * rong;
            double t = a[j];
            for (int k = 0; k < j; k++) t -= a[k] * b[k];
            if (j < i) a[j] = t / b[j];
            else if (t > 0) a[i] = sqrt(t);
            else return 0;
        }
    }
    return 1;
}

// Giải L x y = v, ghi y đè lên v.
static void giai_xuoi(const double* L, int n, int rong, double* v) {
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < i; k++) v[i] -= L[i * rong + k] * v[k];
        v[i] /= L[i * rong + i];
    }
}

// Giải S x y = v với S là bảng 3 x 3 đối xứng, ghi y đè lên v.
static int giai3(double S[3][3], double v[3]) {
    if (!cholesky(&S[0][0], 3, 3)) return 0;
    giai_xuoi(&S[0][0], 3, 3, v);
    for (int i = 2; i >= 0; i--) {                       // rồi giải L lật x y = v, đi từ dưới lên
        for (int k = i + 1; k < 3; k++) v[i] -= S[k][i] * v[k];
        v[i] /= S[i][i];
    }
    return 1;
}

// Phép Householder: tìm v sao cho "lật gương" theo v thì cột x chỉ còn số đầu khác 0.
// Lật gương không làm đổi độ dài nên không làm sai phương trình. Trả về hệ số, 0 nghĩa là khỏi lật.
// x được đổi thành v.
static double guong(double* x, int n) {
    double d = 0;
    for (int i = 0; i < n; i++) d += x[i] * x[i];
    if (d == 0) return 0;
    x[0] += x[0] > 0 ? sqrt(d) : -sqrt(d);               // chọn dấu để không trừ hai số gần bằng nhau
    d = 0;
    for (int i = 0; i < n; i++) d += x[i] * x[i];
    return 2 / d;
}

// Lật gương một cột: y = y - he_so * v * (v . y). Hai số liền nhau trong cột cách nhau buoc ô.
static void lat(const double* v, double he_so, double* y, int n, int buoc) {
    double t = 0;
    for (int i = 0; i < n; i++) t += v[i] * y[i * buoc];
    t *= he_so;
    for (int i = 0; i < n; i++) y[i * buoc] -= t * v[i];
}


// ----- Phần 1: lọc điểm dò sai -----

// Đổi vị trí trên hình thành hướng nhìn, đã sửa méo ống kính. Không có công thức ngược,
// nên đoán rồi chỉnh 5 lần, như undistortPoints của OpenCV.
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

// Từ 8 cặp hướng nhìn, đoán ra quy luật E (9 số). Mỗi cặp cho một phương trình b . E . a = 0.
// E phải vuông góc với cả 8 hàng hệ số. Lật gương 8 lần cho 8 hàng đó nằm gọn trong 8 chiều đầu,
// thì chiều thứ 9 chính là E. Lật ngược lại là ra.
static void doan_quy_luat(const double a[][2], const double b[][2], const int* chon, double E[9]) {
    double A[8][9], he_so[8];
    for (int i = 0; i < 8; i++) {
        double ta[3] = {a[chon[i]][0], a[chon[i]][1], 1}, tb[3] = {b[chon[i]][0], b[chon[i]][1], 1};
        for (int j = 0; j < 9; j++) A[i][j] = tb[j / 3] * ta[j % 3];
    }
    for (int i = 0; i < 8; i++) {
        he_so[i] = guong(&A[i][i], 9 - i);
        for (int k = i + 1; k < 8; k++) lat(&A[i][i], he_so[i], &A[k][i], 9 - i, 1);
    }
    for (int j = 0; j < 9; j++) E[j] = j == 8;
    for (int i = 7; i >= 0; i--) lat(&A[i][i], he_so[i], &E[i], 9 - i, 1);
}

// Đầu vào: n cặp vị trí trên hai hình, và các số thứ tự bốc sẵn. giu: 1 là giữ, 0 là bỏ.
// chon[lần][8] do bên gọi bốc ngẫu nhiên. Trả về số cặp được giữ.
int loai_sai(const double truoc[][2], const double nay[][2], int n, const int chon[SO_LAN_THU][8], Byte* giu) {
    static double a[TOI_DA][2], b[TOI_DA][2];
    Byte theo[TOI_DA];
    int nhieu_nhat = 0;
    memset(giu, 0, n);
    if (n < 8) return 0;
    for (int i = 0; i < n; i++) {
        sua_meo(truoc[i][0], truoc[i][1], a[i]);
        sua_meo(nay[i][0], nay[i][1], b[i]);
    }
    for (int lan = 0; lan < SO_LAN_THU; lan++) {
        double E[9];
        int dem = 0;
        doan_quy_luat(a, b, chon[lan], E);
        for (int i = 0; i < n; i++) {
            double ax = a[i][0], ay = a[i][1], bx = b[i][0], by = b[i][1];
            double u0 = E[0] * ax + E[1] * ay + E[2], u1 = E[3] * ax + E[4] * ay + E[5];   // đường ở hình này
            double v0 = E[0] * bx + E[3] * by + E[6], v1 = E[1] * bx + E[4] * by + E[7];   // đường ở hình trước
            double tu = TIEU_CU * (bx * u0 + by * u1 + E[6] * ax + E[7] * ay + E[8]);
            // Lệch = |tu| / căn(mẫu). So bình phương hai vế thì khỏi chia và khỏi lấy căn.
            theo[i] = tu * tu < LECH_TOI_DA * LECH_TOI_DA * (u0 * u0 + u1 * u1 + v0 * v0 + v1 * v1);
            dem += theo[i];
        }
        if (dem > nhieu_nhat) {
            nhieu_nhat = dem;
            memcpy(giu, theo, n);
        }
    }
    return nhieu_nhat;
}


// ----- Phần 2: ghép camera với IMU -----

static int co_P(void) { return GOC + 6 * m.so_cu; }      // bảng P đang dùng mấy hàng

// Sửa mọi thứ theo độ lệch đo được.
// H có hang hàng, cot cột, mỗi hàng cách nhau rong số. Cột đầu của H ứng với sai số thứ dau trong P.
// Công thức như Python: S = H P Ht + nhiễu, K = P Ht / S, P = P - K H P, sửa = K x lệch.
static void sua(const double* H, int hang, int cot, int rong, int dau, double* lech, double nhieu) {
    static double W[RONG_H][RONG_P], S[RONG_H][RONG_H];
    double d[RONG_P] = {0}, R[3][3], t[3][3], v[3];
    int n = co_P();

    // W = H x P. Phần lớn H là số 0 nên gặp 0 thì bỏ qua.
    for (int i = 0; i < hang; i++) {
        memset(W[i], 0, sizeof W[i]);
        for (int j = 0; j < cot; j++) {
            double h = H[i * rong + j];
            if (h == 0) continue;
            const double* p = m.P[dau + j];
            for (int k = 0; k < n; k++) W[i][k] += h * p[k];
        }
    }
    for (int k = 0; k < hang; k++) {
        int j0 = 0;
        while (j0 < cot - 1 && H[k * rong + j0] == 0) j0++;      // các số 0 ở đầu hàng
        for (int i = k; i < hang; i++) {                          // S đối xứng nên chỉ tính nửa dưới
            double tong = i == k ? nhieu * nhieu : 0;
            for (int j = j0; j < cot; j++) tong += W[i][dau + j] * H[k * rong + j];
            S[i][k] = tong;
        }
    }
    if (!cholesky(&S[0][0], hang, RONG_H)) return;                // không xảy ra khi nhiễu lớn hơn 0
    giai_xuoi(&S[0][0], hang, RONG_H, lech);
    // Giải L x W mới = W. Khi đó K H P = W lật x W, và phần phải sửa = W lật x lệch.
    for (int i = 0; i < hang; i++) {
        for (int j = 0; j < i; j++)
            for (int k = 0; k < n; k++) W[i][k] -= S[i][j] * W[j][k];
        for (int k = 0; k < n; k++) {
            W[i][k] /= S[i][i];
            d[k] += W[i][k] * lech[i];
        }
        for (int a = 0; a < n; a++)
            for (int b = 0; b <= a; b++) m.P[a][b] -= W[i][a] * W[i][b];
    }
    for (int a = 0; a < n; a++)
        for (int b = 0; b < a; b++) m.P[b][a] = m.P[a][b];        // chép nửa dưới lên nửa trên

    // Sửa vị trí bây giờ, rồi sửa luôn các vị trí đã nhớ.
    for (int i = -1; i < m.so_cu; i++) {
        ViTri* o = i < 0 ? &m.o : &m.cu[i];
        const double *dh = i < 0 ? d + HUONG : d + GOC + 6 * i, *dv = i < 0 ? d + VT : d + GOC + 6 * i + 3;
        xoay_them(dh, R);
        nhan3(R, o->xoay, t);                 // o->xoay: phần xoay của gói mà o đang trỏ tới
        memcpy(o->xoay, t, sizeof t);
        xoay_vec(R, o->cho, v);
        for (int k = 0; k < 3; k++) o->cho[k] = v[k] + dv[k];
        if (i < 0) {
            xoay_vec(R, m.toc, v);
            for (int k = 0; k < 3; k++) {
                m.toc[k] = v[k] + d[TOC + k];
                m.b_xoay[k] += d[B_XOAY + k];
                m.b_gia[k] += d[B_GIA + k];
            }
        }
    }
}

// Lúc bắt đầu: n lần đo IMU khi đứng yên cho biết bias xoay và hướng lên trời.
static void bat_dau(const Imu* imu, int n) {
    double gia[3] = {0}, H[3][GOC] = {{0}}, lech[3], g[3][3], v[3];
    for (int k = 0; k < 3; k++) {
        m.b_xoay[k] = 0;
        for (int i = 0; i < n; i++) {
            m.b_xoay[k] += imu[i].xoay[k] / n;
            gia[k] += imu[i].gia[k] / n;
        }
    }
    // Trục quay vuông góc với hướng lên trời và trục z: tích có hướng là (y, -x, 0).
    double ngang = sqrt(gia[0] * gia[0] + gia[1] * gia[1]), goc = atan2(ngang, gia[2]);
    double quay[3] = {0, 0, 0};
    if (ngang > 1e-12) {
        quay[0] = gia[1] / ngang * goc;
        quay[1] = -gia[0] / ngang * goc;
    }
    xoay_them(quay, m.o.xoay);

    const double khong_chac[GOC] = {0.1, 0.1, 1e-3, 0.02, 0.02, 0.02, 1e-3, 1e-3, 1e-3,
                                    5e-3, 5e-3, 5e-3, 0.5, 0.5, 0.5};
    for (int i = 0; i < GOC; i++) m.P[i][i] = khong_chac[i] * khong_chac[i];
    // Nghiêng sai và bias gia tốc sai luôn đi cùng nhau, vì cộng lại phải đúng bằng trọng lực.
    const double troi[3] = {0, 0, TRONG_LUC};
    cheo(troi, g);
    xoay_vec(m.o.xoay, gia, v);
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            H[i][HUONG + j] = -g[i][j];
            H[i][B_GIA + j] = -m.o.xoay[i][j];
        }
        lech[i] = troi[i] - v[i];
    }
    sua(&H[0][0], 3, GOC, GOC, 0, lech, 0.02);
}

// r = a x b với bảng 15 x 15.
static void nhan15(double a[GOC][GOC], double b[GOC][GOC], double r[GOC][GOC]) {
    memset(r, 0, sizeof(double) * GOC * GOC);
    for (int i = 0; i < GOC; i++)
        for (int k = 0; k < GOC; k++) {
            double h = a[i][k];
            if (h == 0) continue;                        // bảng này cũng nhiều số 0
            for (int j = 0; j < GOC; j++) r[i][j] += h * b[k][j];
        }
}

// Bước 1: cộng dồn so_lan lần đo IMU giữa hai hình, và tính đoán đó kém chắc đi bao nhiêu.
static void doan(const Imu* imu, int so_lan) {
    static double A[GOC][GOC], AA[GOC][GOC], B[GOC][GOC], P[GOC][GOC], t[GOC][GOC], doi[GOC][GOC];
    static double T[GOC][RONG_H];
    const double troi[3] = {0, 0, TRONG_LUC};
    int n = co_P();
    for (int i = 0; i < GOC; i++)
        for (int j = 0; j < GOC; j++) {
            doi[i][j] = i == j;
            P[i][j] = m.P[i][j];
        }

    for (int l = 0; l + 1 < so_lan; l++) {
        const Imu *x = &imu[l], *y = &imu[l + 1];
        double giay = (y->gio - x->gio) / 1e9, g[3][3], c[3][3], toc_r[3][3], vt_r[3][3];
        cheo(troi, g);
        cheo(m.toc, c);
        nhan3(c, m.o.xoay, toc_r);
        cheo(m.o.cho, c);
        nhan3(c, m.o.xoay, vt_r);
        // A: mỗi loại sai số kéo theo sai số khác nhanh cỡ nào.
        memset(A, 0, sizeof A);
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++) {
                A[HUONG + i][B_XOAY + j] = -m.o.xoay[i][j];
                A[TOC + i][HUONG + j] = -g[i][j];
                A[TOC + i][B_XOAY + j] = -toc_r[i][j];
                A[TOC + i][B_GIA + j] = -m.o.xoay[i][j];
                A[VT + i][TOC + j] = i == j;
                A[VT + i][B_XOAY + j] = -vt_r[i][j];
            }
        nhan15(A, A, AA);
        for (int i = 0; i < GOC; i++)
            for (int j = 0; j < GOC; j++) B[i][j] = (i == j) + A[i][j] * giay + AA[i][j] * giay * giay / 2;

        // P mới = B x P x B lật. P đối xứng nên B x (B x P) lật cũng ra đúng bảng đó.
        nhan15(B, P, t);
        for (int i = 0; i < GOC; i++)
            for (int j = 0; j < i; j++) {
                double giu = t[i][j];
                t[i][j] = t[j][i];
                t[j][i] = giu;
            }
        nhan15(B, t, P);
        // Nhiễu của IMU đi vào y như bias: lấy luôn các cột bias của A.
        for (int i = 0; i < B_XOAY; i++)
            for (int j = 0; j < B_XOAY; j++)
                for (int k = 0; k < 6; k++) {
                    double nh = NHIEU_IMU[k / 3];
                    P[i][j] += A[i][B_XOAY + k] * A[j][B_XOAY + k] * nh * nh * giay;
                }
        for (int k = 0; k < 6; k++) P[B_XOAY + k][B_XOAY + k] += NHIEU_IMU[2 + k / 3] * NHIEU_IMU[2 + k / 3] * giay;
        nhan15(B, doi, t);
        memcpy(doi, t, sizeof t);

        // Đi tới lần đo kế tiếp, giống mot_buoc trong python/vi_tri_imu.py.
        double quay[3], g0[3], g1[3], a0[3], a1[3], R[3][3], moi[3][3];
        for (int k = 0; k < 3; k++) {
            quay[k] = ((x->xoay[k] - m.b_xoay[k]) + (y->xoay[k] - m.b_xoay[k])) / 2 * giay;
            g0[k] = x->gia[k] - m.b_gia[k];
            g1[k] = y->gia[k] - m.b_gia[k];
        }
        xoay_them(quay, R);
        nhan3(m.o.xoay, R, moi);
        xoay_vec(m.o.xoay, g0, a0);
        xoay_vec(moi, g1, a1);
        for (int k = 0; k < 3; k++) {
            double day = (a0[k] + a1[k]) / 2 - troi[k];
            m.o.cho[k] += m.toc[k] * giay + day * giay * giay / 2;
            m.toc[k] += day * giay;
        }
        memcpy(m.o.xoay, moi, sizeof moi);
    }

    // Liên hệ giữa vị trí bây giờ và các vị trí đã nhớ cũng đổi theo.
    memset(T, 0, sizeof T);
    for (int i = 0; i < GOC; i++)
        for (int k = 0; k < GOC; k++)
            for (int j = GOC; j < n; j++) T[i][j - GOC] += doi[i][k] * m.P[k][j];
    for (int i = 0; i < GOC; i++) {
        memcpy(m.P[i], P[i], sizeof P[i]);
        for (int j = GOC; j < n; j++) m.P[i][j] = m.P[j][i] = T[i][j - GOC];
    }
}

// Bước 2: chép vị trí bây giờ vào cửa sổ, chép luôn độ không chắc của nó.
static void nho_vi_tri(void) {
    int n = co_P();
    m.cu[m.so_cu++] = m.o;                               // x++: dùng x rồi mới cộng 1
    for (int i = 0; i < 6; i++) memcpy(m.P[n + i], m.P[i < 3 ? i : VT + i - 3], n * sizeof(double));
    for (int k = 0; k < n + 6; k++)
        for (int i = 0; i < 6; i++) m.P[k][n + i] = m.P[k][i < 3 ? i : VT + i - 3];
}

// Bỏ vị trí cũ nhất: dồn các hàng và cột phía sau lên 6 chỗ.
static void quen_vi_tri_cu(void) {
    int n = co_P();
    for (int i = 0; i < n; i++) memmove(&m.P[i][GOC], &m.P[i][GOC + 6], (n - GOC - 6) * sizeof(double));
    memmove(m.P[GOC], m.P[GOC + 6], (n - GOC - 6) * sizeof m.P[0]);
    memmove(&m.cu[0], &m.cu[1], (CUA_SO - 1) * sizeof m.cu[0]);
    m.so_cu--;
}

// Đứng ở từng chỗ (cam) thì thấy điểm ở đâu? lech: thấy thật trừ đoán. doc: lech đổi thế nào khi điểm dời.
// xa: điểm cách camera bao nhiêu về phía trước.
static void chieu(const ViTri* const* cam, const Vet* v, const double diem[3],
                  double lech[HANG], double doc[HANG][3], double xa[CUA_SO]) {
    for (int k = 0; k < v->n; k++) {
        const double (*R)[3] = cam[k]->xoay;             // R: bảng xoay của camera lúc đó
        double d[3], p[3];
        for (int i = 0; i < 3; i++) d[i] = diem[i] - cam[k]->cho[i];
        for (int i = 0; i < 3; i++) p[i] = R[0][i] * d[0] + R[1][i] * d[1] + R[2][i] * d[2];   // nhân R lật
        xa[k] = p[2];
        double z = fabs(p[2]) < 1e-6 ? 1e-6 : p[2], x = p[0] / z, y = p[1] / z;
        lech[2 * k] = v->thay[k][0] - x;
        lech[2 * k + 1] = v->thay[k][1] - y;
        for (int i = 0; i < 3; i++) {
            doc[2 * k][i] = (R[i][0] - x * R[i][2]) / z;
            doc[2 * k + 1][i] = (R[i][1] - y * R[i][2]) / z;
        }
    }
}

// Bước 3: điểm nằm ở đâu trong phòng? Trả về 0 nếu không tính chắc được.
static int tinh_cho(const ViTri* const* cam, const Vet* v, double diem[3], double lech[HANG], double doc[HANG][3]) {
    double tong[3][3] = {{0}}, ve[3] = {0}, thu[3][3], khong[3] = {0}, xa[CUA_SO];
    for (int k = 0; k < v->n; k++) {
        double nhin[3] = {v->thay[k][0], v->thay[k][1], 1}, tia[3];
        xoay_vec(cam[k]->xoay, nhin, tia);
        double dai = sqrt(tia[0] * tia[0] + tia[1] * tia[1] + tia[2] * tia[2]);
        for (int i = 0; i < 3; i++) tia[i] /= dai;
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++) {
                double vuong = (i == j) - tia[i] * tia[j];
                tong[i][j] += vuong;
                ve[i] += vuong * cam[k]->cho[j];
            }
    }
    // Các tia gần như song song thì không biết điểm xa bao nhiêu. Python xem số riêng nhỏ nhất của tong.
    // Cách tương đương: trừ bớt mức đó trên đường chéo, còn "dương" thì là đủ lớn.
    memcpy(thu, tong, sizeof thu);
    for (int i = 0; i < 3; i++) thu[i][i] -= 1e-4 * v->n;
    if (!giai3(thu, khong) || !giai3(tong, ve)) return 0;
    memcpy(diem, ve, sizeof ve);

    for (int lan = 0; lan < 4; lan++) {                  // chỉnh lại vài lần cho khớp với chỗ thấy trên hình
        double S[3][3] = {{0}}, t[3] = {0};
        chieu(cam, v, diem, lech, doc, xa);
        for (int r = 0; r < 2 * v->n; r++)
            for (int i = 0; i < 3; i++) {
                t[i] += doc[r][i] * lech[r];
                for (int j = 0; j < 3; j++) S[i][j] += doc[r][i] * doc[r][j];
            }
        if (!giai3(S, t)) return 0;
        for (int i = 0; i < 3; i++) diem[i] += t[i];
    }
    chieu(cam, v, diem, lech, doc, xa);
    double tb = 0;
    for (int r = 0; r < 2 * v->n; r++) tb += lech[r] * lech[r] / (2 * v->n);
    // Điểm phải nằm trước camera, từ 0,2 tới 30 m, và khớp trong khoảng 3 điểm ảnh.
    for (int k = 0; k < v->n; k++)
        if (!(xa[k] >= 0.2 && xa[k] <= 30)) return 0;
    return sqrt(tb) <= 3 * NHIEU_DIEM;
}

// 95% trường hợp bình thường thì tổng bình phương độ lệch của n phép đo nhỏ hơn số này.
static double muc_cho_phep(int n) {
    double t = 1 - 2 / (9.0 * n) + 1.645 * sqrt(2 / (9.0 * n));
    return n * t * t * t;
}

// Sửa theo bánh xe: xe chạy tới với tốc độ toc_banh (m/giây), không trượt ngang, không bay lên.
// Trả về 1 nếu số đo hợp với điều bộ lọc đang nghĩ. Không hợp thì chắc là bánh trượt: bỏ, trừ khi phai_tin là 1.
// shortcut: coi IMU nằm ngay giữa trục bánh xe, xem ghi chú ở sua_banh_xe trong python/ghep.py.
static int sua_banh_xe(double toc_banh, int phai_tin) {
    double H[3][3], lech[3] = {toc_banh, 0, 0}, S[3][3], thu[3], tong = 0;
    // H đổi vận tốc từ căn phòng sang thân xe. Trục x, y, z của xe là trục z, -x, -y của camera,
    // mà trục của camera trong căn phòng chính là các cột của bảng cam.
    double cam[3][3];
    nhan3(m.o.xoay, XOAY_CAM, cam);
    for (int k = 0; k < 3; k++) {
        H[0][k] = cam[k][2];
        H[1][k] = -cam[k][0];
        H[2][k] = -cam[k][1];
    }
    for (int i = 0; i < 3; i++) {
        for (int k = 0; k < 3; k++) lech[i] -= H[i][k] * m.toc[k];           // đo được trừ đi đoán
        for (int j = 0; j < 3; j++) {                                        // S = H P Ht + nhiễu
            S[i][j] = i == j ? NHIEU_BANH_XE * NHIEU_BANH_XE : 0;
            for (int a = 0; a < 3; a++)
                for (int b = 0; b < 3; b++) S[i][j] += H[i][a] * m.P[TOC + a][TOC + b] * H[j][b];
        }
    }
    // Lệch lớn cỡ này có bình thường không? Cùng cách kiểm tra với các điểm.
    memcpy(thu, lech, sizeof thu);
    int hop = cholesky(&S[0][0], 3, 3);
    giai_xuoi(&S[0][0], 3, 3, thu);
    for (int i = 0; i < 3; i++) tong += thu[i] * thu[i];
    hop = hop && tong < muc_cho_phep(3);                                     // &&: cả hai cùng đúng
    if (hop || phai_tin) sua(&H[0][0], 3, 3, 3, TOC, lech, NHIEU_BANH_XE);   // ||: một trong hai đúng là được
    return hop;
}

// Bảng gom phương trình của mọi điểm: nửa trên của G, và độ lệch đi kèm.
static double G[RONG_H][RONG_H], g_lech[RONG_H];

// Gom thêm hang phương trình vào G. Lật gương từng cột để các hàng mới thành số 0, dồn hết vào G.
// H lưu theo CỘT (H[cột][hàng]) vì phép lật gương đi dọc theo cột.
static void gom(double H[RONG_H][HANG], double* lech, int hang, int dau) {
    double v[HANG + 1];
    for (int c = dau; c < 6 * m.so_cu; c++) {
        v[0] = G[c][c];
        memcpy(v + 1, H[c], hang * sizeof(double));
        double he_so = guong(v, hang + 1);
        if (he_so == 0) continue;
        for (int k = c; k <= 6 * m.so_cu; k++) {         // cột cuối cùng là độ lệch
            double* dau_cot = k < 6 * m.so_cu ? &G[c][k] : &g_lech[c];
            double* cot = k < 6 * m.so_cu ? H[k] : lech;
            double t = v[0] * *dau_cot;                  // *dau_cot: số nằm ở địa chỉ đó
            for (int r = 0; r < hang; r++) t += v[r + 1] * cot[r];
            t *= he_so;
            *dau_cot -= t * v[0];
            for (int r = 0; r < hang; r++) cot[r] -= t * v[r + 1];
        }
    }
}

// Một điểm đã theo dõi xong: kiểm tra, rồi gom phương trình của nó. Trả về 1 nếu dùng được.
static int dung_diem(const ViTri cam_cu[CUA_SO], const Vet* v) {
    static double H[RONG_H][HANG];
    const ViTri* cam[CUA_SO];
    double diem[3], lech[HANG], doc[HANG][3], ch[3][3], h[CUA_SO][2][6], S[HANG][HANG], g[3][HANG], he_so[3], thu[HANG];
    int hang = 2 * v->n, con = hang - 3;
    for (int k = 0; k < v->n; k++) cam[k] = &cam_cu[v->hinh[k]];
    if (!tinh_cho(cam, v, diem, lech, doc)) return 0;

    // h[k]: hướng (3 cột) và vị trí (3 cột) của hình k sai đi thì độ lệch đổi bao nhiêu.
    cheo(diem, ch);
    for (int k = 0; k < v->n; k++)
        for (int r = 0; r < 2; r++)
            for (int i = 0; i < 3; i++) {
                const double* d = doc[2 * k + r];
                h[k][r][i] = d[0] * ch[0][i] + d[1] * ch[1][i] + d[2] * ch[2][i];
                h[k][r][3 + i] = -d[i];
            }
    // S = H P Ht + nhiễu: độ lệch lớn cỡ nào thì bình thường. Làm từng cặp hình, mỗi cặp chỉ 6 x 6 số.
    for (int a = 0; a < v->n; a++)
        for (int b = 0; b <= a; b++)
            for (int r = 0; r < 2; r++) {
                double hp[6] = {0};
                for (int i = 0; i < 6; i++)
                    for (int j = 0; j < 6; j++)
                        hp[j] += h[a][r][i] * m.P[GOC + 6 * v->hinh[a] + i][GOC + 6 * v->hinh[b] + j];
                for (int s = 0; s < 2; s++) {
                    double t = a == b && r == s ? NHIEU_DIEM * NHIEU_DIEM : 0;
                    for (int j = 0; j < 6; j++) t += hp[j] * h[b][s][j];
                    S[2 * a + r][2 * b + s] = S[2 * b + s][2 * a + r] = t;
                }
            }

    // Chỗ của điểm cũng chỉ là tính ra, có thể sai. Mẹo của MSCKF: lật gương 3 lần cho 3 cột của doc dồn hết
    // vào 3 hàng đầu, rồi bỏ 3 hàng đó. Các hàng còn lại không dính tới sai số của điểm nữa.
    for (int c = 0; c < 3; c++) {
        for (int r = c; r < hang; r++) g[c][r] = doc[r][c];
        he_so[c] = guong(&g[c][c], hang - c);
        for (int k = c + 1; k < 3; k++) lat(&g[c][c], he_so[c], &doc[c][k], hang - c, 3);
        lat(&g[c][c], he_so[c], &lech[c], hang - c, 1);
        for (int k = 0; k < hang; k++) lat(&g[c][c], he_so[c], &S[c][k], hang - c, HANG);   // lật các cột của S
        for (int k = 0; k < hang; k++) lat(&g[c][c], he_so[c], &S[k][c], hang - c, 1);      // rồi các hàng
    }
    // Lệch quá mức bình thường thì là điểm dò sai hoặc vật đang chạy: bỏ.
    memcpy(thu, lech + 3, con * sizeof(double));
    if (!cholesky(&S[3][3], con, HANG)) return 0;
    giai_xuoi(&S[3][3], con, HANG, thu);
    double tong = 0;
    for (int i = 0; i < con; i++) tong += thu[i] * thu[i];
    if (!(tong < muc_cho_phep(con))) return 0;

    // Xếp thành bảng đầy đủ, lật gương y như trên, rồi gom vào G.
    memset(H, 0, sizeof H);
    for (int k = 0; k < v->n; k++)
        for (int i = 0; i < 6; i++) {
            double* cot = H[6 * v->hinh[k] + i];
            cot[2 * k] = h[k][0][i];
            cot[2 * k + 1] = h[k][1][i];
            for (int c = 0; c < 3; c++) lat(&g[c][c], he_so[c], cot + c, hang - c, 1);
            memmove(cot, cot + 3, con * sizeof(double));             // bỏ 3 hàng đầu
        }
    gom(H, lech + 3, con, 6 * v->hinh[0]);
    return 1;
}

// So hai số thực, cho hàm qsort dùng để xếp từ nhỏ tới lớn.
static int nho_hon(const void* a, const void* b) {
    double x = *(const double*)a, y = *(const double*)b;
    return (x > y) - (x < y);
}

// Các điểm trôi bao nhiêu so với hình cu đã giữ lại, lấy số đứng giữa.
// Không có điểm chung thì trả về INFINITY (vô cực), coi như trôi rất xa.
// Số hiệu phải xếp tăng dần, nên đi song song hai danh sách là tìm được điểm chung.
static double troi_giua(const HinhGiu* cu, int n, const int* so, const double diem[][2]) {
    double d[TOI_DA];
    int co = 0;
    for (int i = 0, j = 0; i < n && j < cu->n;) {
        if (so[i] < cu->so[j]) i++;
        else if (so[i] > cu->so[j]) j++;
        else {
            d[co++] = hypot(diem[i][0] - cu->diem[j][0], diem[i][1] - cu->diem[j][1]);   // hypot: cạnh huyền
            i++;
            j++;
        }
    }
    if (co == 0) return INFINITY;
    qsort(d, co, sizeof(double), nho_hon);
    return (d[(co - 1) / 2] + d[co / 2]) / 2;
}

// Giữ hình này lại vào h, các hình sau sẽ so với nó.
static void giu_de_so(HinhGiu* h, double gio, int n, const int* so, const double diem[][2]) {
    h->gio = gio;
    h->n = n;
    memcpy(h->so, so, n * sizeof(int));
    memcpy(h->diem, diem, n * sizeof diem[0]);
}

// Nhận một hình mới. imu: mọi lần đo từ đầu bài, n_imu: có bao nhiêu lần.
// so, diem: điểm số mấy đang thấy ở đâu trên hình, số hiệu xếp tăng dần.
// toc_banh: tốc độ bánh xe lúc chụp (m/giây, lùi thì âm). Không có thì đưa NAN (không phải số).
// Trả về 0 nếu còn đang đứng yên lúc đầu để tìm hướng. Vị trí nằm trong m.o.
int them_hinh(const Imu* imu, int n_imu, double gio, int n, const int* so, const double diem[][2], double toc_banh) {
    int j = m.i < 1 ? 1 : m.i;
    while (j < n_imu - 1 && imu[j].gio < gio) j++;       // lần đo đầu tiên không sớm hơn hình
    if (gio - imu[j - 1].gio < imu[j].gio - gio) j--;    // lần đo ngay trước đó gần hơn thì lấy nó

    if (!m.da_chay) {
        giu_de_so(&m.dung, gio, n, so, diem);
        m.gio_banh = gio;
        m.da_chay = gio - imu[0].gio >= GIAY_DUNG_YEN * 1e9;
        if (m.da_chay) {
            bat_dau(imu, j + 1);
            m.i = j;
        }
        return m.da_chay;
    }
    doan(imu + m.i, j + 1 - m.i);
    m.i = j;
    // Lệch nhau quá lâu thì phải tin bánh xe, không thì lỡ bộ lọc sai là từ đó bỏ hết mọi số đo đúng.
    // isfinite: là số bình thường. Không có số đo thì C bỏ qua vế sau dấu ||, không gọi hàm sửa.
    if (!isfinite(toc_banh) || sua_banh_xe(toc_banh, gio - m.gio_banh > CHO_TIN_BANH_XE * 1e9)) m.gio_banh = gio;
    m.so_dung = 0;
    int gan_dung_yen = troi_giua(&m.dung, n, so, diem) < TROI_DUNG_YEN;
    // Mới trôi một chút: hình này không cho biết gì thêm, mà cũng chưa chắc là đứng yên.
    if (gan_dung_yen && gio - m.dung.gio < CHO_DUNG_YEN * 1e9) return 1;
    giu_de_so(&m.dung, gio, n, so, diem);                // từ giờ so với hình này
    if (gan_dung_yen) {                                  // đứng yên thì vận tốc phải bằng 0
        double H[3][6] = {{0}}, c[3][3], lech[3];
        cheo(m.toc, c);
        for (int i = 0; i < 3; i++) {
            for (int k = 0; k < 3; k++) {
                H[i][HUONG + k] = -c[i][k];
                H[i][TOC + k] = i == k;
            }
            lech[i] = -m.toc[i];
        }
        sua(&H[0][0], 3, 6, 6, 0, lech, NHIEU_DUNG);
        m.gio_banh = gio;       // camera thấy đứng yên mà bánh vẫn quay thì đúng là bánh trượt: đếm lại từ đầu
        return 1;
    }

    // Chạy chậm mà nhớ hết thì 11 hình gần như chụp cùng một chỗ, không đo được xa gần. Nên chưa trôi đủ xa
    // thì bỏ qua hình này. Điểm mất dấu ở hình bị bỏ qua thì lần nhớ tới mới lấy ra dùng.
    if (gio - m.moc.gio < CHO_MOI_NHO * 1e9 && troi_giua(&m.moc, n, so, diem) < TROI_MOI_NHO) return 1;
    giu_de_so(&m.moc, gio, n, so, diem);                 // &m.moc: địa chỉ của m.moc, để hàm ghi vào đó

    nho_vi_tri();
    int nay = m.so_cu - 1, day = m.so_cu == CUA_SO;      // nay: hình này đứng thứ mấy trong cửa sổ
    static Byte dang_thay[2 * TOI_DA];
    memset(dang_thay, 0, sizeof dang_thay);
    for (int i = 0; i < n; i++) {
        int k = 0;
        while (k < m.so_vet && m.vet[k].so_hieu != so[i]) k++;       // tìm điểm này trong sổ
        if (k == m.so_vet) {                                          // chưa có thì mở trang mới
            m.vet[k].so_hieu = so[i];
            m.vet[k].n = 0;
            m.so_vet++;
        }
        Vet* v = &m.vet[k];
        v->hinh[v->n] = nay;
        sua_meo(diem[i][0], diem[i][1], v->thay[v->n++]);
        dang_thay[k] = 1;
    }

    // Camera đứng đâu, quay hướng nào ở từng hình đã nhớ.
    ViTri cam[CUA_SO];
    for (int i = 0; i < m.so_cu; i++) {
        nhan3(m.cu[i].xoay, XOAY_CAM, cam[i].xoay);
        xoay_vec(m.cu[i].xoay, CHO_CAM, cam[i].cho);
        for (int k = 0; k < 3; k++) cam[i].cho[k] += m.cu[i].cho[k];
    }
    // Lấy ra những điểm vừa mất dấu, và những điểm đã thấy từ hình cũ nhất trong cửa sổ.
    static Byte xong[2 * TOI_DA];
    for (int k = 0; k < m.so_vet; k++) xong[k] = !dang_thay[k] || (day && m.vet[k].hinh[0] == 0);
    // Có hình mất dấu cả trăm điểm, dùng hết thì không kịp giờ. Nên xét điểm thấy ở nhiều hình trước
    // (11 hình, rồi 10, 9...), đủ DIEM_MOI_HINH điểm thì thôi. Các điểm xong còn lại bỏ luôn.
    memset(G, 0, sizeof G);
    memset(g_lech, 0, sizeof g_lech);
    int da_xet = 0, con = 0;
    for (int dai = CUA_SO; dai >= IT_HINH_NHAT; dai--)
        for (int k = 0; k < m.so_vet && da_xet < DIEM_MOI_HINH; k++)
            if (xong[k] && m.vet[k].n == dai) {
                m.so_dung += dung_diem(cam, &m.vet[k]);
                da_xet++;
            }
    for (int k = 0; k < m.so_vet; k++)
        if (!xong[k]) m.vet[con++] = m.vet[k];            // chưa xong thì giữ lại, dồn lên đầu sổ
    m.so_vet = con;
    if (m.so_dung > 0) sua(&G[0][0], 6 * m.so_cu, 6 * m.so_cu, RONG_H, GOC, g_lech, NHIEU_DIEM);
    if (da_xet && m.so_dung * 2 >= da_xet) m.gio_banh = gio;     // từ nửa số điểm trở lên hợp với bộ lọc: bộ lọc còn đúng
    if (day) {
        quen_vi_tri_cu();
        for (int k = 0; k < m.so_vet; k++)                // cửa sổ dồn lên một chỗ nên số thứ tự giảm 1
            for (int i = 0; i < m.vet[k].n; i++) m.vet[k].hinh[i]--;
    }
    return 1;
}


// Vị trí bây giờ, cho file khác xem. const: chỉ được xem, không được sửa.
const ViTri* dang_dung(void) { return &m.o; }


// ----- Từ đây trở xuống chỉ để kiểm tra và đo giờ -----

#ifndef GOP   // ghép vào c/tu_di.c (gcc có -DGOP) thì bỏ phần kiểm tra này, vì một chương trình chỉ được có một main

// Đọc cả file số thực vào bộ nhớ. n: ghi lại có bao nhiêu số.
static double* doc_so(const char* thu_muc, const char* bai, const char* loai, long* n) {
    char ten[1000];
    snprintf(ten, sizeof ten, "%s/ghep-%s.%s.bin", thu_muc, bai, loai);
    FILE* f = fopen(ten, "rb");
    if (f == NULL) {
        printf("Thieu file: %s\nChay python/do_ghep.py %s truoc (bai banh_xe thi chay python/do_banh_xe.py).\n", ten, bai);
        exit(1);
    }
    fseek(f, 0, SEEK_END);                                // nhảy tới cuối file để biết file dài bao nhiêu
    *n = ftell(f) / sizeof(double);
    rewind(f);
    double* so = malloc(*n * sizeof(double));             // malloc: xin bộ nhớ
    if (so == NULL || fread(so, sizeof(double), *n, f) != (size_t)*n) {
        printf("Khong doc duoc file: %s\n", ten);
        exit(1);
    }
    fclose(f);
    return so;
}

// Số điểm đọc từ file phải vừa mảng, không thì ghi lan ra ngoài.
static int so_diem_dung(double n) {
    if (n >= 0 && n <= TOI_DA) return n;
    printf("File mau hong: mot hinh co %g diem\n", n);
    exit(1);
}

// Thử phần lọc điểm sai. Trả về 1 nếu giữ và bỏ đúng những điểm Python giữ và bỏ.
static int thu_loc(const char* thu_muc, const char* bai) {
    long het;
    double *s = doc_so(thu_muc, bai, "loc", &het), *cuoi = s + het, ms = 0;
    int so_bai = 0, so_cap = 0, lech = 0;
    while (s < cuoi) {
        static int chon[SO_LAN_THU][8];
        static double truoc[TOI_DA][2], nay[TOI_DA][2];
        Byte giu[TOI_DA];
        int n = so_diem_dung(*s++);
        for (int i = 0; i < SO_LAN_THU * 8; i++) chon[i / 8][i % 8] = *s++;
        for (int i = 0; i < n; i++)
            for (int k = 0; k < 2; k++) {
                truoc[i][k] = s[5 * i + k];
                nay[i][k] = s[5 * i + 2 + k];
            }
        double a = bay_gio();
        loai_sai(truoc, nay, n, chon, giu);
        ms += bay_gio() - a;
        for (int i = 0; i < n; i++) lech += giu[i] != s[5 * i + 4];
        s += 5 * n;
        so_bai++;
        so_cap += n;
    }
    if (so_bai == 0) printf("Loc diem sai: bai nay khong co du lieu de thu\n");      // bài giả lập
    else printf("Loc diem sai: %d cap hinh, %d diem, %d diem khac Python, %.2f ms moi hinh\n", so_bai, so_cap, lech, ms / so_bai);
    return lech == 0;
}

int main(int argc, char** argv) {
    const char* bai = argc > 1 ? argv[1] : "V1_01_easy";
    const char* thu_muc = argc > 2 ? argv[2] : "data/mau";
    int dat = thu_loc(thu_muc, bai);

    long n_imu, n_hinh, n_ra, n_banh = 0;
    const Imu* imu = (const Imu*)doc_so(thu_muc, bai, "imu", &n_imu);      // 7 số liền nhau đúng bằng một Imu
    const double *h = doc_so(thu_muc, bai, "hinh", &n_hinh), *ra = doc_so(thu_muc, bai, "ra", &n_ra);
    // Chỉ bài giả lập mới có encoder. strcmp: so hai chữ, giống nhau thì ra 0.
    const double* banh = strcmp(bai, "banh_xe") == 0 ? doc_so(thu_muc, bai, "banh", &n_banh) : NULL;
    double lech_cho = 0, lech_goc = 0, ms_tong = 0, ms_nhat = 0;
    int so_hinh = n_ra / 14, khac = 0, da_do = 0;
    static double ms[100000];

    for (int f = 0; f < so_hinh; f++, ra += 14) {
        static int so[TOI_DA];
        static double diem[TOI_DA][2];
        double gio = h[0];
        int n = so_diem_dung(h[1]);
        for (int i = 0; i < n; i++) {
            so[i] = h[2 + 3 * i];
            diem[i][0] = h[3 + 3 * i];
            diem[i][1] = h[4 + 3 * i];
        }
        h += 2 + 3 * n;
        double a = bay_gio();
        int chay = them_hinh(imu, n_imu / 7, gio, n, so, diem, f < n_banh ? banh[f] : NAN);
        a = bay_gio() - a;
        khac += chay != ra[0] || (chay && m.so_dung != ra[1]);
        if (!chay) continue;
        double d = 0, vet = 0;
        for (int i = 0; i < 3; i++) d += (m.o.cho[i] - ra[2 + i]) * (m.o.cho[i] - ra[2 + i]);
        for (int i = 0; i < 9; i++) vet += pow(m.o.xoay[i / 3][i % 3] - ra[5 + i], 2);
        // !(x <= y) chứ không viết x > y, để số hỏng (nan) cũng bị tính là lệch.
        if (!(sqrt(d) <= lech_cho)) lech_cho = sqrt(d);
        if (!(sqrt(vet / 2) <= lech_goc)) lech_goc = sqrt(vet / 2);
        ms[da_do++] = a;
        ms_tong += a;
        if (a > ms_nhat) ms_nhat = a;
    }
    qsort(ms, da_do, sizeof(double), nho_hon);
    printf("%s: %d hinh, lech Python nhieu nhat %.2g cm va %.2g do, %d hinh dung so diem khac Python\n",
           bai, so_hinh, lech_cho * 100, lech_goc * 57.29578, khac);
    printf("Ghep camera + IMU: trung binh %.2f ms, 99%% so hinh duoi %.2f ms, lau nhat %.2f ms\n",
           ms_tong / da_do, ms[da_do * 99 / 100], ms_nhat);
    // Kế hoạch chỉ đòi dưới 1 cm, nhưng mức đó để lọt nhiều lỗi nhỏ. Cùng công thức thì phải gần như trùng.
    dat &= lech_cho < 1e-5 && lech_goc < 1e-6 && khac == 0;
    printf(dat ? "DAT\n" : "CHUA DAT\n");
    return dat ? 0 : 1;
}

#endif
