// KHỐI ĐỔI XÁM + LÀM MỜ viết bằng C. Cùng công thức với python/khoi_anh.py,
// cùng cách nhớ 2 hàng ảnh với systemc/xam_mo.cpp.
//
// Khác bản SystemC: ở đây không giả lập thời gian, chương trình tính thật và đo giờ thật.
// Hai hàm doi_xam và lam_mo chỉ dùng số nguyên, mảng cố định, vòng lặp có giới hạn,
// để sau này đưa lên FPGA bằng Vitis HLS được.
//
// Cần có dữ liệu mẫu trước:  .venv\Scripts\python.exe python\do_khoi.py
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "gcc -O2 c/xam_mo.c -o /tmp/xam_mo_c && /tmp/xam_mo_c"

#include "chung.h"   // các phần dùng chung: cỡ ảnh, đọc file, so sánh, đo giờ


// Khối 1: ảnh màu thành ảnh xám.
// "void" là hàm không trả về gì, kết quả được ghi thẳng vào mảng xam.
// "const" là hứa chỉ đọc mảng mau, không sửa nó.
void doi_xam(const Byte mau[SO_DIEM * 3], Byte xam[SO_DIEM]) {
    for (int i = 0; i < SO_DIEM; i++) {  // i++ là tăng i thêm 1
        // Cứ 3 số liền nhau là một điểm: xanh dương, xanh lá, đỏ.
        int xanh_duong = mau[3 * i];
        int xanh_la = mau[3 * i + 1];
        int mau_do = mau[3 * i + 2];

        // >> 15 là dịch phải 15 bit, tức chia cho 32768. Cộng trước một nửa (16384) để làm tròn.
        xam[i] = (xanh_duong * 3735 + xanh_la * 19235 + mau_do * 9798 + 16384) >> 15;
    }
}


// Khối 2: làm mờ bằng ô 3 x 3 (1 2 1 / 2 4 2 / 1 2 1, chia 16).
void lam_mo(const Byte xam[SO_DIEM], Byte mo[SO_DIEM]) {
    // Đọc ảnh lần lượt từng điểm như một dây chuyền, và chỉ nhớ 2 hàng trước đó.
    // Nhờ vậy trên FPGA chỉ tốn 2 x 640 byte, không phải giữ cả tấm ảnh.
    // "= {0}" là cho tất cả bằng 0 lúc đầu, kẻo chứa số rác.
    Byte hang_truoc[RONG] = {0};       // hàng y - 1
    Byte hang_truoc_nua[RONG] = {0};   // hàng y - 2

    // Muốn tính một điểm thì phải có điểm bên phải và hàng bên dưới nó.
    // Vì vậy lúc đọc điểm (y, x) thì mới tính được điểm (y-1, x-1).
    // Hai vòng lặp chạy thêm 1 lượt (<= thay vì <) để tính nốt hàng cuối và cột cuối.
    for (int y = 0; y <= CAO; y++) {
        int cot_trai = 0, cot_giua = 0;  // tổng của hai cột vừa đi qua

        for (int x = 0; x <= RONG; x++) {
            int cot_phai;  // tổng của cột đang xét: trên + 2 x giữa + dưới

            if (x < RONG) {
                int tren = hang_truoc_nua[x];
                int giua = hang_truoc[x];
                // "a ? b : c" nghĩa là: nếu a đúng thì lấy b, sai thì lấy c.
                int duoi = y < CAO ? xam[y * RONG + x] : tren;  // hết ảnh: soi gương, dưới = trên
                if (y == 1) tren = duoi;                        // hàng đầu tiên: trên = dưới
                cot_phai = tren + 2 * giua + duoi;

                // Đẩy các hàng lùi lại một bậc, chuẩn bị cho hàng kế tiếp.
                hang_truoc_nua[x] = giua;
                hang_truoc[x] = duoi;
            } else {
                cot_phai = cot_trai;          // mép phải: soi gương, phải = trái
            }
            if (x == 1) cot_trai = cot_phai;  // mép trái: trái = phải

            if (y > 0 && x > 0) {             // && nghĩa là "và"
                // >> 4 là chia cho 16. Cộng trước 8 để làm tròn.
                mo[(y - 1) * RONG + (x - 1)] = (cot_trai + 2 * cot_giua + cot_phai + 8) >> 4;
            }
            cot_trai = cot_giua;              // trượt ô 3 x 3 sang phải một cột
            cot_giua = cot_phai;
        }
    }
}


// ----- Từ đây trở xuống chỉ để kiểm tra và đo giờ, không đưa lên FPGA. -----

// Để các mảng lớn ở ngoài hàm, vì để trong hàm có thể tràn bộ nhớ tạm (stack).
Byte mau[SO_DIEM * 3], xam[SO_DIEM], mo[SO_DIEM];
Byte xam_python[SO_DIEM], mo_python[SO_DIEM];


// argv[1] là thư mục dữ liệu, không ghi thì dùng data/mau.
int main(int argc, char* argv[]) {
    const char* thu_muc = argc > 1 ? argv[1] : "data/mau";
    doc_file(thu_muc, "doi_xam.vao.bin", mau, sizeof mau);  // sizeof: mảng dài bao nhiêu byte
    doc_file(thu_muc, "doi_xam.ra.bin", xam_python, sizeof xam_python);
    doc_file(thu_muc, "lam_mo.ra.bin", mo_python, sizeof mo_python);

    double tong_xam = 0, tong_mo = 0;
    for (int lan = 0; lan < SO_LAN; lan++) {
        double a = bay_gio();
        doi_xam(mau, xam);
        double b = bay_gio();
        lam_mo(xam, mo);
        double c = bay_gio();
        tong_xam += b - a;  // += là cộng thêm vào
        tong_mo += c - b;
    }

    int dung_xam = so_sanh("Doi xam", xam, xam_python, SO_DIEM);
    int dung_mo = so_sanh("Lam mo ", mo, mo_python, SO_DIEM);
    // %.2f là số thực, lấy 2 chữ số sau dấu phẩy.
    printf("Thoi gian trung binh: doi xam %.2f ms, lam mo %.2f ms, ca hai %.2f ms\n",
           tong_xam / SO_LAN, tong_mo / SO_LAN, (tong_xam + tong_mo) / SO_LAN);

    int dat = dung_xam && dung_mo;
    printf(dat ? "DAT: giong het Python\n" : "CHUA DAT\n");
    return dat ? 0 : 1;  // trả về 0 nghĩa là chương trình chạy tốt
}
