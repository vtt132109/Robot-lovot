// VÍ DỤ SYSTEMC ĐẦU TIÊN: khối A gửi 5 con số, khối B nhân đôi từng số.
//
// Dòng bắt đầu bằng // là chú thích, giống dấu # trong Python.
// SystemC là thư viện của C++ để GIẢ LẬP mạch điện: có nhiều khối chạy cùng lúc,
// và có đồng hồ riêng (thời gian giả lập, không phải thời gian thật).
//
// Chạy trong PowerShell (đứng ở thư mục Robot-lovot):
//   wsl -d Lovot -- bash -c "g++ systemc/vi_du.cpp -o /tmp/vi_du -lsystemc && /tmp/vi_du"

#include <systemc>   // giống import trong Python
#include <iostream>  // để in chữ ra màn hình

// "Dùng tên ngắn": viết SC_NS thay vì sc_core::SC_NS.
using namespace sc_core;

// SC_MODULE là một khối mạch, giống một con chip nhỏ.
SC_MODULE(KhoiGui) {
    // Cổng ra. FIFO là hàng đợi: số nào vào trước thì ra trước.
    // <int> nghĩa là hàng đợi này chứa số nguyên.
    sc_fifo_out<int> ra;

    // Việc khối này làm. "void" nghĩa là hàm không trả về gì.
    void chay() {
        // for: i bắt đầu từ 1, còn <= 5 thì lặp tiếp, mỗi vòng tăng i thêm 1.
        for (int i = 1; i <= 5; i++) {
            ra.write(i);       // bỏ số vào hàng đợi, đầy thì đứng chờ
        }
    }

    // SC_CTOR chạy một lần khi tạo khối. SC_THREAD báo: hãy cho hàm chay() chạy song song.
    SC_CTOR(KhoiGui) { SC_THREAD(chay); }
};

SC_MODULE(KhoiNhanDoi) {
    sc_fifo_in<int> vao;   // cổng vào

    void chay() {
        while (true) {             // lặp mãi, vì mạch điện thì luôn chạy
            int so = vao.read();   // lấy một số, chưa có thì đứng chờ
            wait(10, SC_NS);       // giả lập: mỗi lần tính mất 10 nano giây
            // sc_time_stamp() là giờ hiện tại của đồng hồ giả lập.
            std::cout << sc_time_stamp() << ": " << so << " x 2 = " << so * 2 << std::endl;
        }
    }

    SC_CTOR(KhoiNhanDoi) { SC_THREAD(chay); }
};

// Chương trình SystemC bắt đầu từ sc_main, giống main() trong Python.
int sc_main(int, char*[]) {
    sc_fifo<int> day_noi(2);        // hàng đợi nối hai khối, chứa tối đa 2 số

    KhoiGui gui("gui");             // tạo khối, chữ trong ngoặc là tên
    KhoiNhanDoi nhan_doi("nhan_doi");

    gui.ra(day_noi);                // cắm "dây" vào cổng ra của khối này
    nhan_doi.vao(day_noi);          // và cổng vào của khối kia

    sc_start();                     // bấm nút chạy, tới khi không còn gì để làm
    std::cout << "Xong, thoi gian gia lap: " << sc_time_stamp() << std::endl;
    return 0;                       // 0 nghĩa là kết thúc bình thường
}
