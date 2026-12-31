# VIỆC 1: mở webcam, tìm mặt bằng YuNet, vẽ khung quanh mặt.
#
# Dòng bắt đầu bằng dấu # là chú thích: máy bỏ qua, chỉ để người đọc.
# Hình chỉ được xử lý trên máy này, không lưu lại và không gửi đi đâu.
# Muốn thoát: bấm vào cửa sổ hình rồi nhấn phím q.

# "import" là lấy thư viện có sẵn ra dùng.
import sys                 # sys: dùng để dừng chương trình và báo lỗi
from pathlib import Path   # Path: giúp viết đường dẫn tới file cho dễ

import cv2                 # cv2 chính là OpenCV, thư viện xử lý ảnh


# ---- Các giá trị cố định, đặt trên đầu cho dễ sửa ----

# __file__ là đường dẫn của chính file này. .parent là đi ra ngoài một thư mục.
# Ra 2 lần: python/tim_mat.py -> python -> Robot-lovot
THU_MUC_DU_AN = Path(__file__).resolve().parent.parent

# Dấu / ở đây dùng để nối đường dẫn, không phải phép chia.
FILE_MODEL = THU_MUC_DU_AN / "models" / "face_detection_yunet_2026may.onnx"

RONG = 640          # bề ngang ảnh, tính bằng điểm ảnh (pixel)
CAO = 480           # chiều cao ảnh
DIEM_TOI_THIEU = 0.8  # YuNet chắc từ 80% trở lên thì mới tính là mặt

# OpenCV xếp màu theo thứ tự (xanh dương, xanh lá, đỏ), mỗi số từ 0 tới 255.
XANH_LA = (0, 255, 0)


# "def" là tạo một hàm: một nhóm lệnh có tên, gọi tên là chạy.
def tao_bo_tim_mat():
    """Đọc file model YuNet và trả về bộ tìm mặt."""
    # Thiếu file model thì dừng và nói rõ lý do.
    if not FILE_MODEL.exists():
        sys.exit(f"Không thấy file model: {FILE_MODEL}")

    # Thứ tự: file model, file cấu hình (không có nên để ""), cỡ ảnh, điểm tối thiểu.
    return cv2.FaceDetectorYN.create(str(FILE_MODEL), "", (RONG, CAO), DIEM_TOI_THIEU)


def tim_mat(bo_tim_mat, anh):
    """Đầu vào: một ảnh màu. Đầu ra: danh sách các mặt (rỗng nếu không có mặt)."""
    # anh.shape cho biết (chiều cao, bề ngang, số kênh màu).
    # [:2] nghĩa là chỉ lấy 2 số đầu.
    cao, rong = anh.shape[:2]

    # Báo cho YuNet cỡ ảnh thật. Chú ý: ở đây bề ngang viết trước.
    bo_tim_mat.setInputSize((rong, cao))

    # detect trả về 2 thứ. Thứ đầu không cần dùng nên đặt tên là _
    _, cac_mat = bo_tim_mat.detect(anh)

    # Không có mặt nào thì YuNet trả về None (nghĩa là "không có gì").
    # Đổi thành danh sách rỗng [] để vòng lặp phía sau không bị lỗi.
    if cac_mat is None:
        return []
    return cac_mat


def ve_khung(anh, cac_mat):
    """Vẽ khung và điểm số lên ảnh cho từng mặt."""
    # "for ... in ..." là lặp: lấy lần lượt từng mặt trong danh sách.
    for mat in cac_mat:
        # Mỗi mặt là 15 con số:
        #   số 0 tới 3 : x, y của góc trên bên trái, bề ngang, chiều cao khung
        #   số 4 tới 13: vị trí 2 mắt, mũi, 2 khóe miệng (việc 2 sẽ dùng)
        #   số 14      : điểm, càng gần 1 thì càng chắc là mặt
        # YuNet trả số lẻ, còn vẽ thì cần số nguyên, nên dùng int để bỏ phần lẻ.
        x, y, w, h = [int(so) for so in mat[:4]]
        diem = mat[14]

        # Vẽ hình chữ nhật từ góc trên trái tới góc dưới phải, nét dày 2.
        cv2.rectangle(anh, (x, y), (x + w, y + h), XANH_LA, 2)

        # Ghi điểm phía trên khung. :.2f là lấy 2 số sau dấu phẩy.
        # OpenCV không ghi được chữ có dấu nên viết "mat" thay vì "mặt".
        cv2.putText(anh, f"mat {diem:.2f}", (x, y - 8),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.6, XANH_LA, 2)


def chay_webcam(tieu_de, xu_ly, khi_bam_phim=None):
    """Lấy hình từ webcam liên tục, đưa từng tấm cho hàm xu_ly vẽ thêm rồi hiện lên.

    xu_ly là một hàm được đưa vào như đầu vào bình thường: việc 1 đưa hàm vẽ khung,
    việc 4 đưa hàm ghi tên. Nhờ vậy phần webcam chỉ phải viết một lần.
    khi_bam_phim cũng là một hàm, nhận mã phím vừa bấm. Không cần thì bỏ qua (None).
    Hàm đó trả về True nghĩa là đã dùng phím này rồi, kể cả phím q (lúc đang gõ tên).
    """
    # Số 0 là webcam đầu tiên của máy. CAP_DSHOW là cách mở webcam trên Windows.
    webcam = cv2.VideoCapture(0, cv2.CAP_DSHOW)
    webcam.set(cv2.CAP_PROP_FRAME_WIDTH, RONG)
    webcam.set(cv2.CAP_PROP_FRAME_HEIGHT, CAO)

    # "try ... finally": dù bên trong có lỗi thì phần finally vẫn chạy,
    # nhờ vậy webcam luôn được tắt.
    try:
        # "while True" là lặp mãi, tới khi gặp lệnh break.
        while True:
            # Lấy một tấm hình. doc_duoc là True (được) hoặc False (hỏng).
            doc_duoc, anh = webcam.read()
            if not doc_duoc:
                sys.exit("Không lấy được hình từ webcam. Hãy tắt Zalo/Zoom, "
                         "và xem Windows đã cho phép dùng camera chưa.")

            xu_ly(anh)
            cv2.imshow(tieu_de, anh)

            # Chờ 1 phần nghìn giây xem có nhấn phím không.
            # ord("q") là mã số của phím q. break là thoát khỏi vòng lặp.
            phim = cv2.waitKey(1)
            # Không bấm gì thì waitKey trả về -1.
            if khi_bam_phim is not None and phim != -1 and khi_bam_phim(phim):
                continue  # quay lại đầu vòng lặp, lấy hình kế tiếp
            if phim == ord("q"):
                break
    finally:
        webcam.release()         # tắt webcam
        cv2.destroyAllWindows()  # đóng cửa sổ hình


def main():
    """Phần chính của việc 1: tìm mặt trên webcam và vẽ khung."""
    bo_tim_mat = tao_bo_tim_mat()

    # Hàm viết bên trong hàm khác thì dùng được biến của hàm ngoài (bo_tim_mat).
    def xu_ly(anh):
        ve_khung(anh, tim_mat(bo_tim_mat, anh))

    chay_webcam("Tim mat - nhan q de thoat", xu_ly)


# Chỉ chạy main() khi bạn chạy trực tiếp file này.
# Khi file khác import file này để mượn hàm thì main() không tự chạy.
if __name__ == "__main__":
    main()
