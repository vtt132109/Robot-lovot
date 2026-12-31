"""Ép laptop phát HDMI 1080p thật sang board PYNQ-Z1. Chạy trên LAPTOP (Windows), không phải trên board.

Vì sao cần: bộ nhận HDMI trong base.bit chỉ đọc được tín hiệu nhanh (từ 120 MHz, cỡ 1080p),
nhưng board lại tự khai với laptop là màn hình 720p (74,25 MHz). Để mặc định thì board báo
"No incoming video signal detected".

Thứ tự làm, với bài base/video/opencv_face_detect_hdmi trên board:
  1. Chạy ô 1 (nạp base.bit).
  2. Thêm một ô mới, chạy 3 dòng này để board báo "đã cắm màn hình" cho laptop:
         from pynq import MMIO
         chan = MMIO(base.ip_dict['video/hdmi_in/frontend/axi_gpio_hdmiin']['phys_addr'], 0x10)
         chan.write(4, 0); chan.write(0, 1)
  3. Trên laptop:  .venv\\Scripts\\python.exe pynq\\ep_1080p.py
  4. Chạy tiếp ô 2 trở đi.
  5. TV chỉ có 720p thì hình 1080p sẽ xấu. Cổng ra chỉnh riêng được, chỉ sửa hai chỗ:
     - Ô 2, thay dòng hdmi_out.configure(...) bằng:
         hdmi_out.configure(VideoMode(1280, 720, 24), PIXEL_RGB)
     - Ô 5, thay cả ô bằng (nho là khung hình 720p, cv2.resize thu nhỏ hình vào đó):
         nho = hdmi_out.newframe()
         nho[:] = cv2.resize(frame, (1280, 720), interpolation=cv2.INTER_AREA)
         hdmi_out.writeframe(nho)

Đừng chạy file này khi ô 2 đang chờ hình: mất tín hiệu giữa chừng làm Python trên board bị dừng.
Thay đổi chỉ là tạm: rút dây hoặc tắt board thì làm lại từ đầu.
"""
import ctypes                      # ctypes: gọi thẳng các hàm có sẵn của Windows
import sys
import time
from ctypes import c_int32, c_uint16, c_uint32, c_uint64, c_wchar

user32 = ctypes.windll.user32      # thư viện Windows lo phần màn hình

# Các số dưới đây do Windows quy định (tài liệu của hàm SetDisplayConfig).
CHI_MAN_HINH_DANG_BAT = 0x2
CHI_LAPTOP = 0x1 | 0x80            # chỉ dùng màn hình laptop + áp dụng ngay
MO_RONG = 0x4 | 0x80               # chế độ Extend + áp dụng ngay
DUNG_CAU_HINH_MINH_DUA = 0x20
CHI_KIEM_TRA = 0x40                # hỏi Windows "có được không", chưa đổi gì
AP_DUNG = 0x80

TEN_BOARD = "DGL0002"              # mã mà board PYNQ-Z1 tự khai qua dây HDMI


# Mỗi class dưới đây là một "struct" như trong C: khai báo tên và kiểu từng ô,
# đúng thứ tự Windows cần. Không được đổi thứ tự.
class Duong(ctypes.Structure):     # một đường đi: hình của Windows -> một màn hình
    _fields_ = [("nguon_card", c_uint64), ("nguon_id", c_uint32), ("nguon_o", c_uint32), ("nguon_tt", c_uint32),
                ("dich_card", c_uint32 * 2), ("dich_id", c_uint32), ("dich_o", c_uint32), ("cong", c_uint32),
                ("xoay", c_uint32), ("co_hinh", c_uint32), ("hz_tu", c_uint32), ("hz_mau", c_uint32),
                ("quet", c_uint32), ("co_san", c_uint32), ("dich_tt", c_uint32), ("co", c_uint32)]


class TinHieu(ctypes.Structure):   # tín hiệu thật chạy trong dây
    _fields_ = [("nhip", c_uint64), ("dong_tu", c_uint32), ("dong_mau", c_uint32), ("hz_tu", c_uint32),
                ("hz_mau", c_uint32), ("rong", c_uint32), ("cao", c_uint32), ("tong_rong", c_uint32),
                ("tong_cao", c_uint32), ("chuan", c_uint32), ("quet", c_uint32)]


class Hinh(ctypes.Structure):      # kích thước màn hình mà Windows vẽ
    _fields_ = [("rong", c_uint32), ("cao", c_uint32), ("kieu", c_uint32), ("x", c_int32), ("y", c_int32)]


class HinhHoacTinHieu(ctypes.Union):   # Union: hai kiểu dùng chung một chỗ nhớ
    _fields_ = [("tin_hieu", TinHieu), ("hinh", Hinh)]


class CheDo(ctypes.Structure):
    _fields_ = [("loai", c_uint32), ("id", c_uint32), ("card", c_uint32 * 2), ("o", HinhHoacTinHieu)]


class TenManHinh(ctypes.Structure):
    _fields_ = [("loai", c_uint32), ("co", c_uint32), ("card", c_uint32 * 2), ("id", c_uint32),
                ("dau_hieu", c_uint32), ("cong", c_uint32), ("hang", c_uint16), ("ma", c_uint16),
                ("so_cong", c_uint32), ("ten", c_wchar * 64), ("duong_dan", c_wchar * 128)]


# Sai kích thước là Windows đọc nhầm dữ liệu, nên kiểm tra trước khi làm gì khác.
assert (ctypes.sizeof(Duong), ctypes.sizeof(CheDo), ctypes.sizeof(TenManHinh)) == (72, 64, 420)


def doc_cau_hinh():
    """Hỏi Windows đang bật những màn hình nào, trả về (các đường đi, các chế độ)."""
    so_duong, so_che_do = c_uint32(), c_uint32()
    # byref(x) giống &x trong C: đưa địa chỉ để Windows ghi kết quả vào.
    user32.GetDisplayConfigBufferSizes(CHI_MAN_HINH_DANG_BAT, ctypes.byref(so_duong), ctypes.byref(so_che_do))
    duong = (Duong * so_duong.value)()          # tạo mảng có đúng số ô cần
    che_do = (CheDo * so_che_do.value)()
    loi = user32.QueryDisplayConfig(CHI_MAN_HINH_DANG_BAT, ctypes.byref(so_duong), duong,
                                    ctypes.byref(so_che_do), che_do, None)
    if loi:
        sys.exit(f"Windows không cho đọc cấu hình màn hình (mã lỗi {loi}).")
    return duong, che_do


def tim_board(duong):
    """Tìm đường đi tới board. Không thấy thì trả về None."""
    for d in duong:
        ten = TenManHinh(loai=2, co=ctypes.sizeof(TenManHinh), card=d.dich_card, id=d.dich_id)
        user32.DisplayConfigGetDeviceInfo(ctypes.byref(ten))
        if TEN_BOARD in ten.duong_dan.upper():
            return d
    return None


def main():
    duong, che_do = doc_cau_hinh()
    board = tim_board(duong)
    if board is None:                           # có thể Windows đang để "chỉ màn hình laptop"
        user32.SetDisplayConfig(0, None, 0, None, MO_RONG)
        time.sleep(3)
        duong, che_do = doc_cau_hinh()
        board = tim_board(duong)
    if board is None:
        sys.exit("Laptop chưa thấy board. Xem lại dây ở cổng HDMI IN và bước 2 ở đầu file.")

    # Sửa cấu hình: Windows vẽ 1920x1080, tín hiệu trong dây là 1080p 60 Hz chuẩn.
    hinh = che_do[board.nguon_o].o.hinh
    hinh.rong, hinh.cao = 1920, 1080
    th = che_do[board.dich_o].o.tin_hieu
    th.nhip = 148_500_000                       # 148,5 MHz = 2200 x 1125 x 60
    th.dong_tu, th.dong_mau, th.hz_tu, th.hz_mau = 67500, 1, 60, 1
    th.rong, th.cao, th.tong_rong, th.tong_cao = 1920, 1080, 2200, 1125
    board.co_hinh, board.hz_tu, board.hz_mau = 1, 60, 1     # co_hinh = 1: không co giãn hình

    def gui(viec):
        return user32.SetDisplayConfig(len(duong), duong, len(che_do), che_do, DUNG_CAU_HINH_MINH_DUA | viec)

    loi = gui(CHI_KIEM_TRA)
    if loi:
        sys.exit(f"Windows không chấp nhận 1080p cho board (mã lỗi {loi}). Chưa đổi gì.")

    # Phải tắt hẳn cổng HDMI rồi mới bật thẳng vào 1080p. Đổi lúc board đang khoá ở 720p thì không ăn.
    user32.SetDisplayConfig(0, None, 0, None, CHI_LAPTOP)
    time.sleep(4)
    loi = gui(AP_DUNG)
    if loi:
        user32.SetDisplayConfig(0, None, 0, None, MO_RONG)   # hỏng thì trả về chế độ Extend
        sys.exit(f"Không bật được 1080p (mã lỗi {loi}). Đã trả về chế độ Extend.")

    time.sleep(2)
    duong, che_do = doc_cau_hinh()              # đọc lại để chắc là đã đổi thật
    board = tim_board(duong)
    if board is None:
        sys.exit("Đã đổi nhưng laptop không còn thấy board. Kiểm tra dây rồi chạy lại.")
    th = che_do[board.dich_o].o.tin_hieu
    print(f"Laptop đang phát sang board: {th.rong}x{th.cao}, {th.nhip / 1e6} MHz")
    if th.nhip != 148_500_000:
        sys.exit("Windows đã tự đổi về tín hiệu khác. Chạy lại lần nữa.")
    print("Xong. Giờ chạy tiếp ô 2 trên board.")


if __name__ == "__main__":
    main()
