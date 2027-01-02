// KHỐI ĐỌC IMU VÀ PHÁT XUNG CHỤP, mô phỏng bằng SystemC. File này là phần SẼ THÀNH MẠCH trên FPGA.
// IMU giả lập, ARM giả lập và bài thử nằm ở doc_imu.cpp.
//
//   BoPhatXung --xung 20 lần/giây--> dây kích camera VÀ chân FSYNC của IMU
//       | (số thứ tự + giờ của xung)
//       v
//   BoGhiGio <--chân INT: "có số đo mới", 200 lần/giây-- IMU
//       | (giờ của số đo)
//       v
//   KhoiDocImu --dùng BoSpi để lấy 15 byte từ IMU--> HangDoi --> ARM
//
// Mọi khối dùng CHUNG một đồng hồ đếm (hàm dem), nên giờ chụp hình và giờ đo IMU so được với nhau.
//
// Mạch thật có đồng hồ 100 MHz, tức 6 tỉ nhịp mỗi phút. Giả lập từng nhịp thì quá lâu, nên ở đây
// mỗi khối ngủ tới đúng nhịp có việc rồi mới dậy. Giờ vẫn đúng từng nhịp 10 ns.
//
// Các số 0x.. là địa chỉ thanh ghi (ô nhớ cài đặt trong chip), viết ở hệ 16. Tất cả lấy từ datasheet
// ICM-42688-P, DS-000347 bản 1.2. Số mục ghi ở cuối dòng, ví dụ "mục 14.36".

#pragma once

#include "chung.h"

typedef unsigned long long So64;  // số nguyên 64 bit, không âm. Ở 100 MHz thì 5.800 năm mới đầy.

const int NHIP_PS = 10000;             // một nhịp dài 10.000 pico giây, tức 10 ns
const double NUA_NHIP_SPI_NS = 500;    // nửa nhịp SPI. Hai nửa là 1000 ns, tức 1 MHz
const int CHO_LAU_NHAT_US = 6000;      // bình thường 5.000 micro giây có một số đo, quá 6.000 là trễ
const int SO_BYTE = 15;                // số byte đọc mỗi lần, từ ô 0x1F tới ô 0x2D
const int SUC_CHUA = 32;               // hàng đợi chứa 32 số đo = 160 mili giây


// Đồng hồ đếm: số nhịp đã trôi qua. value() là giờ giả lập tính bằng pico giây.
So64 dem() { return sc_time_stamp().value() / NHIP_PS; }

// Tín hiệu từ ngoài tới lúc nào cũng được, nhưng mạch chỉ nhìn thấy nó ở nhịp kế tiếp.
// Hàm này đợi tới nhịp đó. % là phần dư của phép chia.
void cho_toi_nhip() {
    int le = sc_time_stamp().value() % NHIP_PS;
    if (le > 0) wait(NHIP_PS - le, SC_PS);
}


// Một số đo kèm giờ, đúng những gì ARM nhận được.
struct Mau {
    unsigned so_mau;     // số thứ tự: 0, 1, 2... Nhảy cóc nghĩa là có số đo bị mất
    So64 gio;            // số đếm lúc chân INT báo có số đo
    unsigned so_xung;    // tới lúc đó đã phát bao nhiêu xung chụp
    So64 gio_xung;       // số đếm của xung gần nhất trước số đo này
    short so_do[6];      // gia tốc x y z, rồi tốc độ xoay x y z. short: số nguyên 16 bit có dấu
    unsigned short tu_fsync;  // IMU tự đo từ xung tới số đo (micro giây). Chỉ dùng ở số đo đầu sau xung
};

// CHƯA CHẮC, phải đo bằng chip thật: mục 12.7 nói giờ trong FIFO của chip phải nhân 32/30 mới ra micro
// giây thật. Datasheet không nói tu_fsync có cần nhân như vậy không. Ở đây coi như không cần.

// SystemC bắt buộc phải biết cách in một Mau thì mới cho đưa vào sc_fifo. Chỉ cần in số thứ tự.
std::ostream& operator<<(std::ostream& o, const Mau& m) { return o << m.so_mau; }


// Hàng đợi về phía ARM: mảng cố định, dùng xoay vòng. Đầy thì bỏ số đo mới và ĐẾM lại.
struct HangDoi {
    Mau o[SUC_CHUA];
    unsigned da_day = 0, da_lay = 0;  // tổng số đã cho vào và đã lấy ra
    unsigned mat = 0;                 // số số đo bị bỏ vì đầy, ARM đọc được số này

    void day(const Mau& m) {
        if (da_day - da_lay == SUC_CHUA) { mat++; return; }  // hiệu hai số là số đang chứa
        o[da_day++ % SUC_CHUA] = m;   // hết mảng thì quay lại ô 0. x++ là dùng x rồi mới cộng 1
    }
    bool lay(Mau& m) {                // dấu & : hàm ghi thẳng vào biến của người gọi
        if (da_day == da_lay) return false;  // trống
        m = o[da_lay++ % SUC_CHUA];
        return true;
    }
};


// Bộ nói chuyện SPI, kiểu "mode 0" (mục 9.6 và 14.1): lúc nghỉ SCK = 0, hai bên đổi bit khi SCK xuống,
// đọc bit khi SCK lên. Bit lớn nhất đi trước.
SC_MODULE(BoSpi) {
    sc_out<bool> cs, sck, mosi;  // chọn chip (0 là chọn), nhịp truyền, dây gửi sang IMU
    sc_in<bool> miso;            // dây IMU gửi về

    void nghi() { wait(NUA_NHIP_SPI_NS, SC_NS); }

    // Gửi 8 bit, cùng lúc nhận 8 bit.
    Byte doi_byte(Byte gui) {
        Byte nhan = 0;
        for (int i = 7; i >= 0; i--) {         // từ bit 7 (lớn nhất) xuống bit 0
            mosi.write(gui >> i & 1);          // đặt bit lên dây lúc SCK đang 0
            nghi();
            sck.write(true);                   // SCK lên: IMU đọc bit của mình
            nhan = nhan << 1 | miso.read();    // mình cũng đọc bit của IMU, nó đứng yên từ nửa nhịp trước
            nghi();
            sck.write(false);                  // SCK xuống: cả hai đổi sang bit kế tiếp
        }
        return nhan;
    }

    // Đọc n byte liền nhau, bắt đầu từ ô dia_chi. IMU tự chuyển sang ô kế tiếp sau mỗi byte.
    void doc(Byte dia_chi, Byte* ra, int n) {  // Byte* : địa chỉ của mảng để ghi kết quả vào
        cs.write(false);
        nghi();
        doi_byte(0x80 | dia_chi);              // bit đầu là 1 nghĩa là "đọc"
        for (int i = 0; i < n; i++) ra[i] = doi_byte(0);
        nghi();
        cs.write(true);
        nghi();
    }

    // Ghi một byte. Chip này không cho ghi nhiều byte một lần.
    void ghi(Byte dia_chi, Byte gia_tri) {
        cs.write(false);
        nghi();
        doi_byte(dia_chi);                     // bit đầu là 0 nghĩa là "ghi"
        doi_byte(gia_tri);
        nghi();
        cs.write(true);
        nghi();
    }

    SC_CTOR(BoSpi) { cs.initialize(true); }    // mới bật: chưa chọn IMU. Không có SC_THREAD vì
};                                             // các hàm trên chạy trong luồng của KhoiDocImu


// Phát xung chụp 20 lần mỗi giây và ghi giờ của từng xung.
SC_MODULE(BoPhatXung) {
    sc_in<bool> bat;             // 1 thì bắt đầu phát
    sc_out<bool> xung;
    sc_out<unsigned> so_xung;
    sc_out<So64> gio_xung;

    void chay() {
        wait(bat.posedge_event());              // posedge: lúc dây đổi từ 0 lên 1
        for (unsigned i = 1; true; i++) {       // true: chạy mãi
            xung.write(true);
            so_xung.write(i);
            gio_xung.write(dem());
            wait(100, SC_US);                   // xung dài 100 micro giây. Có camera thì xem lại số này
            xung.write(false);
            wait(50000 - 100, SC_US);           // 50.000 micro giây = 1/20 giây
        }
    }
    SC_CTOR(BoPhatXung) { SC_THREAD(chay); }
};


// Canh chân INT và ghi giờ. Phải là khối riêng, để lúc khối khác đang bận đọc SPI thì giờ vẫn đúng.
SC_MODULE(BoGhiGio) {
    sc_in<bool> bat, chan_int;
    sc_in<unsigned> so_xung;
    sc_in<So64> gio_xung;
    sc_fifo_out<Mau> ra;
    unsigned so_mau = 0;   // số lần INT báo
    unsigned so_tre = 0;   // số lần đợi quá 6 mili giây mà INT không báo
    unsigned so_de = 0;    // số lần khối đọc chưa xong thì số mới đã tới

    void chay() {
        wait(bat.posedge_event());
        while (true) {
            wait(CHO_LAU_NHAT_US, SC_US, chan_int.posedge_event());  // đợi INT, nhưng không quá 6 ms
            if (!chan_int.read()) { so_tre++; continue; }  // hết giờ mà INT vẫn 0. continue: quay lại đầu
            cho_toi_nhip();
            Mau m = Mau();                      // tạo một Mau toàn số 0
            m.so_xung = so_xung.read();         // chép số của xung gần nhất
            m.gio_xung = gio_xung.read();
            // INT không đi theo đồng hồ của FPGA nên phải qua 2 ô nhớ cho tín hiệu ổn định.
            // Vì vậy mạch thấy INT trễ đúng 2 nhịp, và trừ lại 2.
            wait(2 * NHIP_NS, SC_NS);
            m.gio = dem() - 2;
            m.so_mau = so_mau++;
            if (!ra.nb_write(m)) so_de++;       // nb_write: đầy thì trả về false chứ không đứng đợi
        }
    }
    SC_CTOR(BoGhiGio) { SC_THREAD(chay); }
};


// Một dòng cài đặt: trang, ô, giá trị. Chip chia thanh ghi thành nhiều "trang" (bank).
struct CaiDat { Byte trang, o, gia_tri; };

const CaiDat BANG_CAI_DAT[] = {
    {1, 0x7B, 0x02},  // INTF_CONFIG5: chân số 9 là FSYNC, mặc định là INT2          (mục 15.18)
    {0, 0x14, 0x03},  // INT_CONFIG: INT1 đẩy kéo, có tin thì lên 1, dạng xung        (mục 14.3)
    {0, 0x64, 0x00},  // INT_CONFIG1: phải tắt INT_ASYNC_RESET thì chân INT mới đúng  (mục 14.50, 12.6)
    {0, 0x65, 0x08},  // INT_SOURCE0: báo "có số đo mới" ra chân INT1                 (mục 14.51)
    {0, 0x4F, 0x47},  // GYRO_CONFIG0: 500 độ/giây, 200 lần/giây                      (mục 14.37)
    {0, 0x50, 0x47},  // ACCEL_CONFIG0: 4 g, 200 lần/giây                             (mục 14.38)
    {0, 0x52, 0x11},  // GYRO_ACCEL_CONFIG0: lọc 100 Hz, là mặc định                  (mục 14.40)
    {0, 0x54, 0x23},  // TMST_CONFIG: đo giờ FSYNC, mịn 1 micro giây, là mặc định     (mục 14.42)
    {0, 0x62, 0x10},  // FSYNC_CONFIG: tính từ lúc xung LÊN. Dấu FSYNC gắn vào số nhiệt độ
                      // (không dùng tới), nên số đo xoay và gia tốc không bị sửa bit (mục 14.48)
    {0, 0x4E, 0x0F},  // PWR_MGMT0: bật cả hai cảm biến, kiểu ít nhiễu. Phải để CUỐI  (mục 14.36)
};

enum Loi { KHONG_LOI, SAI_TEN_CHIP, SAI_CAI_DAT };  // enum: đặt tên cho các số 0, 1, 2


// Khối chính: khởi động IMU, rồi mỗi lần có số đo mới thì đọc về và đưa vào hàng đợi.
SC_MODULE(KhoiDocImu) {
    BoSpi spi;
    BoPhatXung phat;
    BoGhiGio ghi_gio;
    HangDoi hang;
    sc_signal<bool> bat;             // sc_signal: dây nối giữa các khối
    sc_signal<unsigned> so_xung;
    sc_signal<So64> gio_xung;
    sc_fifo<Mau> cho_doc;            // số đo đã có giờ, đang chờ đọc 15 byte

    // Các ô để ARM xem tình trạng.
    Loi loi = KHONG_LOI;
    Byte ten_chip = 0;   // 0x00 hoặc 0xFF thường là đứt dây, số khác là nhầm chip
    So64 gio_bat = 0;    // số đếm lúc bắt đầu chạy
    unsigned so_hong = 0;  // số lần đọc về mà không tin được

    // Ghi một cài đặt rồi đọc lại xem có vào thật không.
    bool ghi_va_kiem(const CaiDat& c) {
        Byte doc_lai;
        spi.ghi(0x76, c.trang);      // REG_BANK_SEL: chọn trang, trang nào cũng có ô này (mục 14.59)
        spi.ghi(c.o, c.gia_tri);
        if (c.o == 0x4E) wait(50, SC_MS);  // vừa bật cảm biến: 200 micro giây đầu cấm ghi, và con quay
                                           // cần khoảng 30 ms mới chạy đều (mục 14.36, 3.1)
        spi.doc(c.o, &doc_lai, 1);   // &doc_lai: địa chỉ của biến doc_lai
        spi.ghi(0x76, 0);            // về lại trang 0
        return doc_lai == c.gia_tri;
    }

    bool khoi_dong() {
        wait(2, SC_MS);              // IMU mới có điện, cần 1 ms mới trả lời (mục 3.3.2)
        spi.ghi(0x76, 0);            // lỡ lần chạy trước để ở trang khác
        spi.doc(0x75, &ten_chip, 1); // WHO_AM_I: tên chip (mục 14.58)
        if (ten_chip != 0x47) { loi = SAI_TEN_CHIP; return false; }
        spi.ghi(0x11, 0x01);         // DEVICE_CONFIG: xóa cài đặt cũ, rồi phải đợi 1 ms (mục 14.1)
        wait(2, SC_MS);
        for (const CaiDat& c : BANG_CAI_DAT) {  // giống "for c in BANG_CAI_DAT" của Python
            if (!ghi_va_kiem(c)) { loi = SAI_CAI_DAT; return false; }
        }
        return true;
    }

    void chay() {
        if (!khoi_dong()) return;    // có lỗi: dừng hẳn, không phát xung. ARM đọc ô "loi" để biết
        gio_bat = dem();
        bat.write(true);
        while (true) {
            Mau m = cho_doc.read();  // đợi tới khi có số đo mới
            Byte b[SO_BYTE];
            // Từ 0x1F (mục 14.7): 6 byte gia tốc, 6 byte tốc độ xoay, 2 byte giờ FSYNC, 1 byte trạng thái.
            spi.doc(0x1F, b, SO_BYTE);

            // Byte cuối là INT_STATUS (mục 14.21), bit 3 là "có số đo mới", lúc này phải là 1.
            // Dây kẹt ở 0 thì bit đó ra 0. Dây kẹt ở 1 thì cả byte ra 0xFF, trong khi bit 7 phải là 0.
            Byte trang_thai = b[SO_BYTE - 1];
            if (!(trang_thai & 0x08) || (trang_thai & 0x80)) { so_hong++; continue; }

            // Mỗi số là 2 byte, byte lớn đi trước. << 8 là đẩy byte lớn lên 8 bit rồi ghép byte nhỏ vào.
            for (int i = 0; i < 6; i++) m.so_do[i] = b[2 * i] << 8 | b[2 * i + 1];
            m.tu_fsync = b[12] << 8 | b[13];
            hang.day(m);
        }
    }

    SC_CTOR(KhoiDocImu) : spi("spi"), phat("phat"), ghi_gio("ghi_gio"), cho_doc(1) {
        phat.bat(bat);            ghi_gio.bat(bat);          // nối dây giữa các khối con
        phat.so_xung(so_xung);    ghi_gio.so_xung(so_xung);
        phat.gio_xung(gio_xung);  ghi_gio.gio_xung(gio_xung);
        ghi_gio.ra(cho_doc);
        SC_THREAD(chay);
    }
};
