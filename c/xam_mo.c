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

#include <stdio.h>   // printf: in ra màn hình, fopen/fread: đọc file
#include <stdlib.h>  // abs: bỏ dấu âm, exit: dừng chương trình
#include <time.h>    // clock_gettime: xem giờ

// #define là đặt tên cho một con số. Máy thay tên bằng số trước khi biên dịch.
#define RONG 640
#define CAO 480
#define SO_DIEM (RONG * CAO)
#define SO_LAN 50  // đo giờ 50 lần rồi lấy trung bình, vì mỗi lần nhanh chậm hơi khác nhau

// "unsigned char" là số nguyên 8 bit, từ 0 tới 255, giống uint8 của numpy. Đặt tên ngắn là Byte.
typedef unsigned char Byte;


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

// Đọc một file .bin vào mảng. Sai kích thước thì dừng, vì so tiếp cũng vô nghĩa.
// "char*" là chuỗi chữ, "Byte*" là địa chỉ của mảng cần ghi vào.
void doc_file(const char* thu_muc, const char* ten, Byte* mang, size_t so_byte) {
    char duong_dan[1000];
    // snprintf: giống printf nhưng viết vào một chuỗi. %s là chỗ để điền chữ.
    snprintf(duong_dan, sizeof duong_dan, "%s/%s", thu_muc, ten);

    FILE* file = fopen(duong_dan, "rb");  // "rb": đọc file dạng số, không phải chữ
    // fread trả về số byte đọc được. fgetc đọc thêm 1 byte, ra EOF nghĩa là đã hết file.
    if (file == NULL || fread(mang, 1, so_byte, file) != so_byte || fgetc(file) != EOF) {
        printf("Thieu file hoac sai kich thuoc: %s\nChay python/do_khoi.py truoc.\n", duong_dan);
        exit(1);
    }
    fclose(file);
}


// So với kết quả của Python. Trả về 1 (đúng) khi giống hệt từng điểm, 0 khi có điểm lệch.
int so_sanh(const char* ten, const Byte* cua_minh, const Byte* python) {
    int so_diem_lech = 0, lech_nhat = 0;
    for (int i = 0; i < SO_DIEM; i++) {
        int lech = abs(cua_minh[i] - python[i]);
        if (lech > 0) so_diem_lech++;
        if (lech > lech_nhat) lech_nhat = lech;
    }
    // %d là chỗ để điền một số nguyên, \n là xuống dòng.
    printf("%s: %d/%d diem lech, lech nhieu nhat %d\n", ten, so_diem_lech, SO_DIEM, lech_nhat);
    return so_diem_lech == 0;
}


// Giờ hiện tại, tính bằng mili giây.
double bay_gio(void) {
    struct timespec t;                    // một gói gồm 2 số: giây và nano giây
    clock_gettime(CLOCK_MONOTONIC, &t);   // &t là đưa địa chỉ của t để hàm ghi kết quả vào
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}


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

    int dung_xam = so_sanh("Doi xam", xam, xam_python);
    int dung_mo = so_sanh("Lam mo ", mo, mo_python);
    // %.2f là số thực, lấy 2 chữ số sau dấu phẩy.
    printf("Thoi gian trung binh: doi xam %.2f ms, lam mo %.2f ms, ca hai %.2f ms\n",
           tong_xam / SO_LAN, tong_mo / SO_LAN, (tong_xam + tong_mo) / SO_LAN);

    int dat = dung_xam && dung_mo;
    printf(dat ? "DAT: giong het Python\n" : "CHUA DAT\n");
    return dat ? 0 : 1;  // trả về 0 nghĩa là chương trình chạy tốt
}
