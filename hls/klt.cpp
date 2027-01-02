// KHỐI DÒ ĐIỂM (KLT) cho FPGA, dành cho Vitis HLS. Cùng công thức với python/klt_nguyen.py và c/klt.c.
//
//              +--> lay_mau  --> tinh_mau --+
//   chia_viec -+                            +--> do_diem --> ghi_kq
//              +--> lay_vung ---------------+
//
// lay_mau, lay_vung: lấy ảnh từ RAM. tinh_mau: tính độ dốc của ô mẫu, 4 điểm ảnh mỗi nhịp.
// do_diem: dời ô cho tới khi khớp, 8 điểm ảnh mỗi nhịp, làm xen kẽ XEN điểm.
// Các khối chạy cùng lúc. Làm hết mọi điểm ở một cỡ hình rồi mới sang cỡ to hơn.
//
// "#pragma HLS ..." là lời dặn cho công cụ. Trình biên dịch C thường sẽ bỏ qua.

#include "klt.h"

#include <hls_math.h>        // hls::sqrtf: căn bậc hai cho FPGA

const int O = 21, N = O * O;            // ô mẫu 21 x 21
const int SO_LAN_DOI = 10;
const float DU_NHO_2 = 0.03 * 0.03;     // so bình phương cho khỏi phải tính căn
const float DO_RO = 0.1 * 2 * N * 1024;
const float IT_NHAT = (float)(N * 32) * (N * 32);

const int CANH_MAU = O + 3;             // ô mẫu lấy từ RAM: 24 x 24
const int DU_RA = 5;                    // vùng tìm lấy dư 5 điểm mỗi bên
const int CANH_VUNG = O + 1 + 2 * DU_RA;   // vùng tìm: 32 x 32
const int XEN = 3;                      // dò xen kẽ 3 điểm
const int NHIP = (O + 1) * 3;           // một lượt đọc ô: 22 hàng, mỗi hàng 3 nhịp

typedef ap_int<32> ViTri;               // vị trí đã nhân 65536
typedef ap_uint<10> PhanLe;
typedef ap_uint<13> Sang;               // độ sáng đã nhân 32, tối đa 8160
typedef ap_int<13> Doc;                 // độ dốc, từ -4080 tới 4080
typedef ap_int<48> To;                  // các tổng lớn

// Những gói số chuyền giữa các khối
struct GocO { ap_uint<10> x, y; };                       // góc trên bên trái của ô, phần nguyên
struct Le2 { PhanLe x, y; };
struct Viec { ap_uint<8> so; ViTri x, y; ap_uint<10> vung_x, vung_y; ap_uint<4> lan; };
struct HeSo { bool ro; ap_int<24> s_x, s_y; float sang, mx, my, xx, xy, yy, chia; };
struct KetQua { ap_uint<8> so; ViTri x, y; ap_uint<4> lan; ap_uint<2> ma; };
enum { XONG, KHONG_RO, LAY_LAI };                        // ba giá trị của "ma"

struct CoHinh { int rong, cao, hang_dau; };              // cỡ hình thật và chỗ bắt đầu trong RAM


// Góc của ô canh x canh có tâm ở v, theo một chiều (ngang hoặc dọc). Kéo vào nếu ô thò ra khỏi hình.
static ViTri goc_o(ViTri v, int canh, int dai) {
#pragma HLS INLINE
    ViTri g = v + ((LE - canh / 2) << 16);
    ViTri xa = ((dai + 2 * LE - canh - 1) << 16) - 1;
    return g < 0 ? ViTri(0) : g > xa ? xa : g;
}

// Nhân 65536 rồi làm tròn tới số nguyên gần nhất, giữ trong khoảng -64 tới 64 điểm ảnh.
// Số lẻ 32 bit gồm: 1 bit dấu, 8 bit mũ, 23 bit số. Nhân 65536 chỉ là dịch bit nên làm tay, khỏi cần mạch nhân.
static ap_int<24> doi_ra_nguyen(float f) {
#pragma HLS INLINE
    union { float f; unsigned u; } b;                    // union: nhìn cùng 32 bit đó theo hai kiểu
    b.f = f;
    ap_uint<32> u = b.u;
    ap_uint<8> mu = u(30, 23);                           // u(30, 23): lấy từ bit 23 tới bit 30
    ap_uint<24> so = (ap_uint<1>(1), u(22, 0));          // (a, b): nối hai dãy bit
    ap_uint<24> v;
    if (mu >= 133) v = 64 << 16;
    else if (mu < 110) v = 0;                            // nhỏ hơn nửa đơn vị
    else {
        ap_uint<5> dich = 134 - mu;
        v = so >> dich;
        ap_uint<24> du = so - (ap_uint<24>)(v << dich), nua = ap_uint<24>(1) << (dich - 1);
        if (du > nua || (du == nua && v[0])) v++;        // đúng một nửa thì làm tròn về số chẵn, như Python
    }
    return u[31] ? ap_int<24>(-ap_int<25>(v)) : ap_int<24>(v);
}

static float ra_le(To v) {                               // số nguyên to thành số lẻ 32 bit
#pragma HLS INLINE
    return (float)(long long)v;
}


// ---- Khối 1: tính xem mỗi điểm cần lấy ảnh ở đâu ----
static void chia_viec(const ap_uint<8> ds[TOI_DA], const Tu tu[TOI_DA], const Tu vt[TOI_DA], const ap_uint<4> lan[TOI_DA],
                      int n, int tang, CoHinh co, hls::stream<GocO>& s_goc_mau, hls::stream<Le2>& s_le,
                      hls::stream<GocO>& s_goc_vung, hls::stream<Viec>& s_viec) {
    for (int i = 0; i < n; i++) {
#pragma HLS LOOP_TRIPCOUNT max=200
#pragma HLS PIPELINE II=1
        ap_uint<8> k = ds[i];
        Tu m = tu[k], v = vt[k];
        ViTri mx = goc_o(ViTri(m(31, 0)) >> tang, O + 2, co.rong), my = goc_o(ViTri(m(63, 32)) >> tang, O + 2, co.cao);
        GocO g;
        g.x = mx >> 16;
        g.y = my >> 16;
        s_goc_mau.write(g);
        Le2 le;
        le.x = mx(15, 6);
        le.y = my(15, 6);
        s_le.write(le);

        Viec viec;
        viec.so = k;
        viec.x = v(31, 0);
        viec.y = v(63, 32);
        viec.lan = lan[k];
        int vx = (goc_o(viec.x, O, co.rong) >> 16) - DU_RA, vy = (goc_o(viec.y, O, co.cao) >> 16) - DU_RA;
        int xa_x = co.rong + 2 * LE - CANH_VUNG, xa_y = co.cao + 2 * LE - CANH_VUNG;
        g.x = viec.vung_x = vx < 0 ? 0 : vx > xa_x ? xa_x : vx;
        g.y = viec.vung_y = vy < 0 ? 0 : vy > xa_y ? xa_y : vy;
        s_goc_vung.write(g);
        s_viec.write(viec);
    }
}


// ---- Khối 2 và 3: lấy ô ảnh CANH x CANH từ RAM, mỗi hàng một số rất dài ----
// template: viết một lần, dùng cho cả ô mẫu (24) lẫn vùng tìm (32).
template <int CANH>
static void lay_o(hls::burst_maxi<Tu> ram, int dau, int n, hls::stream<GocO>& s_goc, hls::stream<ap_uint<CANH * 8> >& s_hang) {
    const int TU_O = CANH / 8 + 1;                       // ô ít khi bắt đầu đúng đầu một Tu, nên đọc dư 1 Tu
    for (int i = 0; i < n; i++) {
#pragma HLS LOOP_TRIPCOUNT max=200
        GocO g = s_goc.read();
        int dia_chi = dau + g.y * TU_HANG + (g.x >> 3);
        ap_uint<3> lech = g.x(2, 0);
        for (int y = 0; y < CANH; y++) {                 // xin trước hết mọi hàng
#pragma HLS PIPELINE II=1
            ram.read_request(dia_chi + y * TU_HANG, TU_O);
        }
        ap_uint<TU_O * 64> hang = 0;
        for (int b = 0; b < CANH * TU_O; b++) {          // rồi mới nhận dữ liệu về
#pragma HLS PIPELINE II=1
            hang = (ram.read(), hang(TU_O * 64 - 1, 64));    // Tu mới vào ở đầu cao, các Tu cũ lùi xuống
            if (b % TU_O == TU_O - 1) s_hang.write(hang >> (lech * 8));
        }
    }
}


// ---- Khối 4: trộn ô mẫu, tính độ dốc và các tổng. Mỗi nhịp 4 điểm ảnh, mỗi điểm cần dò 24 x 6 = 144 nhịp ----
static void tinh_mau(int n, hls::stream<Le2>& s_le, hls::stream<ap_uint<CANH_MAU * 8> >& s_mau,
                     hls::stream<ap_uint<208> >& s_doc, hls::stream<HeSo>& s_hs) {
    Le2 le = {0, 0};
    ap_uint<(CANH_MAU + 1) * 8> hang = 0;
    ap_uint<18> cho[6][4];                               // hàng ảnh ngay trên, đã trộn ngang, chờ trộn dọc
    Sang hang_1[6][4], hang_2[6][4];                     // hai hàng trước đó của ô đã trộn
    Sang cot[3][2];                                      // hai cột vừa đi qua, của 3 hàng
    ap_uint<104> nua = 0;
#pragma HLS ARRAY_PARTITION variable=cho complete dim=0
#pragma HLS ARRAY_PARTITION variable=hang_1 complete dim=0
#pragma HLS ARRAY_PARTITION variable=hang_2 complete dim=0
#pragma HLS ARRAY_PARTITION variable=cot complete dim=0
    To s_m = 0, s_x = 0, s_y = 0, s_mm = 0, s_mx = 0, s_my = 0, s_xx = 0, s_xy = 0, s_yy = 0;

    for (int i = 0; i < n; i++)
#pragma HLS LOOP_TRIPCOUNT max=200
        for (int y = 0; y < CANH_MAU; y++)
            for (int k = 0; k < 6; k++) {
#pragma HLS PIPELINE II=1
                if (y == 0 && k == 0) le = s_le.read();
                if (k == 0) hang = s_mau.read();

                Sang o[3][6];                            // 3 hàng x 6 cột, đủ để tính độ dốc của 4 điểm
                for (int j = 0; j < 4; j++) {
#pragma HLS UNROLL
                    int b = (k * 4 + j) * 8;
                    ap_uint<8> p = hang(b + 7, b), q = hang(b + 15, b + 8);
                    ap_uint<18> duoi = (ap_uint<18>(p) << 10) + (ap_int<9>(q) - ap_int<9>(p)) * ap_int<11>(le.x);
                    ap_uint<18> tren = cho[0][j];        // giá trị của 6 nhịp trước, tức hàng ngay trên
                    ap_int<30> tron = (ap_int<30>(tren) << 10) + (ap_int<19>(duoi) - ap_int<19>(tren)) * ap_int<11>(le.y);
                    for (int z = 0; z < 5; z++) cho[z][j] = cho[z + 1][j];
                    cho[5][j] = duoi;

                    o[0][j + 2] = hang_2[0][j];
                    o[1][j + 2] = hang_1[0][j];
                    o[2][j + 2] = (tron + (1 << 14)) >> 15;
                    for (int z = 0; z < 5; z++) {
                        hang_2[z][j] = hang_2[z + 1][j];
                        hang_1[z][j] = hang_1[z + 1][j];
                    }
                    hang_2[5][j] = o[1][j + 2];
                    hang_1[5][j] = o[2][j + 2];
                }
                for (int h = 0; h < 3; h++) {
#pragma HLS UNROLL
                    o[h][0] = cot[h][0];
                    o[h][1] = cot[h][1];
                    cot[h][0] = o[h][4];
                    cot[h][1] = o[h][5];
                }

                ap_uint<104> goi = 0;                    // 4 cặp độ dốc, mỗi số 13 bit
                ap_int<20> c_m = 0, c_x = 0, c_y = 0;
                ap_int<32> c_mm = 0, c_mx = 0, c_my = 0, c_xx = 0, c_xy = 0, c_yy = 0;
                for (int j = 0; j < 4; j++) {
#pragma HLS UNROLL
                    int x = k * 4 - 2 + j;
                    if (y < 3 || x < 0 || x >= O) continue;   // chưa đủ 3 hàng 3 cột
                    ap_int<14> t0 = o[0][j], t1 = o[0][j + 1], t2 = o[0][j + 2], g0 = o[1][j], g2 = o[1][j + 2],
                               d0 = o[2][j], d1 = o[2][j + 1], d2 = o[2][j + 2];
                    ap_int<14> m = o[1][j + 1];
                    Doc a = (3 * (t2 - t0) + 10 * (g2 - g0) + 3 * (d2 - d0) + 16) >> 5;
                    Doc b = (3 * (d0 - t0) + 10 * (d1 - t1) + 3 * (d2 - t2) + 16) >> 5;
                    goi(j * 26 + 12, j * 26) = a;
                    goi(j * 26 + 25, j * 26 + 13) = b;
                    c_m += m;  c_x += a;  c_y += b;
                    c_mm += m * m;  c_mx += m * a;  c_my += m * b;
                    c_xx += a * a;  c_xy += a * b;  c_yy += b * b;
                }
                if (y >= 3) {
                    if (k % 2 == 1) s_doc.write((goi, nua));   // gom 2 nhịp thành 8 điểm, cho hợp với do_diem
                    nua = goi;
                }
                bool dau = y == 0 && k == 0;
                s_m = (dau ? To(0) : s_m) + c_m;     s_x = (dau ? To(0) : s_x) + c_x;     s_y = (dau ? To(0) : s_y) + c_y;
                s_mm = (dau ? To(0) : s_mm) + c_mm;  s_mx = (dau ? To(0) : s_mx) + c_mx;  s_my = (dau ? To(0) : s_my) + c_my;
                s_xx = (dau ? To(0) : s_xx) + c_xx;  s_xy = (dau ? To(0) : s_xy) + c_xy;  s_yy = (dau ? To(0) : s_yy) + c_yy;

                if (y == CANH_MAU - 1 && k == 5) {
                    HeSo r;
                    r.s_x = s_x;
                    r.s_y = s_y;
                    float sang = ra_le(N * s_mm - s_m * s_m);
                    r.sang = sang > IT_NHAT ? sang : IT_NHAT;
                    r.mx = ra_le(N * s_mx - s_m * s_x);
                    r.my = ra_le(N * s_my - s_m * s_y);
                    float xx = ra_le(s_xx), xy = ra_le(s_xy), yy = ra_le(s_yy), hieu = xx - yy, xy2 = xy * xy;
                    r.ro = (xx + yy) - hls::sqrtf(hieu * hieu + 4.0f * xy2) > DO_RO;
                    r.xx = xx;
                    r.xy = xy;
                    r.yy = yy;
                    r.chia = (xx * yy - xy2) * (float)N;
                    s_hs.write(r);
                }
            }
}


// ---- Khối 5: dời ô cho tới khi khớp ----
// Chia giờ thành từng CA, mỗi ca NHIP nhịp, lần lượt cho XEN chỗ làm. Mỗi ca, một chỗ làm một trong các việc:
enum { NGHI, NAP, DO, TRA };   // nghỉ; nạp điểm mới; dò một lần; trả lại vì điểm trôi khỏi vùng đã lấy
// Phép chia của ca này tính xong trong lúc hai chỗ kia làm, kịp cho ca sau của chính chỗ này.

struct Cho {                   // một chỗ làm đang giữ điểm nào, tới đâu
    bool co, ngoai;            // có điểm hay trống; điểm đã trôi khỏi vùng chưa
    Viec v;
    ap_uint<4> cx, cy;         // ô đang nằm ở đâu trong vùng tìm, từ 0 tới 10
    PhanLe lx, ly;
};

static void do_diem(int n, CoHinh co, hls::stream<Viec>& s_viec, hls::stream<HeSo>& s_hs, hls::stream<ap_uint<208> >& s_doc,
                    hls::stream<ap_uint<CANH_VUNG * 8> >& s_vung, hls::stream<KetQua>& s_kq) {
    ap_uint<CANH_VUNG * 8> kho_vung[XEN * 32];
    ap_uint<208> kho_doc[XEN * 64];
    HeSo hs[XEN];
    Cho cho_lam[XEN];
#pragma HLS AGGREGATE variable=cho_lam
#pragma HLS BIND_STORAGE variable=cho_lam type=ram_2p impl=lutram
#pragma HLS ARRAY_PARTITION variable=hs complete
#pragma HLS BIND_STORAGE variable=kho_vung type=ram_2p impl=lutram
#pragma HLS BIND_STORAGE variable=kho_doc type=ram_2p impl=lutram
    Cho trong = {};                        // {}: mọi ô bằng 0, tức là chưa giữ điểm nào
    for (int c = 0; c < XEN; c++) cho_lam[c] = trong;

    ap_uint<18> cho[3][8];                 // hàng ảnh ngay trên, đã trộn ngang
#pragma HLS ARRAY_PARTITION variable=cho complete dim=0
    To s_o = 0, s_oo = 0, s_ox = 0, s_oy = 0;
    Cho t = trong;
    ap_uint<2> c = 0, viec = NGHI, khuc = 0;
    ap_uint<5> y = 0;
    ap_uint<7> nhip = 0;
    int da_nap = 0;
    ap_uint<3> so_nghi = 0;

    while (so_nghi < XEN) {                // mọi chỗ đều nghỉ và không còn điểm nào thì xong
#pragma HLS LOOP_TRIPCOUNT max=56000
#pragma HLS PIPELINE II=1
// Lần ghi vào một chỗ và lần đọc kế tiếp của chính chỗ đó cách nhau (XEN - 1) x NHIP + 1 nhịp.
#pragma HLS DEPENDENCE variable=cho_lam type=inter direction=RAW distance=133 true
#pragma HLS DEPENDENCE variable=kho_vung type=inter false
#pragma HLS DEPENDENCE variable=kho_doc type=inter false
#pragma HLS DEPENDENCE variable=hs type=inter false
        if (nhip == 0) {                   // đầu ca: xem chỗ này phải làm gì
            t = cho_lam[c];
            if (t.co) {
                viec = t.ngoai ? TRA : DO;
                so_nghi = 0;
            } else if (da_nap == n) {
                viec = NGHI;
                so_nghi++;
            } else if (!s_hs.empty()) {
                viec = NAP;
                t.v = s_viec.read();
                hs[c] = s_hs.read();
                da_nap++;
                so_nghi = 0;
            } else {                       // điểm kế tiếp chưa sẵn sàng, để hai chỗ kia làm tiếp
                viec = NGHI;
                so_nghi = 0;
            }
        }
        if (viec == NAP && nhip < CANH_VUNG) kho_vung[c * 32 + nhip] = s_vung.read();
        if (viec == NAP && nhip < O * 3) kho_doc[c * 64 + nhip] = s_doc.read();

        // Mỗi nhịp 8 điểm ảnh, từ cột khuc x 8 - 2. Thêm 2 byte trống ở đầu để không bị số âm.
        ap_uint<288> hang = ap_uint<288>(kho_vung[c * 32 + (t.cy + y)]) << 16;
        ap_uint<72> chin = hang >> ((t.cx + khuc * 8) * 8);
        ap_uint<208> doc = kho_doc[c * 64 + ap_uint<6>((y - 1) * 3 + khuc)];
        ap_int<20> c_o = 0;
        ap_int<32> c_oo = 0, c_ox = 0, c_oy = 0;
        for (int j = 0; j < 8; j++) {
#pragma HLS UNROLL
            int x = khuc * 8 - 2 + j;
            ap_uint<8> p = chin(j * 8 + 7, j * 8), q = chin(j * 8 + 15, j * 8 + 8);
            ap_uint<18> duoi = (ap_uint<18>(p) << 10) + (ap_int<9>(q) - ap_int<9>(p)) * ap_int<11>(t.lx);
            ap_uint<18> tren = cho[0][j];
            ap_int<30> tron = (ap_int<30>(tren) << 10) + (ap_int<19>(duoi) - ap_int<19>(tren)) * ap_int<11>(t.ly);
            cho[0][j] = cho[1][j];
            cho[1][j] = cho[2][j];
            cho[2][j] = duoi;
            ap_int<14> g = (tron + (1 << 14)) >> 15;
            Doc a = doc(j * 26 + 12, j * 26), b = doc(j * 26 + 25, j * 26 + 13);
            if (y > 0 && x >= 0 && x < O) {
                c_o += g;
                c_oo += g * g;
                c_ox += g * a;
                c_oy += g * b;
            }
        }
        s_o = (nhip == 0 ? To(0) : s_o) + c_o;
        s_oo = (nhip == 0 ? To(0) : s_oo) + c_oo;
        s_ox = (nhip == 0 ? To(0) : s_ox) + c_ox;
        s_oy = (nhip == 0 ? To(0) : s_oy) + c_oy;

        if (nhip == NHIP - 1) {            // cuối ca: tính phải dời bao nhiêu, rồi ghi lại chỗ làm
            HeSo h = hs[c];
            float sang = ra_le(N * s_oo - s_o * s_o);
            float bu = hls::sqrtf(h.sang / (sang > IT_NHAT ? sang : IT_NHAT));      // bù tương phản
            float tx = h.mx - bu * ra_le(N * s_ox - s_o * h.s_x);
            float ty = h.my - bu * ra_le(N * s_oy - s_o * h.s_y);
            float doi_x = (h.yy * tx - h.xy * ty) / h.chia;
            float doi_y = (h.xx * ty - h.xy * tx) / h.chia;
            bool toi_noi = !(doi_x * doi_x + doi_y * doi_y > DU_NHO_2);

            Cho m = t;
            m.co = false;
            KetQua r;
            r.ma = XONG;
            if (viec == NAP) {
                m.co = h.ro;
                r.ma = KHONG_RO;
            } else if (viec == DO) {
                m.v.x += doi_ra_nguyen(doi_x);
                m.v.y += doi_ra_nguyen(doi_y);
                m.v.lan++;
                m.co = !toi_noi && m.v.lan < SO_LAN_DOI;
            } else if (viec == TRA) {
                r.ma = LAY_LAI;
            }
            r.so = m.v.so;
            r.x = m.v.x;
            r.y = m.v.y;
            r.lan = m.v.lan;
            if (viec != NGHI && !m.co) s_kq.write(r);

            // Tính sẵn ô kế tiếp nằm ở đâu, để đầu ca sau khỏi phải tính.
            ViTri gx = goc_o(m.v.x, O, co.rong), gy = goc_o(m.v.y, O, co.cao);
            ap_int<12> cx = ap_int<12>(gx >> 16) - m.v.vung_x, cy = ap_int<12>(gy >> 16) - m.v.vung_y;
            m.ngoai = cx < 0 || cy < 0 || cx > 2 * DU_RA || cy > 2 * DU_RA;
            m.cx = cx;
            m.cy = cy;
            m.lx = gx(15, 6);
            m.ly = gy(15, 6);
            cho_lam[c] = m;

            nhip = 0;
            khuc = 0;
            y = 0;
            c = c == XEN - 1 ? ap_uint<2>(0) : ap_uint<2>(c + 1);
        } else {
            nhip++;
            if (khuc == 2) { khuc = 0; y++; } else khuc++;
        }
    }
}


// ---- Khối 6: nhận kết quả ----
static void ghi_kq(int n, hls::stream<KetQua>& s_kq, KetQua kq[TOI_DA]) {
    for (int i = 0; i < n; i++) {
#pragma HLS LOOP_TRIPCOUNT max=200
#pragma HLS PIPELINE II=1
        kq[i] = s_kq.read();
    }
}

// Một lượt: dò n điểm trong danh sách ds ở một cỡ hình.
static void mot_luot(hls::burst_maxi<Tu> mau, hls::burst_maxi<Tu> vung, int dau_mau, int dau_vung, const ap_uint<8> ds[TOI_DA],
                     const Tu tu[TOI_DA], const Tu vt[TOI_DA], const ap_uint<4> lan[TOI_DA], int n, int tang, CoHinh co,
                     KetQua kq[TOI_DA]) {
#pragma HLS DATAFLOW
    hls::stream<GocO> s_goc_mau, s_goc_vung;
    hls::stream<Le2> s_le;
    hls::stream<Viec> s_viec;
    hls::stream<ap_uint<CANH_MAU * 8> > s_mau;
    hls::stream<ap_uint<CANH_VUNG * 8> > s_vung;
    hls::stream<ap_uint<208> > s_doc;
    hls::stream<HeSo> s_hs;
    hls::stream<KetQua> s_kq;
#pragma HLS STREAM variable=s_goc_mau depth=4
#pragma HLS STREAM variable=s_goc_vung depth=4
#pragma HLS STREAM variable=s_le depth=16
#pragma HLS STREAM variable=s_viec depth=16
#pragma HLS STREAM variable=s_mau depth=48
#pragma HLS STREAM variable=s_vung depth=64
#pragma HLS STREAM variable=s_doc depth=192
#pragma HLS STREAM variable=s_hs depth=4
#pragma HLS STREAM variable=s_kq depth=4
    chia_viec(ds, tu, vt, lan, n, tang, co, s_goc_mau, s_le, s_goc_vung, s_viec);
    lay_o<CANH_MAU>(mau, dau_mau, n, s_goc_mau, s_mau);
    lay_o<CANH_VUNG>(vung, dau_vung, n, s_goc_vung, s_vung);
    tinh_mau(n, s_le, s_mau, s_doc, s_hs);
    do_diem(n, co, s_viec, s_hs, s_doc, s_vung, s_kq);
    ghi_kq(n, s_kq, kq);
}


void klt(hls::burst_maxi<Tu> mau, hls::burst_maxi<Tu> vung, const Tu* diem, Tu* ra, int truoc, int nay, int n) {
#pragma HLS INTERFACE m_axi port=mau bundle=mau offset=slave depth=193224 latency=40 num_read_outstanding=16 max_read_burst_length=16
#pragma HLS INTERFACE m_axi port=vung bundle=vung offset=slave depth=193224 latency=40 num_read_outstanding=16 max_read_burst_length=16
#pragma HLS INTERFACE m_axi port=diem bundle=diem offset=slave depth=200
#pragma HLS INTERFACE m_axi port=ra bundle=diem offset=slave depth=600
#pragma HLS INTERFACE s_axilite port=truoc
#pragma HLS INTERFACE s_axilite port=nay
#pragma HLS INTERFACE s_axilite port=n
#pragma HLS INTERFACE s_axilite port=return
    Tu tu[TOI_DA], vt[TOI_DA], toi[TOI_DA];      // chỗ bắt đầu, vị trí đang tìm, kết quả dò tới
    ap_uint<32> cac_lan[TOI_DA];
    ap_uint<2> ro[TOI_DA];
    ap_uint<4> lan[TOI_DA];
    ap_uint<8> ds[TOI_DA];                       // danh sách điểm còn phải dò ở lượt này
    KetQua kq[TOI_DA];
    if (n > TOI_DA) n = TOI_DA;

    for (int i = 0; i < n; i++) {
#pragma HLS LOOP_TRIPCOUNT max=200
#pragma HLS PIPELINE II=1
        tu[i] = diem[i];
        cac_lan[i] = 0;
        ro[i] = 0;
    }

    for (int chieu = 0; chieu < 2; chieu++) {    // 0: dò tới, 1: dò ngược
        for (int i = 0; i < n; i++) {            // chia 16, xuống vòng lặp dưới mới nhân 2 dần lên
#pragma HLS LOOP_TRIPCOUNT max=200
#pragma HLS PIPELINE II=1
            Tu v = tu[i];
            vt[i] = (ap_uint<32>(ViTri(v(63, 32)) >> SO_TANG), ap_uint<32>(ViTri(v(31, 0)) >> SO_TANG));
        }
        for (int t = SO_TANG - 1; t >= 0; t--) {
            CoHinh co = {W >> t, H >> t, HANG_DAU[t] * TU_HANG};
            for (int i = 0; i < n; i++) {
#pragma HLS LOOP_TRIPCOUNT max=200
#pragma HLS PIPELINE II=1
                Tu v = vt[i];
                vt[i] = (ap_uint<32>(v(63, 32) << 1), ap_uint<32>(v(31, 0) << 1));   // hình to gấp đôi thì vị trí nhân đôi
                lan[i] = 0;
                ds[i] = i;
            }
            int con = n;
            int hinh_mau = chieu == 0 ? truoc : nay, hinh_tim = chieu == 0 ? nay : truoc;
            // Điểm nào trôi khỏi vùng ảnh đã lấy thì cho vào danh sách, lượt sau lấy lại. Nhiều nhất 11 lượt.
            for (int luot = 0; luot <= SO_LAN_DOI && con > 0; luot++) {
#pragma HLS LOOP_TRIPCOUNT min=1 max=2
                mot_luot(mau, vung, hinh_mau * TU_MOI_HINH + co.hang_dau, hinh_tim * TU_MOI_HINH + co.hang_dau,
                         ds, tu, vt, lan, con, t, co, kq);
                int con_lai = 0;
                for (int i = 0; i < con; i++) {
#pragma HLS LOOP_TRIPCOUNT max=200
#pragma HLS PIPELINE II=2
#pragma HLS DEPENDENCE variable=cac_lan type=inter false
#pragma HLS DEPENDENCE variable=ro type=inter false
                    KetQua r = kq[i];
                    vt[r.so] = (ap_uint<32>(r.y), ap_uint<32>(r.x));
                    lan[r.so] = r.lan;
                    if (r.ma == LAY_LAI) ds[con_lai++] = r.so;
                    else {
                        ap_uint<32> cl = cac_lan[r.so];
                        int vi_tri_bit = (chieu * SO_TANG + SO_TANG - 1 - t) * 4;
                        cac_lan[r.so] = cl | (ap_uint<32>(r.lan) << vi_tri_bit);
                        ap_uint<2> rr = ro[r.so];
                        rr[chieu] = r.ma == XONG;
                        ro[r.so] = rr;
                    }
                }
                con = con_lai;
            }
        }
        if (chieu == 0)
            for (int i = 0; i < n; i++) {        // dò ngược thì bắt đầu từ chỗ vừa dò tới
#pragma HLS LOOP_TRIPCOUNT max=200
#pragma HLS PIPELINE II=1
                toi[i] = vt[i];
                tu[i] = vt[i];
            }
    }

    for (int i = 0; i < n; i++)
#pragma HLS LOOP_TRIPCOUNT max=200
        for (int k = 0; k < 3; k++) {
#pragma HLS PIPELINE II=1
            ra[i * 3 + k] = k == 0 ? toi[i] : k == 1 ? vt[i] : Tu((ap_uint<32>(ro[i]), cac_lan[i]));
        }
}
