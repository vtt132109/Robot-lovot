# VIỆC 5: tự nhớ người mới qua webcam.
#
#   python python\tu_nho.py             mở webcam. Phím n: nhớ người trước mặt, q: thoát
#   python python\tu_nho.py xoa Ten     quên người tên Ten
#
# Phím n đóng vai "chạm vào robot". Máy đợi lúc nhìn rõ mặt mới lấy mẫu, đủ mẫu thì hỏi tên.
# Tên gõ thẳng trên cửa sổ hình, không dấu. Nhớ tắt Unikey khi gõ.
# Chỉ lưu dãy số trong data/, không lưu ảnh khuôn mặt và không gửi đi đâu.

import sys
import time                # time: xem đồng hồ, để hai mẫu liền nhau cách nhau một chút

import cv2
import numpy as np

from nhan_dien import FILE_DA_NHO, doc_file, tao_ham_nhan_dien, ve_ten
from so_mat import NGUONG, do_giong, mat_thanh_day_so, tao_bo_doi_so
from tim_mat import chay_webcam


SO_MAU = 5             # mỗi lần nhớ lấy 5 mẫu, mỗi mẫu là một dãy 128 con số
CACH_NHAU = 0.5        # hai mẫu cách nhau ít nhất 0,5 giây, để góc mặt khác nhau một chút
VANG = (0, 255, 255)   # màu vàng, theo thứ tự (xanh dương, xanh lá, đỏ)

# Thế nào là "nhìn rõ mặt". Máy cứ nhắc hoài dù mặt đã rõ thì nới các số này ra.
RONG_TOI_THIEU = 80    # mặt rộng ít nhất 80 điểm ảnh
NET_TOI_THIEU = 40     # đo trên ảnh công khai: ảnh nét thường trên 95, ảnh nhòe nặng dưới 19
SANG_TU, SANG_DEN = 50, 200  # độ sáng trung bình, 0 là đen và 255 là trắng
LECH_TOI_DA = 0.25     # mũi lệch khỏi chính giữa hai mắt tối đa 1/4 khoảng cách hai mắt


def xem_ro_mat(bo_doi_so, anh, mat):
    """Mặt đủ rõ thì trả về "" (chuỗi rỗng), chưa rõ thì trả về lời nhắc."""
    # Trong 15 số của một mặt: số 4 tới 7 là hai mắt, số 8 là vị trí ngang của mũi.
    giua_hai_mat = (mat[4] + mat[6]) / 2
    hai_mat_cach = max(abs(mat[6] - mat[4]), 1)  # ít nhất là 1 để không bị chia cho 0
    if mat[2] < RONG_TOI_THIEU:
        return "lai gan hon"
    # abs: bỏ dấu âm. Quay mặt sang bên thì mũi lệch hẳn về một phía.
    if abs(mat[8] - giua_hai_mat) / hai_mat_cach > LECH_TOI_DA:
        return "nhin thang vao camera"

    # Đổi khuôn mặt sang ảnh xám rồi đo độ sáng và độ nét.
    xam = cv2.cvtColor(bo_doi_so.alignCrop(anh, mat), cv2.COLOR_BGR2GRAY)
    if not SANG_TU <= xam.mean() <= SANG_DEN:
        return "chinh lai anh sang"
    # Laplacian làm nổi các đường viền. Ảnh nhòe ít đường viền nên con số này nhỏ.
    net = cv2.Laplacian(xam, cv2.CV_64F).var()
    if net < NET_TOI_THIEU:
        return f"giu yen, hinh dang nhoe ({net:.0f}/{NET_TOI_THIEU})"
    return ""


def them_nguoi(ten, cac_mau):
    """Ghi thêm các mẫu của một người vào file, giữ nguyên những người đã có."""
    cac_ten, cac_day = doc_file(FILE_DA_NHO)
    # [ten] * 5 là danh sách lặp lại tên 5 lần: mỗi dãy số đi kèm một tên.
    np.savez(FILE_DA_NHO, ten=cac_ten + [ten] * len(cac_mau), day_so=cac_day + cac_mau)


def xoa_nguoi(ten):
    """Quên một người: ghi lại file mà không có các dãy số của người đó."""
    cac_ten, cac_day = doc_file(FILE_DA_NHO)
    if ten not in cac_ten:
        sys.exit(f"Chưa nhớ ai tên {ten}. Đang nhớ: {', '.join(sorted(set(cac_ten))) or 'chưa có ai'}")
    # zip ghép từng tên với dãy số của nó. != nghĩa là "khác".
    con_lai = [(t, d) for t, d in zip(cac_ten, cac_day) if t != ten]
    np.savez(FILE_DA_NHO, ten=[t for t, _ in con_lai], day_so=[d for _, d in con_lai])
    print(f"Đã quên {ten}.")


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "xoa":
        xoa_nguoi(sys.argv[2])
        return
    if len(sys.argv) > 1:
        sys.exit("Cách dùng: python python\\tu_nho.py   hoặc   python python\\tu_nho.py xoa Ten")

    bo_doi_so = tao_bo_doi_so()

    # Những thứ cần giữ lại từ hình này sang hình sau.
    # cac_mau là None: không nhớ ai. Là danh sách: đang lấy mẫu, đủ mẫu thì đang gõ tên.
    nho = {"nhan_dien": tao_ham_nhan_dien(), "cac_mau": None, "luc_truoc": 0.0, "ten": ""}

    def lay_mau(anh, mat):
        """Thử lấy một mẫu từ hình này, trả về dòng chữ để hiện lên."""
        nhac = xem_ro_mat(bo_doi_so, anh, mat)
        if nhac == "" and time.monotonic() - nho["luc_truoc"] >= CACH_NHAU:
            day_so = mat_thanh_day_so(bo_doi_so, anh, mat)
            # Mẫu sau phải giống mẫu đầu, phòng khi người khác chen vào.
            if nho["cac_mau"] and do_giong(day_so, nho["cac_mau"][0]) < NGUONG:
                nhac = "mat khac chen vao"
            else:
                nho["cac_mau"].append(day_so)
                nho["luc_truoc"] = time.monotonic()
        return f"{len(nho['cac_mau'])}/{SO_MAU} {nhac}"

    def xong_ten():
        """Vừa nhấn Enter: có tên thì lưu, để trống thì bỏ."""
        ten = nho["ten"].strip()  # strip: bỏ khoảng trắng thừa ở hai đầu
        if ten:
            them_nguoi(ten, nho["cac_mau"])
            nho["nhan_dien"] = tao_ham_nhan_dien()  # đọc lại danh sách để nhận ra ngay
        print(f"Đã nhớ {ten}." if ten else "Đã bỏ, không lưu gì.")
        nho["cac_mau"] = None

    def xu_ly(anh):
        """Chạy cho từng hình: nhận diện, lấy mẫu nếu đang nhớ, rồi vẽ."""
        ket_qua = nho["nhan_dien"](anh)
        if nho["cac_mau"] is None:
            chu = "n: nho nguoi nay   q: thoat"
        elif len(nho["cac_mau"]) == SO_MAU:
            chu = f"Ten: {nho['ten']}_"
            cv2.putText(anh, "Dong y thi go ten roi Enter. De trong: bo", (10, 60),
                        cv2.FONT_HERSHEY_SIMPLEX, 0.6, VANG, 2)
        else:
            # ket_qua[0][0] là mặt to nhất. Lấy mẫu trước khi vẽ, kẻo nét vẽ dính vào mặt.
            chu = lay_mau(anh, ket_qua[0][0]) if ket_qua else "khong thay mat"
        ve_ten(anh, ket_qua)
        cv2.putText(anh, chu, (10, 30), cv2.FONT_HERSHEY_SIMPLEX, 0.7, VANG, 2)

    def khi_bam_phim(phim):
        """Phím n: bắt đầu nhớ. Đủ mẫu rồi thì mọi phím là để gõ tên."""
        if nho["cac_mau"] is not None and len(nho["cac_mau"]) == SO_MAU:
            if phim == 13:                    # 13 là mã phím Enter
                xong_ten()
            elif phim == 8:                   # 8 là mã phím xóa lùi
                nho["ten"] = nho["ten"][:-1]  # [:-1]: bỏ chữ cuối cùng
            elif 32 <= phim < 127:            # chữ không dấu, số, khoảng trắng
                nho["ten"] += chr(phim)       # chr đổi mã số thành chữ
            return True
        if phim == ord("n"):
            # Đang lấy mẫu mà bấm n lần nữa thì hủy.
            nho["cac_mau"] = [] if nho["cac_mau"] is None else None
            nho["ten"] = ""
        return False

    chay_webcam("Tu nho - n: nho, q: thoat", xu_ly, khi_bam_phim)


if __name__ == "__main__":
    main()
