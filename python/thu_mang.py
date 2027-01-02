# Bước 1A-T: thử các mạng nhận mặt bằng một lệnh, luôn có SFace để làm mốc so sánh.
#
# Chạy:  .venv\Scripts\python.exe python\thu_mang.py models\mat_tu_train.onnx
# Muốn thử nhiều mạng thì viết thêm các file .onnx phía sau, cách nhau bằng dấu cách.
#
# Cách thử:
#   - Đăng ký 5 người công khai bằng ảnh số 1 tới 10, rồi thử gọi tên với các ảnh còn lại.
#   - 300 người lạ chia đôi: nhóm A để chọn ngưỡng, nhóm B để chấm.
#     Phải chia vì chọn và chấm trên cùng một nhóm thì số đẹp hơn thật.
# File này chỉ in kết quả, không ghi file nào và không đụng tới file đăng ký của robot.

import sys                 # đọc tên file gõ sau lệnh, và dừng chương trình khi có lỗi
import tarfile             # đọc file nén .tgz
from pathlib import Path   # làm việc với đường dẫn

import cv2                 # OpenCV, chạy mạng bằng CPU
import numpy as np         # tính toán trên cả bảng số một lần

# Mượn lại những thứ đã viết ở các file khác.
from cat_mat_lfw import FILE_LFW, THU_MUC_RA
from dang_ky import trung_binh
from so_mat import dien_tich, tao_bo_doi_so
from tim_mat import tao_bo_tim_mat, tim_mat


# 5 người công khai đóng vai người quen. Vị trí trong danh sách (0 tới 4) là "số" của mỗi người.
NGUOI_QUEN = ["Andre_Agassi", "Jennifer_Capriati", "Lleyton_Hewitt", "Serena_Williams", "Tiger_Woods"]
THU_MUC_LA = THU_MUC_RA / "kiem-tra"   # ảnh người lạ, đã cắt sẵn 112 x 112
SO_ANH_DANG_KY = 10                    # ảnh số 1 tới 10 để đăng ký
NGUONG_CO_DINH = 0.5                   # ngưỡng robot đang dùng với SFace
NHAM_CHO_PHEP = 1                      # khi chọn ngưỡng, cho nhầm nhiều nhất 1 người lạ của nhóm A


def doc_cac_mang(cac_file):
    """Đọc SFace và các file .onnx. Trả về danh sách các cặp (tên, mạng)."""
    cac_mang = [("SFace", tao_bo_doi_so())]   # SFace luôn đứng đầu
    for file in cac_file:
        # is_file: có file đó thật không. suffix: đuôi của file.
        if not Path(file).is_file() or Path(file).suffix != ".onnx":
            sys.exit(f"Không thấy file mạng .onnx: {file}")
        # Path(file).stem là tên file đã bỏ thư mục và bỏ đuôi.
        cac_mang.append((Path(file).stem, cv2.FaceRecognizerSF.create(file, "")))
    return cac_mang


def doc_nguoi_quen(can_mat):
    """Cắt mặt 5 người từ gói LFW. Trả về ảnh đăng ký và ảnh thử, mỗi ảnh kèm số của người đó."""
    if not FILE_LFW.exists():
        sys.exit(f"Không thấy bộ LFW: {FILE_LFW}")
    bo_tim_mat = tao_bo_tim_mat()
    dang_ky, thu = [], []   # tạo hai danh sách rỗng
    # "with" tự đóng file khi làm xong.
    with tarfile.open(FILE_LFW) as goi:
        for muc in goi.getmembers():   # lần lượt từng mục trong gói nén
            # Đường dẫn có dạng lfw/Ten_Nguoi/Ten_Nguoi_0001.jpg, tách ở dấu / rồi lấy tên người.
            if not muc.name.endswith(".jpg") or muc.name.split("/")[1] not in NGUOI_QUEN:
                continue               # không phải ảnh của 5 người thì bỏ qua
            # Đọc ảnh thẳng từ gói nén, không cần giải nén ra ổ cứng.
            du_lieu = np.frombuffer(goi.extractfile(muc).read(), np.uint8)
            anh = cv2.imdecode(du_lieu, cv2.IMREAD_COLOR)
            cac_mat = tim_mat(bo_tim_mat, anh)
            if len(cac_mat) == 0:      # không thấy mặt thì không thử được
                continue
            # Lấy mặt to nhất, xoay thẳng và cắt thành ảnh 112 x 112.
            mat = can_mat.alignCrop(anh, max(cac_mat, key=dien_tich))
            so_nguoi = NGUOI_QUEN.index(muc.name.split("/")[1])   # index: tìm vị trí trong danh sách
            so_anh = int(muc.name[-8:-4])                         # 4 chữ số đứng trước ".jpg"
            noi = dang_ky if so_anh <= SO_ANH_DANG_KY else thu    # chọn danh sách để cất
            noi.append((so_nguoi, mat))
    # {...} là tập hợp số của những người có ảnh. Phải đủ 5 người ở cả hai phần.
    if any(len({so for so, _ in phan}) < len(NGUOI_QUEN) for phan in (dang_ky, thu)):
        sys.exit(f"Bộ LFW thiếu ảnh của 5 người quen: {FILE_LFW}")
    return dang_ky, thu


def doc_nguoi_la():
    """Đọc ảnh đầu tiên của mỗi người lạ."""
    # glob("*/") là mọi thư mục con, mỗi người một thư mục. Chưa có thư mục thì ra danh sách rỗng.
    cac_nguoi = sorted(THU_MUC_LA.glob("*/"))
    if len(cac_nguoi) < 300:
        sys.exit(f"Cần 300 người lạ trong {THU_MUC_LA}, chỉ thấy {len(cac_nguoi)}. "
                 "Hãy chạy python\\cat_mat_lfw.py trước.")
    # sorted(...)[0] là ảnh đứng đầu khi xếp theo tên.
    return [cv2.imread(str(sorted(nguoi.glob("*.jpg"))[0])) for nguoi in cac_nguoi]


def dai_bang_1(bang):
    """Đưa mỗi dòng của bảng về độ dài 1. Nhờ vậy chỉ cần nhân hai dãy số là ra điểm giống."""
    return bang / np.linalg.norm(bang, axis=1, keepdims=True)   # axis=1: tính theo từng dòng


def tinh_day_so(mang, cac_mat):
    """Đổi các ảnh mặt thành hai bảng, mỗi ảnh một dòng: bảng thường và bảng cộng thêm ảnh lật."""
    # .copy() là chép ra chỗ riêng, để lần gọi sau không ghi đè lên kết quả này.
    thuong = np.array([mang.feature(mat)[0].copy() for mat in cac_mat])
    # flip(mat, 1): lật trái sang phải, như soi gương.
    lat = np.array([mang.feature(cv2.flip(mat, 1))[0].copy() for mat in cac_mat])
    return dai_bang_1(thuong), dai_bang_1(thuong + lat)


def chon_nguong(diem_la):
    """Ngưỡng thấp nhất mà số người lạ bị gọi nhầm không quá NHAM_CHO_PHEP."""
    # Xếp điểm từ thấp tới cao. [-1] là cao nhất, [-2] là cao thứ hai.
    # Cho nhầm 1 người thì ngưỡng phải nằm ngay trên điểm cao thứ hai.
    cao_nhi = np.sort(diem_la)[-1 - NHAM_CHO_PHEP]
    nguong = np.nextafter(cao_nhi, np.float32(2))   # số lớn hơn liền kề mà máy ghi được
    # assert: điều này phải đúng, nếu sai thì dừng ngay.
    assert (diem_la >= nguong).sum() <= NHAM_CHO_PHEP
    return nguong


def in_dong(ten, cach, kieu, nguong, diem_thu, dung_la_ai, la_a, la_b):
    """Chấm một ngưỡng rồi in một dòng của bảng."""
    duoc_goi = diem_thu.max(axis=1) >= nguong              # ảnh nào đủ điểm để gọi tên
    dung_nguoi = diem_thu.argmax(axis=1) == dung_la_ai     # argmax: người giống nhất là ai
    # & là "và", ~ là "không". sum() đếm số chỗ đúng.
    dung = (duoc_goi & dung_nguoi).sum()
    sai = (duoc_goi & ~dung_nguoi).sum()
    nham_a, nham_b = (la_a >= nguong).sum(), (la_b >= nguong).sum()
    # :<16 là chừa chỗ 16 chữ, canh trái. :>8 là canh phải. .3f là 3 số lẻ.
    print(f"{ten:<16} {cach:<9} {kieu:<8} {nguong:>6.3f} {f'{dung}/{len(dung_la_ai)}':>9} {sai:>8} "
          f"{f'{nham_a}/{len(la_a)}':>9} {f'{nham_b}/{len(la_b)}':>9}")


def thu_mang(ten, mang, dang_ky, thu, nguoi_la):
    """Thử một mạng theo cả hai cách (thường, thêm ảnh lật) và hai ngưỡng."""
    so_dang_ky = np.array([so for so, _ in dang_ky])   # mỗi ảnh đăng ký là của người số mấy
    dung_la_ai = np.array([so for so, _ in thu])       # đáp án của các ảnh thử
    bang_dang_ky = tinh_day_so(mang, [mat for _, mat in dang_ky])
    bang_thu = tinh_day_so(mang, [mat for _, mat in thu])
    bang_la = tinh_day_so(mang, nguoi_la)

    # zip: lấy song song, lượt đầu là các bảng thường, lượt sau là các bảng thêm ảnh lật.
    for cach, dk, t, la in zip(("thường", "thêm lật"), bang_dang_ky, bang_thu, bang_la):
        # Gộp các ảnh đăng ký của mỗi người thành một dãy trung bình, được bảng 5 dòng.
        mau = dai_bang_1(np.array([trung_binh(dk[so_dang_ky == so]) for so in range(len(NGUOI_QUEN))]))
        # @ là nhân bảng: ra điểm giống của mọi ảnh với cả 5 người. .T là xoay dòng thành cột.
        diem_thu = t @ mau.T
        diem_la = (la @ mau.T).max(axis=1)        # người lạ: chỉ cần điểm cao nhất
        la_a, la_b = diem_la[::2], diem_la[1::2]  # người thứ 0, 2, 4... và người thứ 1, 3, 5...
        in_dong(ten, cach, "cố định", NGUONG_CO_DINH, diem_thu, dung_la_ai, la_a, la_b)
        in_dong(ten, cach, "tự chọn", chon_nguong(la_a), diem_thu, dung_la_ai, la_a, la_b)


def main():
    """Đọc mạng và ảnh, rồi in bảng kết quả."""
    cac_mang = doc_cac_mang(sys.argv[1:])   # [1:] bỏ phần đầu, vì đó là tên của chính file này
    nguoi_la = doc_nguoi_la()
    print("Đang đọc ảnh và thử, đợi khoảng một phút...")
    dang_ky, thu = doc_nguoi_quen(cac_mang[0][1])   # mọi mạng dùng chung ảnh do SFace cắt
    print(f"{len(dang_ky)} ảnh đăng ký, {len(thu)} ảnh thử, {len(nguoi_la)} người lạ\n")

    print(f"{'Mạng':<16} {'Cách':<9} {'Ngưỡng':<15} {'Đúng tên':>9} {'Sai tên':>8} {'Nhầm A':>9} {'Nhầm B':>9}")
    for ten, mang in cac_mang:
        thu_mang(ten, mang, dang_ky, thu, nguoi_la)

    print("\nNhầm A, Nhầm B: số người lạ bị gọi thành người quen, ở nhóm A và nhóm B.")
    print("Ngưỡng tự chọn lấy từ nhóm A, nên khi so các mạng hãy nhìn cột Đúng tên và Nhầm B.")
    print("Thêm lật: cộng dãy số của ảnh và của ảnh soi gương, chạy lâu gấp đôi.")


if __name__ == "__main__":
    main()
