// KHỐI ĐỔI XÁM + LÀM MỜ cho FPGA. Cùng công thức với c/xam_mo.c.
//
// Khác bản C: ở đây có 6 khối nhỏ chạy CÙNG LÚC như dây chuyền, chuyền dữ liệu cho nhau qua
// hàng đợi (hls::stream). Khối trước làm xong điểm nào là khối sau làm tiếp điểm đó ngay.
//
//   đọc RAM → tách điểm → đổi xám → làm mờ → gom 8 điểm → ghi RAM
//
// Các dòng #pragma HLS là lời dặn cho Vitis HLS, chương trình C thường sẽ bỏ qua:
//   PIPELINE II=1   mỗi nhịp đồng hồ bắt đầu một lượt lặp mới, không đợi lượt trước xong
//   DATAFLOW        cho các khối bên trong chạy cùng lúc
//   INTERFACE       khối nối với bên ngoài bằng kiểu cổng nào
//
// Chạy thử và đổi thành mạch: xem hls/chay.tcl

#include <hls_stream.h>   // hls::stream: hàng đợi, ai vào trước thì ra trước
#include "xam_mo.h"

typedef ap_uint<8> Byte;
typedef ap_uint<24> DiemMau;   // một điểm màu: 8 bit thấp là xanh dương, rồi xanh lá, rồi đỏ


// Khối 1: đọc ảnh màu từ RAM, mỗi lần 8 byte.
// Dấu & là đưa chính hàng đợi đó vào hàm, không phải bản sao.
static void doc_ram(const Tu anh_mau[SO_TU_VAO], hls::stream<Tu>& ra) {
    for (int i = 0; i < SO_TU_VAO; i++) {
#pragma HLS PIPELINE II=1
        ra.write(anh_mau[i]);
    }
}


// Khối 2: cắt các từ 8 byte thành từng điểm 3 byte.
// 8 không chia hết cho 3, nên phải giữ lại phần dư để ghép với từ kế tiếp.
static void tach_diem(hls::stream<Tu>& vao, hls::stream<DiemMau>& ra) {
    ap_uint<80> kho = 0;       // chỗ giữ tạm, nhiều nhất 2 byte dư + 8 byte mới = 10 byte
    ap_uint<4> so_byte = 0;    // trong kho đang có mấy byte

    for (int i = 0; i < SO_DIEM; i++) {
#pragma HLS PIPELINE II=1
        if (so_byte < 3) {     // không đủ một điểm thì lấy thêm một từ
            // << là dịch trái, để 8 byte mới nằm ngay sau các byte còn dư. | là ghép hai phần lại.
            kho |= ap_uint<80>(vao.read()) << (so_byte * 8);
            so_byte += 8;
        }
        ra.write(kho.range(23, 0));   // range(23, 0): lấy 24 bit thấp nhất
        kho >>= 24;                   // bỏ 3 byte vừa lấy
        so_byte -= 3;
    }
}


// Khối 3: điểm màu thành điểm xám.
static void doi_xam(hls::stream<DiemMau>& vao, hls::stream<Byte>& ra) {
    for (int i = 0; i < SO_DIEM; i++) {
#pragma HLS PIPELINE II=1
        DiemMau d = vao.read();
        int xanh_duong = d.range(7, 0);
        int xanh_la = d.range(15, 8);
        int mau_do = d.range(23, 16);
        // >> 15 là chia cho 32768. Cộng trước một nửa (16384) để làm tròn.
        ra.write((xanh_duong * 3735 + xanh_la * 19235 + mau_do * 9798 + 16384) >> 15);
    }
}


// Khối 4: làm mờ bằng ô 3 x 3 (1 2 1 / 2 4 2 / 1 2 1, chia 16). Chỉ nhớ 2 hàng ảnh.
// Lúc đọc điểm (y, x) thì tính được điểm (y-1, x-1), nên vòng lặp chạy thêm 1 hàng và 1 cột.
static void lam_mo(hls::stream<Byte>& vao, hls::stream<Byte>& ra) {
    Byte hang_truoc[RONG];        // hàng y - 1
    Byte hang_truoc_nua[RONG];    // hàng y - 2
    int cot_trai = 0, cot_giua = 0;

    for (int y = 0; y <= CAO; y++) {
        for (int x = 0; x <= RONG; x++) {
#pragma HLS PIPELINE II=1
            int cot_phai;         // tổng của cột đang xét: trên + 2 x giữa + dưới

            if (x < RONG) {
                int tren = hang_truoc_nua[x];
                int giua = hang_truoc[x];
                int duoi = y < CAO ? int(vao.read()) : tren;  // hết ảnh: soi gương, dưới = trên
                if (y == 1) tren = duoi;                      // hàng đầu tiên: trên = dưới
                cot_phai = tren + 2 * giua + duoi;

                hang_truoc_nua[x] = giua;                     // đẩy các hàng lùi lại một bậc
                hang_truoc[x] = duoi;
            } else {
                cot_phai = cot_trai;          // mép phải: soi gương, phải = trái
            }
            if (x == 1) cot_trai = cot_phai;  // mép trái: trái = phải

            if (y > 0 && x > 0) {
                ra.write((cot_trai + 2 * cot_giua + cot_phai + 8) >> 4);  // >> 4 là chia cho 16
            }
            cot_trai = cot_giua;              // trượt ô 3 x 3 sang phải một cột
            cot_giua = cot_phai;
        }
    }
}


// Khối 5: gom 8 điểm xám thành một từ 8 byte.
static void gom_diem(hls::stream<Byte>& vao, hls::stream<Tu>& ra) {
    Tu tu = 0;
    for (int i = 0; i < SO_DIEM; i++) {
#pragma HLS PIPELINE II=1
        tu = (vao.read(), tu.range(63, 8));   // (a, b): nối a vào trước b. Điểm đầu tiên nằm thấp nhất
        if (i % 8 == 7) ra.write(tu);         // % là lấy phần dư: cứ đủ 8 điểm thì gửi đi
    }
}


// Khối 6: ghi kết quả ra RAM.
static void ghi_ram(hls::stream<Tu>& vao, Tu anh_mo[SO_TU_RA]) {
    for (int i = 0; i < SO_TU_RA; i++) {
#pragma HLS PIPELINE II=1
        anh_mo[i] = vao.read();
    }
}


// Khối lớn: nối 6 khối nhỏ lại. ARM sẽ gọi khối này.
void xam_mo(const Tu anh_mau[SO_TU_VAO], Tu anh_mo[SO_TU_RA]) {
    // m_axi: khối tự đọc, ghi RAM. offset=slave: ARM cho biết ảnh nằm ở địa chỉ nào.
#pragma HLS INTERFACE m_axi port=anh_mau offset=slave bundle=doc depth=SO_TU_VAO
#pragma HLS INTERFACE m_axi port=anh_mo offset=slave bundle=ghi depth=SO_TU_RA
    // s_axilite: ARM ra lệnh bắt đầu và hỏi xem đã xong chưa.
#pragma HLS INTERFACE s_axilite port=return
#pragma HLS DATAFLOW

    hls::stream<Tu> tu_vao, tu_ra;
    hls::stream<DiemMau> diem_mau;
    hls::stream<Byte> diem_xam, diem_mo;
    // depth: hàng đợi chứa được bao nhiêu. Chỗ nối với RAM để dài hơn, vì RAM có lúc đưa chậm.
#pragma HLS STREAM variable=tu_vao depth=64
#pragma HLS STREAM variable=tu_ra depth=64

    doc_ram(anh_mau, tu_vao);
    tach_diem(tu_vao, diem_mau);
    doi_xam(diem_mau, diem_xam);
    lam_mo(diem_xam, diem_mo);
    gom_diem(diem_mo, tu_ra);
    ghi_ram(tu_ra, anh_mo);
}
