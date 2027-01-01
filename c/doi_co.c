// KHỐI ĐỔI CỠ viết bằng C: thu nhỏ ảnh màu 640 x 480 xuống 320 x 240.
// Cùng công thức với python/khoi_anh.py, cùng cách nhớ 1 hàng ảnh với systemc/doi_co.h.
//
// Mỗi điểm mới được pha từ 4 điểm cũ gần nhất:
//
//     trên trái -- trên phải
//         |    (mới)   |         gần điểm nào thì lấy điểm đó nhiều hơn
//     dưới trái -- dưới phải
//
// Hàm doi_co chỉ dùng số nguyên, mảng cố định, vòng lặp có giới hạn,
// để sau này đưa lên FPGA bằng Vitis HLS được.
//
// Cần có dữ liệu mẫu trước:  .venv\Scripts\python.exe python\do_khoi.py
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "gcc -O2 c/doi_co.c -o /tmp/doi_co_c && /tmp/doi_co_c"

#include "chung.h"   // các phần dùng chung: cỡ ảnh, đọc file, so sánh, đo giờ

#define RONG_MOI 320
#define CAO_MOI 240

// Khối này chỉ THU NHỎ. Phóng to thì phải viết khác.
// #if và #error: sai điều kiện thì báo lỗi ngay lúc biên dịch.
#if RONG_MOI >= RONG || CAO_MOI >= CAO
#error Khoi nay chi thu nho anh
#endif


// Điểm mới thứ i nằm ở đâu trên ảnh cũ, giống hàm vi_tri trong Python.
// Kết quả đã nhân 2048 để giữ phần lẻ bằng số nguyên:
//   ">> 11" (chia 2048) ra phần nguyên, "& 2047" (lấy 11 bit cuối) ra phần lẻ.
int vi_tri(int i, int cu, int moi) {
    return (2 * i + 1) * cu * 2048 / (2 * moi) - 1024;
}


void doi_co(const Byte vao[SO_DIEM * 3], Byte ra[RONG_MOI * CAO_MOI * 3]) {
    // Đọc ảnh lần lượt từng điểm như một dây chuyền. Bốn điểm cũ nằm ở 2 hàng,
    // nên chỉ cần nhớ 1 hàng trước đó: 640 điểm x 3 màu = 1.920 byte.
    Byte hang_truoc[RONG][3] = {{0}};  // mảng 2 chiều: [điểm thứ mấy][màu nào]

    int hang_moi = 0, cot_moi = 0;     // điểm mới đang chờ được tính
    int vt_y = vi_tri(0, CAO, CAO_MOI);
    int vt_x = vi_tri(0, RONG, RONG_MOI);

    for (int y = 0; y < CAO; y++) {
        int tren_trai[3] = {0}, duoi_trai[3] = {0};  // hai điểm của cột vừa đi qua

        for (int x = 0; x < RONG; x++) {
            // Điểm vừa đọc là góc dưới bên phải. Nếu nó nằm ngay sau vị trí cần tìm
            // đúng 1 ô thì đã có đủ 4 điểm, tính được điểm mới. && nghĩa là "và".
            int du_4_diem = hang_moi < CAO_MOI && y == (vt_y >> 11) + 1 && x == (vt_x >> 11) + 1;
            int le_x = vt_x & 2047, le_y = vt_y & 2047;

            for (int m = 0; m < 3; m++) {             // ba màu
                int duoi_phai = vao[(y * RONG + x) * 3 + m];
                int tren_phai = hang_truoc[x][m];     // điểm ngay phía trên nó

                if (du_4_diem) {
                    // Pha theo chiều ngang trước. Hai hệ số luôn cộng lại bằng 2048.
                    int tren = tren_trai[m] * (2048 - le_x) + tren_phai * le_x;
                    int duoi = duoi_trai[m] * (2048 - le_x) + duoi_phai * le_x;
                    // Pha tiếp theo chiều dọc. Đã nhân 2048 hai lần nên chia lại cho 2 mũ 22.
                    // 1 << 21 là một nửa của số đó, cộng trước để làm tròn.
                    ra[(hang_moi * RONG_MOI + cot_moi) * 3 + m] =
                        (tren * (2048 - le_y) + duoi * le_y + (1 << 21)) >> 22;
                }

                hang_truoc[x][m] = duoi_phai;         // nhớ lại cho hàng kế tiếp
                tren_trai[m] = tren_phai;             // trượt ô 2 x 2 sang phải một cột
                duoi_trai[m] = duoi_phai;
            }

            if (du_4_diem) {                  // chuyển sang điểm mới kế tiếp
                cot_moi++;
                if (cot_moi == RONG_MOI) {    // hết hàng thì xuống hàng mới
                    cot_moi = 0;
                    hang_moi++;
                    vt_y = vi_tri(hang_moi, CAO, CAO_MOI);
                }
                vt_x = vi_tri(cot_moi, RONG, RONG_MOI);
            }
        }
    }
}


// ----- Từ đây trở xuống chỉ để kiểm tra và đo giờ, không đưa lên FPGA. -----

// Để các mảng lớn ở ngoài hàm, vì để trong hàm có thể tràn bộ nhớ tạm (stack).
Byte anh[SO_DIEM * 3];
Byte nho[RONG_MOI * CAO_MOI * 3], nho_python[RONG_MOI * CAO_MOI * 3];


// argv[1] là thư mục dữ liệu, không ghi thì dùng data/mau.
int main(int argc, char* argv[]) {
    const char* thu_muc = argc > 1 ? argv[1] : "data/mau";
    doc_file(thu_muc, "doi_co.vao.bin", anh, sizeof anh);  // sizeof: mảng dài bao nhiêu byte
    doc_file(thu_muc, "doi_co.ra.bin", nho_python, sizeof nho_python);

    double bat_dau = bay_gio();
    for (int lan = 0; lan < SO_LAN; lan++) doi_co(anh, nho);
    double ms = (bay_gio() - bat_dau) / SO_LAN;

    int dat = so_sanh("Doi co", nho, nho_python, sizeof nho);
    // %.2f là số thực, lấy 2 chữ số sau dấu phẩy.
    printf("Thoi gian trung binh: %.2f ms\n", ms);
    printf(dat ? "DAT: giong het Python\n" : "CHUA DAT\n");
    return dat ? 0 : 1;  // trả về 0 nghĩa là chương trình chạy tốt
}
