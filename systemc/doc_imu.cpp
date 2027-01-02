// BÀI THỬ KHỐI ĐỌC IMU: IMU giả lập + ARM giả lập + các lỗi cố tình. Khối cần thử nằm ở doc_imu.h.
//
//   ImuGia <--SPI, INT, FSYNC--> KhoiDocImu --HangDoi--> ArmGia
//
// Số đo lấy từ file IMU thật của EuRoC. Đây chỉ là giả lập theo datasheet, có IMU thật vẫn phải thử lại.
//
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "g++ -O2 systemc/doc_imu.cpp -o /tmp/doc_imu -lsystemc && /tmp/doc_imu"

#include "doc_imu.h"
#include <array>     // array: mảng cố định, chép được như một biến
#include <climits>   // INT_MAX: số nguyên lớn nhất
#include <cmath>     // lround (làm tròn), fabs (bỏ dấu âm của số thực)
#include <cstdio>    // sscanf: tách số ra khỏi một dòng chữ
#include <sstream>   // ostringstream: in vào một chuỗi chữ thay vì ra màn hình
#include <memory>    // unique_ptr: tự dọn bộ nhớ khi không dùng nữa

typedef std::array<short, 6> SauSo;   // gia tốc x y z, tốc độ xoay x y z, dạng số nguyên của chip


// Đổi một số thực sang số nguyên 16 bit như chip. Chip không bao giờ ra -32768 và -32767 (mục 14.34).
short lam_tron(double x) {
    return std::min(32767L, std::max(-32766L, lround(x)));
}

// Đọc file IMU của EuRoC: giờ, tốc độ xoay x y z (rad/giây), gia tốc x y z (m/s2).
std::vector<SauSo> doc_euroc(std::string ten) {
    std::vector<SauSo> bang;
    std::ifstream file(ten);
    std::string dong;
    while (std::getline(file, dong)) {       // lấy từng dòng
        double w[3], a[3];
        // %*[^,] là bỏ qua cột giờ, %lf là đọc một số thực. Dòng tiêu đề không đủ 6 số nên bị bỏ.
        if (sscanf(dong.c_str(), "%*[^,],%lf,%lf,%lf,%lf,%lf,%lf", w, w+1, w+2, a, a+1, a+2) != 6) continue;
        SauSo s;
        for (int i = 0; i < 3; i++) {
            s[i] = lam_tron(a[i] / 9.80665 * 8192);              // khoảng 4 g: 8192 mỗi g (mục 3.2)
            s[i + 3] = lam_tron(w[i] * 180 / M_PI * 65.5);       // 500 độ/giây: 65,5 mỗi độ/giây (mục 3.1)
        }
        bang.push_back(s);
    }
    return bang;
}


// IMU GIẢ LẬP, làm theo datasheet. Nó còn tự ghi lại sự thật (nhat_ky, luc_xung) để chấm điểm.
SC_MODULE(ImuGia) {
    sc_in<bool> cs, sck, mosi, fsync;
    sc_out<bool> miso, chan_int;

    const std::vector<SauSo>* bang = nullptr;  // số đo để phát ra. * : chỉ giữ địa chỉ, không chép
    // Đồng hồ của IMU không bao giờ khớp hẳn với FPGA. Cho lệch 0,0067 % để khoảng cách từ xung tới
    // số đo trôi dần suốt 1 phút, từ 5 ms xuống 1 ms, chứ không đứng yên một chỗ.
    double chu_ky_ns = 4999663.137;

    // Các lỗi cố tình. Số thứ tự là lần đo thứ mấy từ lúc bật cảm biến; -1 là lúc chưa bật.
    Byte ten_chip = 0x47;
    int o_khong_ghi_duoc = -1;                     // ghi vào ô này thì không ăn
    int ket_tu = -1, ket_den = -1, ket_gia_tri = 0;  // dây MISO kẹt ở 0 hoặc 1 trong khoảng này
    int mat_int = -1;                              // lần đo này không báo INT
    int tre_int = -1;  double tre_us = 0;          // lần đo này báo INT trễ
    int chet_tu = INT_MAX;                         // từ lần này trở đi thì im luôn

    Byte r[8][128];        // các thanh ghi: 8 trang, mỗi trang 128 ô
    int trang = 0, lan_do = -1;
    int so_bit = 0;        // số bit đã nhận từ lúc CS xuống 0
    unsigned vao = 0;      // các bit đã nhận
    Byte dia_chi = 0, byte_ra = 0;
    bool la_doc = false, bit_ra = false, xung_cho = false, int_cho = false, tat = false;
    sc_time luc_cs, luc_mosi, luc_sck, luc_xoa, luc_bat, luc_fsync;  // giờ của lần gần nhất
    sc_event ev_ra, ev_bat, ev_int;                // sc_event: chuông để đánh thức một khối
    int sai_luat = 0;      // số lần khối đọc phạm luật của datasheet
    struct LanBao { So64 ps; int lan_do; };        // một lần INT lên: giờ (pico giây) và lần đo thứ mấy
    std::vector<LanBao> nhat_ky;
    std::vector<So64> luc_xung;                    // giờ của từng xung chụp nhận được

    sc_time da_qua(sc_time tu) { return sc_time_stamp() - tu; }

    void ve_mac_dinh() {   // giá trị lúc mới bật (bảng "Reset value" ở mục 14 và 15)
        for (auto& t : r) for (Byte& o : t) o = 0;
        r[0][0x14] = 0x00;  r[0][0x2D] = 0x10;  r[0][0x4F] = 0x06;  r[0][0x50] = 0x06;  r[0][0x52] = 0x11;
        r[0][0x54] = 0x23;  r[0][0x62] = 0x10;  r[0][0x64] = 0x10;  r[0][0x65] = 0x10;
        for (int o = 0x1F; o <= 0x29; o += 2) r[0][o] = 0x80;  // chưa đo thì số đo là -32768
        r[0][0x75] = ten_chip;
        trang = 0;
        luc_xoa = sc_time_stamp();
    }

    bool dang_do() { return (r[0][0x4E] & 0x0F) == 0x0F; }  // cả hai cảm biến đang bật

    void ghi(Byte o, Byte gia_tri) {
        if (dang_do() && da_qua(luc_bat) < sc_time(200, SC_US)) sai_luat++;  // mục 14.36
        if (o == 0x76) { trang = gia_tri & 7; return; }
        if (trang == 0 && ((o >= 0x1D && o <= 0x2F) || o == 0x75)) return;   // các ô chỉ đọc
        if (trang == 0 && o == 0x11 && (gia_tri & 1)) { ve_mac_dinh(); return; }
        if (o == o_khong_ghi_duoc) return;
        bool truoc = dang_do();
        r[trang][o] = gia_tri;
        if (!truoc && dang_do()) { luc_bat = sc_time_stamp(); ev_bat.notify(); }  // notify: bấm chuông
        if (trang == 0 && o == 0x14) ev_int.notify();        // đổi mức nghỉ của chân INT
    }

    Byte doc(Byte o) {
        if (o == 0x76) return trang;
        Byte gia_tri = r[trang][o];
        if (trang == 0 && o == 0x2D) r[0][0x2D] = 0;         // INT_STATUS đọc xong thì tự về 0 (mục 14.21)
        return gia_tri;
    }

    // Chạy mỗi khi SCK đổi.
    void khi_sck() {
        if (cs.read()) return;                               // không được chọn thì không nghe
        if (sck.read()) {                                    // SCK lên: nhận một bit
            if (da_qua(luc_mosi) < sc_time(13, SC_NS)) sai_luat++;  // bit phải có sẵn 13 ns (mục 3.5)
            if (so_bit == 0 && da_qua(luc_cs) < sc_time(39, SC_NS)) sai_luat++;
            if (da_qua(luc_xoa) < sc_time(1, SC_MS)) sai_luat++;    // mới bật hoặc mới xóa: đợi 1 ms
            luc_sck = sc_time_stamp();
            vao = vao << 1 | mosi.read();
            so_bit++;
            if (so_bit == 8) { la_doc = vao & 0x80; dia_chi = vao & 127; }  // bit đầu là 1: đọc
            if (so_bit == 16 && !la_doc) ghi(dia_chi, vao & 255);
        } else if (so_bit >= 8) {                            // SCK xuống, đã biết địa chỉ: gửi một bit
            if (so_bit % 8 == 0 && la_doc) byte_ra = doc(dia_chi++ & 127);
            bit_ra = byte_ra >> (7 - so_bit % 8) & 1;
            ev_ra.notify(21.5, SC_NS);                       // bit ra chậm nhất 21,5 ns sau (mục 3.5)
        }
    }

    void khi_mosi() {
        luc_mosi = sc_time_stamp();
        if (!cs.read() && so_bit > 0 && da_qua(luc_sck) < sc_time(8, SC_NS)) sai_luat++;  // phải giữ 8 ns
    }

    void khi_cs() {
        luc_cs = sc_time_stamp();
        so_bit = vao = 0;
        ev_ra.notify(28, SC_NS);                             // thả dây MISO sau 28 ns
    }

    // Đưa bit ra dây MISO. Không được chọn thì IMU thả dây, chân Pmod tự kéo lên 1.
    void khi_ra() {
        bool ket = lan_do >= ket_tu && lan_do < ket_den;
        miso.write(ket ? ket_gia_tri : cs.read() || bit_ra);  // || nghĩa là "hoặc"
    }

    // Xung chụp tới chân số 9. Chỉ có tác dụng khi chân đó đã được chọn làm FSYNC.
    void khi_fsync() {
        luc_xung.push_back(sc_time_stamp().value());
        if ((r[1][0x7B] >> 1 & 3) != 1) return;
        luc_fsync = sc_time_stamp();
        xung_cho = true;
        r[0][0x2D] |= 0x40;                                  // bit "có FSYNC". |= là bật thêm bit
    }

    // Đo liên tục, mỗi chu kỳ một lần.
    void chay() {
        while (!tat) {
            if (!dang_do()) { wait(ev_bat); lan_do = -1; }
            // Chỉ biết hai tốc độ: 200 lần/giây (số 7), còn lại coi như 1000 lần/giây (mặc định).
            bool dung_toc_do = (r[0][0x4F] & 15) == 7 && (r[0][0x50] & 15) == 7;
            wait(dung_toc_do ? chu_ky_ns : chu_ky_ns / 5, SC_NS);
            if (++lan_do >= chet_tu || lan_do >= (int)bang->size()) return;

            int dau_fsync = r[0][0x62] >> 4 & 7;             // gắn dấu FSYNC vào trục nào (mục 14.48)
            for (int i = 0; i < 6; i++) {
                // Bảng đã tính sẵn cho khoảng đo số 2. Chọn khoảng khác thì số gấp đôi hoặc còn một nửa.
                int khoang = r[0][i < 3 ? 0x50 : 0x4F] >> 5;
                short v = lam_tron((*bang)[lan_do][i] * (1 << khoang) / 4.0);
                if (dau_fsync >= 2 && i == (dau_fsync < 5 ? dau_fsync + 1 : dau_fsync - 5))
                    v = (v & ~1) | xung_cho;                 // dấu FSYNC chiếm mất bit cuối
                r[0][0x1F + 2 * i] = v >> 8 & 255;           // byte lớn
                r[0][0x20 + 2 * i] = v & 255;                // byte nhỏ
            }
            r[0][0x2D] |= 0x08;                              // bit "có số đo mới"

            // Lần đo đầu tiên sau xung: ghi khoảng cách tính bằng micro giây CỦA IMU (mục 14.19, 14.20).
            if (xung_cho && (r[0][0x54] & 0x0B) == 0x03) {
                int us = da_qua(luc_fsync) / sc_time(chu_ky_ns / 5000, SC_NS);
                r[0][0x2B] = us >> 8 & 255;
                r[0][0x2C] = us & 255;
            }
            xung_cho = false;

            // Báo INT nếu đã bật, và đã tắt INT_ASYNC_RESET như mục 12.6 yêu cầu.
            if ((r[0][0x65] & 0x08) && !(r[0][0x64] & 0x10) && lan_do != mat_int) {
                int_cho = true;
                ev_int.notify(lan_do == tre_int ? tre_us : 0, SC_US);
            }
        }
    }

    // Lái chân INT: bình thường ở mức nghỉ, có số đo thì đổi mức trong 100 micro giây (mục 14.50).
    void lai_int() {
        while (true) {
            wait(ev_int);
            bool muc_bao = r[0][0x14] & 1;                   // 1: báo bằng mức 1. 0: báo bằng mức 0
            if (int_cho) {
                int_cho = false;
                nhat_ky.push_back({sc_time_stamp().value(), lan_do});
                chan_int.write(muc_bao);
                wait(100, SC_US);
            }
            chan_int.write(!muc_bao);
        }
    }

    SC_CTOR(ImuGia) {
        // SC_METHOD: hàm chạy một mạch rồi thôi, mỗi lần dây trong "sensitive" đổi thì chạy lại.
        SC_METHOD(khi_ra);     sensitive << ev_ra;
        // dont_initialize: đừng chạy thử một lần lúc mới bật.
        SC_METHOD(khi_sck);    sensitive << sck;          dont_initialize();
        SC_METHOD(khi_mosi);   sensitive << mosi;         dont_initialize();
        SC_METHOD(khi_cs);     sensitive << cs;           dont_initialize();
        SC_METHOD(khi_fsync);  sensitive << fsync.pos();  dont_initialize();
        SC_THREAD(chay);
        SC_THREAD(lai_int);
    }
    void start_of_simulation() { ve_mac_dinh(); }         // SystemC tự gọi hàm này lúc bắt đầu chạy
};


// ARM GIẢ LẬP: 10 mili giây ghé hàng đợi một lần, lấy hết. Có thể cho bận một lúc.
SC_MODULE(ArmGia) {
    HangDoi* hang = nullptr;
    std::vector<Mau> nhan;
    size_t nhieu_nhat = 0;            // một lần ghé lấy được nhiều nhất bao nhiêu
    double ban_tu_ms = 0, ban_den_ms = 0;

    void lay_het() {
        size_t truoc = nhan.size();
        Mau m;
        while (hang->lay(m)) nhan.push_back(m);
        nhieu_nhat = std::max(nhieu_nhat, nhan.size() - truoc);
    }
    void chay() {
        while (true) {
            wait(10, SC_MS);
            double ms = sc_time_stamp().to_seconds() * 1000;
            if (ms < ban_tu_ms || ms >= ban_den_ms) lay_het();
        }
    }
    SC_CTOR(ArmGia) { SC_THREAD(chay); }
};


// Một bộ đầy đủ: IMU + khối đọc + ARM. Mỗi lỗi cố tình dùng một bộ riêng, tất cả chạy cùng lúc.
SC_MODULE(HeThong) {
    ImuGia imu;
    KhoiDocImu khoi;
    ArmGia arm;
    sc_signal<bool> cs, sck, mosi, miso, chan_int, xung;

    HeThong(sc_module_name ten, const std::vector<SauSo>& bang)
        : sc_module(ten), imu("imu"), khoi("khoi"), arm("arm") {
        imu.bang = &bang;
        arm.hang = &khoi.hang;
        khoi.spi.cs(cs);      imu.cs(cs);
        khoi.spi.sck(sck);    imu.sck(sck);
        khoi.spi.mosi(mosi);  imu.mosi(mosi);
        khoi.spi.miso(miso);  imu.miso(miso);
        khoi.phat.xung(xung); imu.fsync(xung);               // dây này cũng đi tới camera
        khoi.ghi_gio.chan_int(chan_int);  imu.chan_int(chan_int);
    }
};


// Kết quả chấm một bộ. Các số "sai" phải bằng 0, trừ khi lỗi cố tình làm ra nó.
struct Diem {
    int so_bao = 0;                        // số lần IMU báo INT, kể từ lúc khối bắt đầu chạy
    int sai_so_do = 0, sai_gio = 0, sai_xung = 0, sai_fsync = 0, sai_dem = 0;
    int sai_luat = 0;                      // phạm luật của datasheet, do IMU giả lập đếm
    int so_cap_fsync = 0;                  // số lần so được hai cách tính giờ
    double lech_fsync = 0;                 // hai cách lệch nhau nhiều nhất (micro giây)
    double gan_nhat = 1e9, xa_nhat = 0;    // khoảng cách từ xung tới số đo (micro giây)
    int xung_luc_doc = 0;                  // số xung tới đúng lúc đang đọc SPI, trường hợp khó nhất
    bool tot() { return !sai_so_do && !sai_gio && !sai_xung && !sai_fsync && !sai_dem && !sai_luat; }
};

// So những gì ARM nhận được với sổ của IMU giả lập. dung_sai: hai cách tính giờ được lệch bao nhiêu.
Diem cham(HeThong& h, double dung_sai = 1.01) {              // 1 micro giây của IMU + 1 nhịp 10 ns
    Diem d;
    h.arm.lay_het();
    const auto& so = h.imu.nhat_ky;                          // auto: để máy tự đoán kiểu dữ liệu
    const auto& xung = h.imu.luc_xung;
    size_t dau = 0;                                          // lần báo đầu tiên sau khi khối bắt đầu chạy
    while (dau < so.size() && so[dau].ps <= h.khoi.gio_bat * NHIP_PS) dau++;
    d.so_bao = so.size() - dau;

    unsigned mau_toi = 0, xung_truoc = 0, nhay_coc = 0;      // số thứ tự đang chờ, xung của số đo trước
    for (const Mau& m : h.arm.nhan) {
        if (dau + m.so_mau >= so.size()) { d.sai_dem++; break; }   // nhiều hơn số lần IMU báo
        const auto& that = so[dau + m.so_mau];
        for (int i = 0; i < 6; i++) d.sai_so_do += m.so_do[i] != (*h.imu.bang)[that.lan_do][i];
        // Giờ đúng là nhịp đầu tiên kể từ lúc INT lên: chia rồi làm tròn LÊN.
        d.sai_gio += m.gio != (that.ps + NHIP_PS - 1) / NHIP_PS;

        // Xung gần nhất trước số đo này, tra trong sổ của IMU.
        size_t k = m.so_xung;
        bool co_xung = k >= 1 && k <= xung.size();           // số thứ tự xung có thật không
        bool dung_xung = co_xung && xung[k - 1] == m.gio_xung * NHIP_PS
                         && xung[k - 1] < that.ps && (k == xung.size() || xung[k] >= that.ps);
        d.sai_xung += !dung_xung;

        // Số đo đầu tiên sau một xung, và không bị mất số đo nào ở giữa: so hai cách tính giờ.
        if (co_xung && m.so_xung != xung_truoc && m.so_mau == mau_toi) {
            double us = (m.gio - m.gio_xung) / 100.0;        // 100 nhịp là 1 micro giây
            double lech = fabs(us - m.tu_fsync);
            d.so_cap_fsync++;
            d.sai_fsync += lech > dung_sai;
            d.lech_fsync = std::max(d.lech_fsync, lech);
            d.gan_nhat = std::min(d.gan_nhat, us);
            d.xa_nhat = std::max(d.xa_nhat, us);
            // Đọc SPI mất khoảng 130 micro giây kể từ lúc INT báo. Xung có rơi vào đúng lúc đó không?
            size_t j = dau + m.so_mau;
            if (j > 0 && xung[k - 1] - so[j - 1].ps < 130000000ULL) d.xung_luc_doc++;
        }
        nhay_coc += m.so_mau - mau_toi;
        mau_toi = m.so_mau + 1;
        xung_truoc = m.so_xung;
    }
    // Không số đo nào được biến mất âm thầm: nhận + các loại mất phải bằng số lần IMU báo.
    unsigned da_bao_mat = h.khoi.hang.mat + h.khoi.so_hong + h.khoi.ghi_gio.so_de;
    d.sai_dem += h.arm.nhan.size() + da_bao_mat != (size_t)d.so_bao;
    d.sai_dem += nhay_coc != da_bao_mat;                     // số thứ tự nhảy cóc cũng phải khớp
    // Các xung phải cách nhau đúng 5 triệu nhịp.
    for (size_t i = 1; i < xung.size(); i++) d.sai_xung += xung[i] - xung[i - 1] != 5000000ULL * NHIP_PS;
    d.sai_luat = h.imu.sai_luat;
    return d;
}

bool tat_ca_dat = true;
void bao(std::string ten, bool dat, std::string chi_tiet) {
    std::cout << (dat ? "  dat  " : "  SAI  ") << ten << ": " << chi_tiet << "\n";
    tat_ca_dat = tat_ca_dat && dat;
}
std::string chu(double so) { std::ostringstream o; o << so; return o.str(); }  // đổi số thành chữ


// argv[1] là file IMU, không ghi thì dùng bài V1_01_easy.
int sc_main(int argc, char* argv[]) {
    std::string ten = argc > 1 ? argv[1] : "data/euroc/V1_01_easy/mav0/imu0/data.csv";
    std::vector<SauSo> bang = doc_euroc(ten);
    if (bang.size() < 12100) {                               // 1 phút cần 12.000 số, cộng lúc khởi động
        std::cout << "Thieu file hoac file qua ngan: " << ten << "\n";
        return 1;
    }

    // Tạo các bộ, rồi cài cho mỗi bộ một lỗi. Lần đo số 100 là lần đầu tiên ngay sau một xung chụp,
    // số 103 thì nằm giữa hai xung.
    enum { THUONG, NHANH, KET0_DAU, KET1_DAU, NHAM_CHIP, KHONG_GHI, KET0, KET1,
           MAT_INT, TRE_2MS, TRE_200US, IMU_CHET, BAN_100, BAN_300, SO_BO };
    std::vector<std::unique_ptr<HeThong>> b;
    for (int i = 0; i < SO_BO; i++) b.emplace_back(new HeThong(("bo" + std::to_string(i)).c_str(), bang));

    b[NHANH]->imu.chu_ky_ns = 4951234.567;                   // đồng hồ IMU nhanh 1 % (mức ở mục 3.3.2)
    b[KET0_DAU]->imu.ket_den = INT_MAX;                      // kẹt từ lúc chưa bật tới hết
    b[KET1_DAU]->imu.ket_den = INT_MAX;  b[KET1_DAU]->imu.ket_gia_tri = 1;
    b[NHAM_CHIP]->imu.ten_chip = 0x42;
    b[KHONG_GHI]->imu.o_khong_ghi_duoc = 0x4F;
    for (int i : {KET0, KET1}) { b[i]->imu.ket_tu = 100; b[i]->imu.ket_den = 130; }
    b[KET1]->imu.ket_gia_tri = 1;
    b[MAT_INT]->imu.mat_int = 103;
    b[TRE_2MS]->imu.tre_int = 103;    b[TRE_2MS]->imu.tre_us = 2000;
    b[TRE_200US]->imu.tre_int = 100;  b[TRE_200US]->imu.tre_us = 200;
    b[IMU_CHET]->imu.chet_tu = 100;
    b[BAN_100]->arm.ban_tu_ms = 1000;  b[BAN_100]->arm.ban_den_ms = 1100;
    b[BAN_300]->arm.ban_tu_ms = 1000;  b[BAN_300]->arm.ban_den_ms = 1300;

    // Các bộ có lỗi chỉ cần chạy 10 giây, rồi tắt IMU của chúng cho đỡ tốn máy.
    sc_start(10, SC_SEC);
    for (int i = 1; i < SO_BO; i++) b[i]->imu.tat = true;    // lần đo đang dở vẫn chạy nốt
    sc_start(5.5, SC_MS);                                    // đủ để đọc nốt số đo cuối

    std::cout << "Cac loi co tinh (moi bo chay 10 giay):\n";
    {
        Diem d = cham(*b[NHANH], 1.01 + 50);                 // 5 ms x 1 % = 50 micro giây
        bao("IMU chay nhanh 1 %", d.tot() && d.xung_luc_doc > 0 && !b[NHANH]->khoi.ghi_gio.so_tre,
            chu(d.so_bao) + " so do, lech FSYNC nhieu nhat " + chu(d.lech_fsync) + " us, "
            + chu(d.xung_luc_doc) + " xung toi dung luc dang doc");
    }
    for (int i : {KET0_DAU, KET1_DAU, NHAM_CHIP, KHONG_GHI}) {
        const char* ten_bo[] = {"MISO ket 0 tu dau", "MISO ket 1 tu dau", "nham chip", "khong ghi duoc cai dat"};
        const int ten_phai_ra[] = {0x00, 0xFF, 0x42, 0x47};
        KhoiDocImu& k = b[i]->khoi;
        int j = i - KET0_DAU;
        // Phải báo đúng lỗi, không phát xung, không đưa số đo nào cho ARM.
        bao(ten_bo[j], k.loi == (i == KHONG_GHI ? SAI_CAI_DAT : SAI_TEN_CHIP) && k.ten_chip == ten_phai_ra[j]
                       && b[i]->imu.luc_xung.empty() && b[i]->arm.nhan.empty() && !b[i]->imu.sai_luat,
            "ma loi " + chu(k.loi) + ", ten chip doc ra " + chu(k.ten_chip));
    }
    for (int i : {KET0, KET1}) {
        Diem d = cham(*b[i]);
        bao(i == KET0 ? "MISO ket 0 giua chung" : "MISO ket 1 giua chung", d.tot() && b[i]->khoi.so_hong == 30,
            "bo " + chu(b[i]->khoi.so_hong) + " so hong, can 30");
    }
    for (int i : {MAT_INT, TRE_2MS}) {
        Diem d = cham(*b[i]);
        bao(i == MAT_INT ? "mat 1 lan bao INT" : "INT tre 2 ms", d.tot() && b[i]->khoi.ghi_gio.so_tre == 1,
            "bao tre " + chu(b[i]->khoi.ghi_gio.so_tre) + " lan, can 1");
    }
    {
        // Trễ 0,2 ms thì chưa quá 6 ms nên khối không thấy. Chỉ cách tính bằng FSYNC mới lộ ra.
        Diem d = cham(*b[TRE_200US]);
        bool chi_sai_fsync = d.sai_fsync == 1 && !d.sai_so_do && !d.sai_gio && !d.sai_xung && !d.sai_dem;
        bao("INT tre 0,2 ms", chi_sai_fsync && !b[TRE_200US]->khoi.ghi_gio.so_tre,
            "FSYNC bat duoc " + chu(d.sai_fsync) + " lan, lech " + chu(d.lech_fsync) + " us");
    }
    {
        // Kể từ lần báo INT cuối cùng, cứ 6 ms phải báo trễ một lần.
        Diem d = cham(*b[IMU_CHET]);
        unsigned tre = b[IMU_CHET]->khoi.ghi_gio.so_tre;
        const auto& so = b[IMU_CHET]->imu.nhat_ky;           // back() là phần tử cuối, trống thì không có
        unsigned can = so.empty() ? 0 : (sc_time_stamp().value() - so.back().ps) / 6000000000ULL;
        bao("IMU im luon", d.tot() && tre == can, "bao tre " + chu(tre) + " lan, can " + chu(can));
    }
    for (int i : {BAN_100, BAN_300}) {
        Diem d = cham(*b[i]);
        unsigned mat = b[i]->khoi.hang.mat;
        // Bận 300 ms thì có 60 hoặc 61 số đo tới, cộng tối đa 2 số của lần ghé trước, mà chỉ chứa được 32.
        bool dung = i == BAN_100 ? mat == 0 && b[i]->arm.nhieu_nhat >= 20 : mat >= 28 && mat <= 31;
        bao(i == BAN_100 ? "ARM ban 100 ms" : "ARM ban 300 ms", d.tot() && dung,
            "mat " + chu(mat) + ", nhan " + chu(b[i]->arm.nhan.size()) + " / " + chu(d.so_bao));
    }

    // Bộ bình thường chạy tiếp cho đủ đúng 60 giây tính từ lúc bắt đầu phát xung (bớt 1 micro giây để
    // không dính xung thứ 1.201).
    HeThong& h = *b[THUONG];
    sc_start(sc_time(60, SC_SEC) + sc_time(h.khoi.gio_bat * NHIP_NS, SC_NS) - sc_time_stamp() - sc_time(1, SC_US));
    Diem d = cham(h);
    std::cout << "Chay binh thuong 60 giay:\n";
    bao("du so luong", h.arm.nhan.size() == 12000 && h.imu.luc_xung.size() == 1200 && !d.sai_dem,
        chu(h.arm.nhan.size()) + " so do, " + chu(h.imu.luc_xung.size()) + " xung, mat " + chu(h.khoi.hang.mat));
    bao("khong pham luat datasheet", !d.sai_luat, chu(d.sai_luat) + " lan");
    bao("so do giong het file", !d.sai_so_do, chu(d.sai_so_do) + " so sai");
    bao("gio dung tung nhip", !d.sai_gio && !d.sai_xung && !h.khoi.ghi_gio.so_tre,
        chu(d.sai_gio) + " gio so do sai, " + chu(d.sai_xung) + " gio xung sai");
    bao("gio theo INT khop FSYNC", !d.sai_fsync && d.so_cap_fsync == 1200,
        chu(d.so_cap_fsync) + " lan so, lech nhieu nhat " + chu(d.lech_fsync) + " us, xung cach so do "
        + chu(d.gan_nhat) + " toi " + chu(d.xa_nhat) + " us");

    std::cout << (tat_ca_dat ? "DAT: moi bai thu deu dung\n" : "CHUA DAT\n");
    return tat_ca_dat ? 0 : 1;   // 0 là đạt, 1 là có lỗi
}
