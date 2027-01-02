// BƯỚC P6: CẢ PHẦN TỰ ĐI TRONG MỘT CHƯƠNG TRÌNH C. Đọc hình và IMU của EuRoC, ra vị trí, không cần Python.
//
// Mỗi hình mới, theo thứ tự:
//   1. thu nhỏ hình                                   nhan_hinh      c/klt.c
//   2. dò các điểm cũ trôi đi đâu, rồi dò ngược về    do_hai_chieu   c/klt.c
//   3. bỏ điểm dò sai                                 loai_sai       c/ghep.c
//   4. tìm góc trên cả hình                           tim_goc        c/tim_goc.c
//   5. chỗ nào thiếu điểm thì lấy thêm góc mới        them_diem      file này
//   6. ghép với IMU ra vị trí                         them_hinh      c/ghep.c
// Đi được một đoạn thì làm thêm việc 7: tả các góc rồi tìm xem có phải chỗ cũ không (c/cho_cu.c).
//
// Cần có dữ liệu trước:  .venv\Scripts\python.exe python\do_tu_di.py V1_02_medium
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "gcc -O3 -ffp-contract=off -DGOP c/tu_di.c c/klt.c c/tim_goc.c c/ghep.c c/cho_cu.c -o /tmp/tu_di -lm && /tmp/tu_di V1_02_medium"
// Trên ARM của PYNQ-Z1 thì thêm -mcpu=cortex-a9 -mfpu=neon. Gõ thêm thư mục dữ liệu và số hình để chạy thử một đoạn:
//   ./tu_di V1_02_medium . 300
// Vị trí từng hình ghi vào tu-di-<bài>.ra.csv, nằm cùng chỗ với dữ liệu, mở bằng Excel được.
//
// gcc nhận nhiều file .c thì biên dịch riêng từng file rồi nối lại. Hàm và biến có chữ static là của riêng một file,
// nên cả ghep.c và cho_cu.c đều có biến tên m mà không đụng nhau. -DGOP giống như viết #define GOP ở đầu mọi file.
//
// shortcut: việc 7 đang chạy ngay trong vòng lặp, chỉ đo giờ riêng. Lên robot thì cho ra luồng khác,
// vì trên ARM mỗi lần mất gần nửa giây.

#include <math.h>     // sqrt, lrint, isnan
#include <string.h>   // memcpy, memset

#include "chung.h"

#define W 752               // cỡ hình của bộ EuRoC
#define H 480
#define TOI_DA_IMU 60000    // 5 phút, mỗi giây 200 lần đo
#define TOI_DA_HINH 6000    // 5 phút, mỗi giây 20 hình

// Các số này phải giống python/theo_doi.py, python/tim_goc.py, python/tim_diem.py.
#define TOI_DA 200          // theo dõi nhiều nhất 200 điểm, giống c/klt.c và c/ghep.c
#define SO_LAN_LOC 100      // SO_LAN_THU trong c/ghep.c
#define SO_COT 8            // chia hình thành 8 x 5 ô
#define SO_HANG 5
#define SO_O (SO_COT * SO_HANG)
#define MOI_O_GOC 50        // mỗi ô giữ nhiều nhất 50 góc rõ nhất
#define MOI_O_KLT 5         // ô nào có ít hơn 5 điểm đang theo dõi thì lấy thêm
#define CACH_NHAU 15        // điểm mới phải cách điểm đã có hơn 15 điểm ảnh
#define MOI_O_TA 20         // nhận lại chỗ cũ: mỗi ô nhiều nhất 20 góc
#define TOI_DA_TA 500       // cả hình nhiều nhất 500 góc, giống TOI_DA trong c/cho_cu.c

#define SO_BIT 256          // mỗi mô tả 256 bit
#define XA_CAP 13           // hai điểm của một cặp cách tâm nhiều nhất 13 điểm ảnh mỗi chiều
#define TAM_HUONG 15        // nhìn vòng tròn bán kính 15 để biết góc quay về hướng nào
#define LE_TA 22            // góc sát mép hơn 22 điểm ảnh thì bỏ: 13 x căn 2, cộng 2 cho ô 5 x 5, làm tròn lên

typedef struct { int x, y, ro; } Goc;      // một góc: nằm ở đâu, rõ cỡ nào

// Các điểm đang theo dõi.
static int so_diem, so_hieu[TOI_DA], so_ke;      // có mấy điểm, số hiệu từng điểm, số hiệu sẽ đặt cho điểm mới
static double diem[TOI_DA][2];

static Byte ban_do_goc[W * H];                   // tim_goc ghi độ rõ của từng điểm ảnh vào đây
static Goc goc[SO_O][MOI_O_GOC];                 // các góc rõ nhất của từng ô, xếp từ rõ tới mờ
static int so_goc[SO_O];

// Giờ của từng việc ở từng hình, tính bằng mili giây. enum: đặt tên cho các số 0, 1, 2...
enum { THU_NHO, DO_DIEM, LOC, TIM_GOC, THEM, GHEP, CA_HINH, CHO_CU, SO_VIEC };
static const char* TEN_VIEC[SO_VIEC] = {"Thu nho hinh", "Do diem KLT", "Loc diem sai", "Tim goc FAST", "Them diem moi",
                                        "Ghep voi IMU", "CA HINH", "Nhan lai cho cu"};
static double ms[SO_VIEC][TOI_DA_HINH];
static int so_lan[SO_VIEC];                      // mỗi việc đã làm mấy lần


// Ghi lại việc này mất bao lâu, tính từ lúc tu. Trả về giờ hiện tại để đo tiếp việc sau.
static double ghi_gio(int viec, double tu) {
    double nay = bay_gio();
    ms[viec][so_lan[viec]++] = nay - tu;         // x++: dùng x rồi mới cộng 1
    return nay;
}

// Bốc k số khác nhau từ 0 tới n - 1, ghi vào chon. n phải từ k trở lên.
// Máy tính không bốc ngẫu nhiên thật: nhân rồi cộng số cũ (hat, "hạt giống") để ra số mới trông rất lộn xộn.
void boc_khac_nhau(uint32_t* hat, int n, int k, int* chon) {
    for (int i = 0; i < k;) {                    // không có i++ ở đây, bốc trúng số chưa có mới được tăng
        *hat = *hat * 1103515245u + 12345u;      // tràn 32 bit thì tự bỏ phần thừa, đúng ý muốn
        chon[i] = (*hat >> 16) % n;              // % là lấy phần dư. Lấy 16 bit cao vì các bit thấp kém lộn xộn
        int trung = 0;
        for (int j = 0; j < i; j++) trung |= chon[j] == chon[i];
        i += !trung;
    }
}


// ----- Việc 5: lấy thêm điểm mới -----

// Điểm (x, y) thuộc ô số mấy của lưới 8 x 5.
static int o_so(double x, double y) { return (int)(y * SO_HANG / H) * SO_COT + (int)(x * SO_COT / W); }

// Gom các góc vào từng ô, mỗi ô giữ 50 góc rõ nhất. Giống chon_theo_o trong python/tim_goc.py.
static void chia_o(void) {
    memset(so_goc, 0, sizeof so_goc);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int ro = ban_do_goc[y * W + x];
            if (ro == 0) continue;
            int o = y * SO_HANG / H * SO_COT + x * SO_COT / W;
            Goc* g = goc[o];
            if (so_goc[o] == MOI_O_GOC && g[MOI_O_GOC - 1].ro >= ro) continue;    // ô đã đầy toàn góc rõ hơn
            int i = so_goc[o] < MOI_O_GOC ? so_goc[o]++ : MOI_O_GOC - 1;
            for (; i > 0 && g[i - 1].ro < ro; i--) g[i] = g[i - 1];               // đẩy các góc mờ hơn lùi lại
            g[i] = (Goc){x, y, ro};
        }
}

// Lấy lần lượt các góc của cả hình, từ rõ nhất tới mờ nhất. Các ô đã xếp sẵn nên chỉ cần đi song song 40 ô.
// dang_o: mỗi ô đã lấy tới góc thứ mấy, lúc đầu toàn số 0. Trả về NULL (không có gì) khi hết.
static const Goc* goc_ke(int dang_o[SO_O]) {
    int tot = -1;
    for (int o = 0; o < SO_O; o++)
        if (dang_o[o] < so_goc[o] && (tot < 0 || goc[o][dang_o[o]].ro > goc[tot][dang_o[tot]].ro)) tot = o;
    return tot < 0 ? NULL : &goc[tot][dang_o[tot]++];
}

// Ô nào thiếu điểm thì lấy thêm góc. Giống them_diem trong python/theo_doi.py.
static void them_diem(void) {
    int dem[SO_O] = {0}, dang_o[SO_O] = {0};
    for (int i = 0; i < so_diem; i++) dem[o_so(diem[i][0], diem[i][1])]++;
    const Goc* g;
    while (so_diem < TOI_DA && (g = goc_ke(dang_o)) != NULL) {
        int o = o_so(g->x, g->y), gan = 0;       // g->x: lấy x trong gói mà g trỏ tới
        if (dem[o] >= MOI_O_KLT) continue;
        for (int i = 0; i < so_diem && !gan; i++) {
            int dx = lrint(diem[i][0]) - g->x, dy = lrint(diem[i][1]) - g->y;
            gan = dx * dx + dy * dy <= CACH_NHAU * CACH_NHAU;
        }
        if (gan) continue;
        dem[o]++;
        diem[so_diem][0] = g->x;
        diem[so_diem][1] = g->y;
        so_hieu[so_diem++] = so_ke++;
    }
}


// ----- Việc 7: tả các góc, để sau này gặp lại thì nhận ra -----

// Cách tả (tên là BRIEF): chọn sẵn 256 cặp chỗ quanh góc, mỗi cặp hỏi "chỗ thứ nhất có tối hơn chỗ thứ hai không",
// trả lời bằng 1 bit. Camera nghiêng đi thì các chỗ cũng phải nghiêng theo, nên trước hết tìm xem góc quay hướng nào.
static int8_t cap[SO_BIT][4];                    // x1 y1 x2 y2 của từng cặp, tính từ tâm
static uint32_t tong[H + 1][W + 1];              // tong[y][x]: tổng mọi điểm ảnh nằm phía trên và bên trái (x, y)

// Bốc sẵn 256 cặp, chỉ gọi một lần. Hiệu của hai số ngẫu nhiên thì hay gần 0, nên các chỗ dồn về gần tâm.
static void boc_cap(void) {
    uint32_t hat = 1;
    for (int i = 0; i < SO_BIT * 4; i++) {
        int so[2];
        for (int k = 0; k < 2; k++) boc_khac_nhau(&hat, XA_CAP + 1, 1, &so[k]);
        cap[i / 4][i % 4] = so[0] - so[1];
    }
}

// Tổng độ sáng của ô 5 x 5 có tâm (x, y), chỉ cần 4 phép đọc. Lấy cả ô thay vì một điểm cho đỡ nhiễu.
static uint32_t o_5x5(int x, int y) {
    return tong[y + 3][x + 3] - tong[y - 2][x + 3] - tong[y + 3][x - 2] + tong[y - 2][x - 2];
}

static void ta_goc(const Byte* hinh, int x, int y, MoTa ra) {
    // Trong vòng tròn quanh góc, phía nào sáng hơn? Hướng từ tâm tới phía đó là hướng của góc.
    int sang_x = 0, sang_y = 0;
    for (int dy = -TAM_HUONG; dy <= TAM_HUONG; dy++)
        for (int dx = -TAM_HUONG; dx <= TAM_HUONG; dx++)
            if (dx * dx + dy * dy <= TAM_HUONG * TAM_HUONG) {
                sang_x += dx * hinh[(y + dy) * W + x + dx];
                sang_y += dy * hinh[(y + dy) * W + x + dx];
            }
    double dai = sqrt((double)sang_x * sang_x + (double)sang_y * sang_y);
    double c = dai > 0 ? sang_x / dai : 1, s = dai > 0 ? sang_y / dai : 0;      // cos và sin của hướng đó
    memset(ra, 0, sizeof(MoTa));
    for (int i = 0; i < SO_BIT; i++) {
        const int8_t* p = cap[i];
        uint32_t mot = o_5x5(x + lrint(c * p[0] - s * p[1]), y + lrint(s * p[0] + c * p[1]));
        uint32_t hai = o_5x5(x + lrint(c * p[2] - s * p[3]), y + lrint(s * p[2] + c * p[3]));
        ra[i / 32] |= (uint32_t)(mot < hai) << (i % 32);      // |= và <<: đặt bit số i % 32 của số thứ i / 32
    }
}

// Chọn các góc rõ nhất, rải đều, rồi tả từng góc. Trả về số góc. Cách chọn giống chon_deu trong python/tim_diem.py.
static int ta_hinh(const Byte* hinh, double cho[][2], MoTa* mo_ta) {
    for (int y = 0; y < H; y++) {                // hàng 0 và cột 0 của tong luôn bằng 0
        uint32_t hang = 0;
        for (int x = 0; x < W; x++) {
            hang += hinh[y * W + x];
            tong[y + 1][x + 1] = tong[y][x + 1] + hang;
        }
    }
    int dem[SO_O] = {0}, dang_o[SO_O] = {0}, n = 0;
    const Goc* g;
    while (n < TOI_DA_TA && (g = goc_ke(dang_o)) != NULL) {
        if (g->x < LE_TA || g->y < LE_TA || g->x >= W - LE_TA || g->y >= H - LE_TA) continue;
        if (dem[o_so(g->x, g->y)]++ >= MOI_O_TA) continue;
        ta_goc(hinh, g->x, g->y, mo_ta[n]);
        cho[n][0] = g->x;
        cho[n++][1] = g->y;
    }
    return n;
}


// ----- Cả dây chuyền cho một hình -----

// Đầu vào: hình xám, giờ chụp, mọi lần đo IMU. Trả về 0 nếu còn đang đứng yên lúc đầu. Vị trí xem bằng dang_dung().
static int mot_hinh(const Byte* hinh, double gio, const Imu* imu, int n_imu) {
    double dau = bay_gio(), t = dau;
    nhan_hinh(hinh);
    t = ghi_gio(THU_NHO, t);

    static double moi[TOI_DA][2];
    static int chon[SO_LAN_LOC][8];
    Byte giu[TOI_DA], dung[TOI_DA];
    int n = 0;
    do_hai_chieu(diem, so_diem, moi, giu);
    for (int i = 0; i < so_diem; i++)            // chỉ giữ điểm dò được, dồn lên đầu danh sách
        if (giu[i]) {
            so_hieu[n] = so_hieu[i];
            for (int k = 0; k < 2; k++) {
                diem[n][k] = diem[i][k];
                moi[n][k] = moi[i][k];
            }
            n++;
        }
    t = ghi_gio(DO_DIEM, t);

    uint32_t hat = 0;
    for (int lan = 0; lan < SO_LAN_LOC && n >= 8; lan++) boc_khac_nhau(&hat, n, 8, chon[lan]);
    loai_sai(diem, moi, n, chon, dung);          // ít hơn 8 điểm thì hàm này bỏ hết, như Python
    so_diem = 0;
    for (int i = 0; i < n; i++)
        if (dung[i]) {
            so_hieu[so_diem] = so_hieu[i];
            memcpy(diem[so_diem++], moi[i], sizeof moi[i]);
        }
    t = ghi_gio(LOC, t);

    tim_goc(hinh, ban_do_goc);
    t = ghi_gio(TIM_GOC, t);
    chia_o();
    them_diem();
    t = ghi_gio(THEM, t);

    int chay = them_hinh(imu, n_imu, gio, so_diem, so_hieu, diem, NAN);      // NAN: EuRoC không có bánh xe
    ghi_gio(GHEP, t);
    ghi_gio(CA_HINH, dau);
    return chay;
}


// ----- Đọc dữ liệu, chấm điểm, in giờ -----

static FILE* mo(const char* thu_muc, const char* bai, const char* duoi, const char* kieu) {
    char ten[1000];
    snprintf(ten, sizeof ten, "%s/tu-di-%s.%s", thu_muc, bai, duoi);
    FILE* f = fopen(ten, kieu);
    if (f == NULL) {
        printf("Khong mo duoc file: %s\nChay python/do_tu_di.py %s truoc.\n", ten, bai);
        exit(1);
    }
    return f;
}

// Sai số cả đường đi, tính bằng cm. Máy tự chọn gốc và hướng lúc đầu, nên phải xoay quanh trục đứng và dời
// cho khớp đáp án nhất rồi mới chấm. Giống sai_so trong python/ghep.py.
static double sai_so(const double tinh[][3], const double that[][3], int n) {
    double giua[2][3] = {{0}}, c = 0, s = 0, t = 0;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 3; k++) {
            giua[0][k] += tinh[i][k] / n;
            giua[1][k] += that[i][k] / n;
        }
    for (int lan = 0; lan < 2; lan++) {          // lượt đầu tìm góc xoay, lượt sau cộng độ lệch
        double dai = sqrt(c * c + s * s);
        for (int i = 0; i < n; i++) {
            double a[3], b[3];
            for (int k = 0; k < 3; k++) {
                a[k] = tinh[i][k] - giua[0][k];
                b[k] = that[i][k] - giua[1][k];
            }
            if (lan == 0) {
                c += a[0] * b[0] + a[1] * b[1];
                s += a[0] * b[1] - a[1] * b[0];
            } else {
                double x = (c * a[0] - s * a[1]) / dai - b[0], y = (s * a[0] + c * a[1]) / dai - b[1], z = a[2] - b[2];
                t += x * x + y * y + z * z;
            }
        }
    }
    return sqrt(t / n) * 100;
}

// So hai số thực, cho hàm qsort dùng để xếp từ nhỏ tới lớn.
static int nho_hon(const void* a, const void* b) {
    double x = *(const double*)a, y = *(const double*)b;
    return (x > y) - (x < y);
}

int main(int argc, char** argv) {
    const char* bai = argc > 1 ? argv[1] : "V1_01_easy";
    const char* thu_muc = argc > 2 ? argv[2] : "data/mau";
    int nhieu_nhat = argc > 3 ? atoi(argv[3]) : TOI_DA_HINH;                 // atoi: đổi chữ thành số
    if (nhieu_nhat > TOI_DA_HINH) nhieu_nhat = TOI_DA_HINH;

    static Imu imu[TOI_DA_IMU];                  // 7 số liền nhau trong file đúng bằng một Imu
    FILE *f_imu = mo(thu_muc, bai, "imu.bin", "rb"), *f_hinh = mo(thu_muc, bai, "hinh.bin", "rb");
    FILE* f_ra = mo(thu_muc, bai, "ra.csv", "w");
    int n_imu = fread(imu, sizeof imu[0], TOI_DA_IMU, f_imu);
    if (n_imu < 2 || fgetc(f_imu) != EOF) {
        printf("File IMU hong, hoac dai hon %d lan do\n", TOI_DA_IMU);
        return 1;
    }
    fclose(f_imu);
    boc_cap();
    fprintf(f_ra, "giay,x,y,z,x_keo_ve,y_keo_ve,z_keo_ve,nhan_ra_moc\n");

    static Byte hinh[W * H];
    static double tinh[TOI_DA_HINH][3], keo[TOI_DA_HINH][3], that[TOI_DA_HINH][3];   // đường đi: chưa kéo, đã kéo, thật
    int so_hinh = 0, cham = 0, so_moc = 0, nhan_ra = 0;
    double dau[4];                               // giờ chụp, rồi vị trí thật x y z
    while (so_hinh < nhieu_nhat && fread(dau, sizeof dau, 1, f_hinh) == 1) {
        if (fread(hinh, sizeof hinh, 1, f_hinh) != 1) {
            printf("File hinh bi cut o hinh so %d\n", so_hinh);
            return 1;
        }
        so_hinh++;
        if (!mot_hinh(hinh, dau[0], imu, n_imu)) continue;                   // còn đứng yên lúc đầu, chưa có vị trí

        const ViTri* o = dang_dung();
        ViTri ra;
        NhanRa cu = {.so = -1};
        if (can_nho(o, &ra)) {                   // đã đi đủ xa kể từ mốc trước
            static double cho[TOI_DA_TA][2];
            static MoTa mo_ta[TOI_DA_TA];
            double t = bay_gio();
            int n = ta_hinh(hinh, cho, mo_ta);
            cu = nho_hinh(dau[0], n, cho, mo_ta, o, &ra);
            ghi_gio(CHO_CU, t);
            so_moc += n > 0;
            nhan_ra += cu.so >= 0;
        }
        fprintf(f_ra, "%.3f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%d\n", dau[0] / 1e9, o->cho[0], o->cho[1], o->cho[2],
                ra.cho[0], ra.cho[1], ra.cho[2], cu.so);
        if (isnan(dau[1])) continue;             // hình này không có đáp án
        memcpy(tinh[cham], o->cho, sizeof tinh[0]);
        memcpy(keo[cham], ra.cho, sizeof keo[0]);
        memcpy(that[cham++], dau + 1, sizeof that[0]);
    }
    fclose(f_hinh);
    if (fclose(f_ra) != 0) printf("Khong ghi het duoc file vi tri, co the het cho trong o dia\n");

    printf("%s: %d hinh, nho %d moc, nhan ra cho cu %d lan\n", bai, so_hinh, so_moc, nhan_ra);
    if (cham > 1) printf("Sai so ca duong di: %.1f cm, keo ve roi %.1f cm\n", sai_so(tinh, that, cham), sai_so(keo, that, cham));
    for (int v = 0; v < SO_VIEC; v++) {
        double cong = 0;
        int n = so_lan[v];
        if (n == 0) continue;
        for (int i = 0; i < n; i++) cong += ms[v][i];
        qsort(ms[v], n, sizeof(double), nho_hon);
        printf("%-16s %5d lan, trung binh %7.2f ms, 99%% duoi %7.2f ms, lau nhat %7.2f ms\n",
               TEN_VIEC[v], n, cong / n, ms[v][n * 99 / 100], ms[v][n - 1]);
    }
    return 0;
}
