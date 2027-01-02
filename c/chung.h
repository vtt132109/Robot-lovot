// Những phần mà nhiều chương trình C cùng dùng: cỡ ảnh, đọc file, so kết quả, xem giờ.
// Các hàm ở đây chỉ để kiểm tra trên laptop hoặc ARM, không đưa lên FPGA.
//
// File đuôi .h không chạy một mình. File khác viết #include "chung.h" là dùng được,
// giống như import trong Python.

#pragma once         // chỉ lấy file này một lần, dù bị include nhiều lần

#include <stdint.h>  // uint32_t: số nguyên không âm, đúng 32 bit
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

// "static inline" đứng trước hàm: mỗi file .c có bản riêng của hàm này. Nhờ vậy ghép nhiều file .c thành
// một chương trình (c/tu_di.c) thì máy không báo là có hai hàm trùng tên.

// Đọc một file .bin vào mảng. Sai kích thước thì dừng, vì so tiếp cũng vô nghĩa.
// "char*" là chuỗi chữ, "Byte*" là địa chỉ của mảng cần ghi vào.
static inline void doc_file(const char* thu_muc, const char* ten, Byte* mang, size_t so_byte) {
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


// So với kết quả của Python. Trả về 1 (đúng) khi giống hệt, 0 khi có giá trị lệch.
static inline int so_sanh(const char* ten, const Byte* cua_minh, const Byte* python, int so_gia_tri) {
    int so_lech = 0, lech_nhat = 0;
    for (int i = 0; i < so_gia_tri; i++) {
        int lech = abs(cua_minh[i] - python[i]);
        if (lech > 0) so_lech++;
        if (lech > lech_nhat) lech_nhat = lech;
    }
    // %d là chỗ để điền một số nguyên, \n là xuống dòng.
    printf("%s: %d/%d gia tri lech, lech nhieu nhat %d\n", ten, so_lech, so_gia_tri, lech_nhat);
    return so_lech == 0;
}


// Giờ hiện tại, tính bằng mili giây.
static inline double bay_gio(void) {
    struct timespec t;                    // một gói gồm 2 số: giây và nano giây
    clock_gettime(CLOCK_MONOTONIC, &t);   // &t là đưa địa chỉ của t để hàm ghi kết quả vào
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}


// ----- Phần tự đi: những thứ các file klt.c, tim_goc.c, ghep.c, cho_cu.c đưa cho c/tu_di.c dùng -----

typedef struct { double gio, xoay[3], gia[3]; } Imu;       // một lần đo IMU, giờ tính bằng nano giây
typedef struct { double xoay[3][3], cho[3]; } ViTri;       // hướng và chỗ đứng
typedef uint32_t MoTa[8];                                  // mô tả của một điểm: 8 số 32 bit = 256 bit

// Kết quả của một lần nhận ra chỗ cũ. so là số thứ tự mốc cũ, -1 là không nhận ra.
// giua: trung bình các điểm đã khớp nằm ở đâu, để biết đã nhận ra thứ gì trong phòng.
typedef struct { int so, khop; double goc, cho[3], giua[3]; } NhanRa;

// Dòng chỉ có tên hàm và dấu ; ở cuối là lời báo trước: hàm này có thật, nằm ở file khác.
// Cách dùng từng hàm ghi ở chỗ viết hàm đó.
void tim_goc(const Byte hinh[], Byte ra[]);                                                     // c/tim_goc.c
void nhan_hinh(const Byte hinh[]);                                                              // c/klt.c
void do_hai_chieu(const double diem[][2], int n, double moi[][2], Byte* giu);                   // c/klt.c
int loai_sai(const double truoc[][2], const double nay[][2], int n, const int chon[][8], Byte* giu);   // c/ghep.c
int them_hinh(const Imu* imu, int n_imu, double gio, int n, const int* so, const double diem[][2], double toc_banh);
const ViTri* dang_dung(void);                                                                   // c/ghep.c
int can_nho(const ViTri* vao, ViTri* ra);                                                       // c/cho_cu.c
NhanRa nho_hinh(double gio, int n, const double diem[][2], const MoTa* mo_ta, const ViTri* vao, ViTri* ra);
void boc_khac_nhau(uint32_t* hat, int n, int k, int* chon);                                     // c/tu_di.c
