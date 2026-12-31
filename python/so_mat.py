# VIỆC 2: so xem hai khuôn mặt có phải cùng một người không.
#
# Các bước: tìm mặt -> xoay thẳng -> đổi thành 128 con số -> so hai dãy số.
# Chương trình đọc các ảnh trong data/anh-thu, không dùng webcam.

import sys                 # dùng để dừng chương trình và báo lỗi

import cv2                 # OpenCV, thư viện xử lý ảnh
import numpy as np         # numpy: tính toán trên cả dãy số một lần. "as np" là gọi tắt

# Mượn lại những thứ đã viết ở việc 1 (file tim_mat.py nằm cùng thư mục).
from tim_mat import THU_MUC_DU_AN, tao_bo_tim_mat, tim_mat


FILE_SFACE = THU_MUC_DU_AN / "models" / "face_recognition_sface_2021dec.onnx"
THU_MUC_ANH = THU_MUC_DU_AN / "data" / "anh-thu"

# Danh sách ảnh đem ra so. Muốn thử ảnh khác: chép vào data/anh-thu rồi thêm tên.
# Tên giống nhau (collins_1, collins_2) là hai ảnh của cùng một người.
CAC_ANH = [
    "collins_1.jpg", "collins_2.jpg",
    "jemison_1.jpg", "jemison_2.jpg",
    "ride_1.jpg", "ride_2.jpg",
]

# Điểm giống từ mức này trở lên thì coi là cùng người.
# 0.363 là số OpenCV gợi ý cho SFace, sau này chỉnh lại bằng ảnh thật.
NGUONG = 0.363


def tao_bo_doi_so():
    """Đọc file model SFace và trả về bộ đổi mặt thành dãy số."""
    if not FILE_SFACE.exists():
        sys.exit(f"Không thấy file model: {FILE_SFACE}")
    # "" là file cấu hình, SFace không cần nên để trống.
    return cv2.FaceRecognizerSF.create(str(FILE_SFACE), "")


def dien_tich(mat):
    """Diện tích khung mặt = bề ngang x chiều cao (số thứ 2 và 3 trong 15 số)."""
    return mat[2] * mat[3]


def mat_thanh_day_so(bo_doi_so, anh, mat):
    """Đầu vào: ảnh và một mặt YuNet đã tìm. Đầu ra: dãy 128 con số."""
    # Xoay cho hai mắt nằm ngang, cắt lấy khuôn mặt, đưa về ảnh 112 x 112.
    # Nhờ vậy nghiêng đầu hay đứng xa gần thì mặt vẫn nằm cùng một chỗ.
    mat_thang = bo_doi_so.alignCrop(anh, mat)

    # SFace trả về bảng 1 dòng 128 cột. [0] là lấy dòng đầu tiên ra.
    return bo_doi_so.feature(mat_thang)[0]


def do_giong(a, b):
    """So hai dãy số. Càng gần 1 càng giống, gần 0 là không liên quan."""
    # Hãy tưởng tượng mỗi dãy số là một mũi tên. Hàm này đo hai mũi tên
    # có chỉ cùng một hướng không (tên toán học: độ giống cosine).
    # np.dot: nhân từng cặp số rồi cộng hết lại.
    # np.linalg.norm: độ dài mũi tên. Chia đi để chỉ còn so về hướng.
    return np.dot(a, b) / (np.linalg.norm(a) * np.linalg.norm(b))


def doc_anh_thanh_day_so(bo_tim_mat, bo_doi_so, ten_anh):
    """Làm trọn các bước cho một file ảnh: đọc, tìm mặt, đổi thành dãy số."""
    anh = cv2.imread(str(THU_MUC_ANH / ten_anh))
    if anh is None:  # OpenCV trả về None khi không đọc được ảnh
        sys.exit(f"Không đọc được ảnh: {THU_MUC_ANH / ten_anh}")

    cac_mat = tim_mat(bo_tim_mat, anh)
    if len(cac_mat) == 0:  # len là đếm số phần tử
        sys.exit(f"Không tìm thấy mặt trong ảnh: {ten_anh}")

    # Ảnh có nhiều mặt thì lấy mặt to nhất.
    # key=dien_tich nghĩa là so các mặt với nhau theo diện tích.
    mat_to_nhat = max(cac_mat, key=dien_tich)
    return mat_thanh_day_so(bo_doi_so, anh, mat_to_nhat)


def main():
    """Đổi mọi ảnh thành dãy số, rồi so từng cặp ảnh với nhau."""
    bo_tim_mat = tao_bo_tim_mat()
    bo_doi_so = tao_bo_doi_so()

    # {} là từ điển: cất dãy số theo tên ảnh, sau này gọi tên là lấy ra được.
    day_so = {}
    for ten in CAC_ANH:
        day_so[ten] = doc_anh_thanh_day_so(bo_tim_mat, bo_doi_so, ten)

    # In thử 5 số đầu của một ảnh để thấy "khuôn mặt" trong máy trông ra sao.
    print("5 trong 128 số của", CAC_ANH[0], ":", day_so[CAC_ANH[0]][:5])
    print()

    # Hai vòng lặp lồng nhau để ghép cặp. enumerate cho biết thêm số thứ tự i.
    # CAC_ANH[i + 1:] là các ảnh đứng sau ảnh i, nhờ vậy mỗi cặp chỉ so một lần.
    for i, ten_a in enumerate(CAC_ANH):
        for ten_b in CAC_ANH[i + 1:]:
            diem = do_giong(day_so[ten_a], day_so[ten_b])
            ket_luan = "CÙNG NGƯỜI" if diem >= NGUONG else "khác người"
            # :<14 là chừa chỗ rộng 14 chữ cho các cột thẳng hàng.
            print(f"{ten_a:<14} {ten_b:<14} {diem:6.3f}  {ket_luan}")


if __name__ == "__main__":
    main()
