# VIỆC 10: theo dõi từng điểm trôi đi đâu qua nhiều hình, bằng cách KLT.
#
# Việc 7 tìm điểm MỚI ở mỗi hình rồi ghép với hình trước. Cách đó hay bị đứt: điểm nào hình sau
# không tìm lại được là mất dấu. KLT làm khác: giữ nguyên điểm cũ, rồi dò xem nó trôi đi đâu.
# Nhờ vậy một điểm được theo dõi qua nhiều hình hơn, đúng thứ mà phần tính vị trí sau này cần.
#
# Cách dò một điểm:
#   1. Cắt một ô ảnh nhỏ 21 x 21 quanh điểm ở hình trước, gọi là ô mẫu.
#   2. Cắt một ô cùng cỡ ở hình này, so sáng tối với ô mẫu.
#      Trước khi so thì bù độ sáng, vì camera tự chỉnh sáng khoảng 3 hình một lần.
#   3. Dựa vào chỗ lệch và độ dốc sáng tối, tính ra phải dời ô đi bao nhiêu. Dời rồi so lại,
#      tới khi gần như không phải dời nữa.
# Điểm trôi xa thì ô nhỏ không với tới, nên dò trên hình thu nhỏ trước, rồi dò kỹ dần trên hình lớn.
#
# Trên hình: chấm xanh là điểm đã theo dõi được từ 11 hình, chấm vàng là điểm mới hơn.
# Cái đuôi là đường điểm đó vừa đi qua. Chưa tính vị trí camera.
# Chạy:  .venv\Scripts\python.exe python\theo_doi.py
# Muốn thoát: bấm vào cửa sổ hình rồi nhấn phím q.

import time   # đo thời gian

import cv2          # OpenCV, ở đây chỉ dùng để tìm điểm và vẽ. Phần theo dõi là tự viết
import numpy as np  # tính toán trên cả bảng số cùng lúc
from numpy.lib.stride_tricks import sliding_window_view   # để cắt nhiều ô ảnh cùng lúc

from loai_sai import loai_sai                    # dùng lại việc 8
from tim_diem import SO_COT, SO_HANG, chay_video, tao_bo_tim_diem   # dùng lại việc 6
from tim_mat import XANH_LA


O = 21              # ô mẫu rộng 21 x 21 điểm ảnh
LE = O // 2 + 2     # viền thêm quanh hình, để ô của điểm sát mép không bị thò ra ngoài
SO_TANG = 4         # hình gốc và 3 hình thu nhỏ: 1/2, 1/4, 1/8
SO_LAN_DOI = 30     # mỗi tầng dời ô nhiều nhất 30 lần
DU_NHO = 0.01       # dời ít hơn 0,01 điểm ảnh thì coi như đã tới nơi
DO_RO = 0.1         # ô trơn quá thì không dò được. Mức này bằng mức của OpenCV
LECH_VE = 1.0       # dò tới rồi dò ngược về, lệch chỗ cũ quá 1 điểm ảnh thì bỏ

MOI_O_KLT = 5       # ô nào của lưới 8 x 5 có ít hơn 5 điểm thì tìm thêm
SO_DIEM_KLT = 200   # cả hình theo dõi nhiều nhất 200 điểm
CACH_NHAU = 15      # hai điểm phải cách nhau ít nhất 15 điểm ảnh, gần quá thì phí công
SO_HINH_NHO = 11    # nhớ vị trí của mỗi điểm ở 11 hình gần nhất
VANG = (0, 255, 255)   # OpenCV xếp màu theo thứ tự xanh dương, xanh lá, đỏ


def thu_nho(hinh):
    """Làm mờ rồi bỏ bớt một nửa số hàng và số cột. Chỉ dùng số nguyên."""
    h = np.pad(hinh.astype(np.int32), 2, mode="reflect")   # thêm viền 2 điểm, soi gương từ trong ra
    # Trộn 5 hàng liền nhau theo tỉ lệ 1-4-6-4-1. h[:-4:2] là lấy cách một hàng, bắt đầu từ hàng 0.
    h = h[:-4:2] + 4 * h[1:-3:2] + 6 * h[2:-2:2] + 4 * h[3:-1:2] + h[4::2]
    # Rồi trộn 5 cột y như vậy. Dấu : đứng đầu nghĩa là lấy mọi hàng.
    h = h[:, :-4:2] + 4 * h[:, 1:-3:2] + 6 * h[:, 2:-2:2] + 4 * h[:, 3:-1:2] + h[:, 4::2]
    # Tổng tỉ lệ là 16 x 16 = 256. Dịch phải 8 bit là chia 256, cộng 128 trước để làm tròn.
    return ((h + 128) >> 8).astype(np.uint8)


def tao_cac_tang(hinh):
    """Trả về danh sách hình từ to tới nhỏ, hình nào cũng đã thêm viền."""
    cac_tang = []
    for _ in range(SO_TANG):
        cac_tang.append(np.pad(hinh, LE, mode="reflect"))
        hinh = thu_nho(hinh)
    return cac_tang


def cat_o(hinh, diem, canh):
    """Cắt N ô vuông, mỗi ô canh x canh, tâm nằm đúng ở N điểm. Đầu ra: bảng N x canh x canh.

    Vị trí điểm là số lẻ (ví dụ 10,3), nên mỗi giá trị phải trộn từ 4 điểm ảnh xung quanh nó.
    """
    cao, rong = hinh.shape
    # Góc trên bên trái của ô. clip giữ cho ô luôn nằm trong hình, kể cả khi điểm đã chạy ra ngoài.
    goc = np.clip(diem + LE - canh // 2, 0, [rong - canh - 1.001, cao - canh - 1.001])
    nguyen = goc.astype(int)                        # phần nguyên, ví dụ 10
    le = (goc - nguyen).astype(np.float32)          # phần lẻ, ví dụ 0,3
    le_x, le_y = le[:, 0, None, None], le[:, 1, None, None]   # None: thêm chiều để nhân với cả ô

    # sliding_window_view coi hình như một bảng gồm mọi ô có thể cắt, rồi mình chỉ lấy N ô cần.
    o = sliding_window_view(hinh, (canh + 1, canh + 1))[nguyen[:, 1], nguyen[:, 0]].astype(np.float32)
    tren = o[:, :-1, :-1] * (1 - le_x) + o[:, :-1, 1:] * le_x    # trộn trái với phải, hàng trên
    duoi = o[:, 1:, :-1] * (1 - le_x) + o[:, 1:, 1:] * le_x      # trộn trái với phải, hàng dưới
    return tren * (1 - le_y) + duoi * le_y                       # rồi trộn trên với dưới


def bo_sang(o):
    """Trừ độ sáng trung bình của từng ô. Trả về ô đã trừ, và độ tương phản của nó.

    Camera tự chỉnh sáng nên hình sau có thể sáng hẳn lên. Không bù thì tưởng nhầm là điểm đã trôi.
    """
    o = o - o.mean(axis=(1, 2), keepdims=True)    # keepdims: giữ nguyên số chiều để trừ được
    # std là độ tương phản: sáng tối chênh nhau nhiều hay ít. Ít nhất là 1 để không chia cho 0.
    return o, np.maximum(o.std(axis=(1, 2), keepdims=True), 1)


def do_mot_tang(truoc, nay, diem, doan):
    """Dò trên một cỡ hình. diem: vị trí ở hình trước. doan: vị trí đoán ở hình này, sẽ được chỉnh lại.

    Trả về vị trí mới, và True/False cho biết ô đó có đủ rõ để dò không.
    """
    # Cắt ô rộng hơn 1 điểm mỗi bên, để tính được độ dốc ở cả mép ô.
    o = cat_o(truoc, diem, O + 2)
    # Độ dốc ngang: bên phải trừ bên trái, hàng giữa tính nặng hơn (3-10-3). Chia 32 cho đúng cỡ.
    ngang = o[:, :, 2:] - o[:, :, :-2]
    doc_x = (3 * ngang[:, :-2] + 10 * ngang[:, 1:-1] + 3 * ngang[:, 2:]) / 32
    doc = o[:, 2:] - o[:, :-2]      # độ dốc dọc: hàng dưới trừ hàng trên
    doc_y = (3 * doc[:, :, :-2] + 10 * doc[:, :, 1:-1] + 3 * doc[:, :, 2:]) / 32
    mau, tuong_phan = bo_sang(o[:, 1:-1, 1:-1])     # ô mẫu 21 x 21, bỏ phần rộng thêm

    # Ba tổng này cho biết ô có hoa văn theo hướng nào.
    xx, xy, yy = [(p * q).sum(axis=(1, 2)) for p, q in ((doc_x, doc_x), (doc_x, doc_y), (doc_y, doc_y))]
    # Độ rõ theo hướng kém nhất. Một cạnh thẳng chỉ rõ một hướng, trượt dọc theo cạnh thì không biết.
    ro = (xx + yy - np.sqrt((xx - yy) ** 2 + 4 * xy ** 2)) / 2 / O ** 2 > DO_RO
    chia = np.where(ro, xx * yy - xy ** 2, 1)   # ô không rõ thì chia cho 1, tránh chia cho 0

    doan = doan.copy()                # chép ra bản riêng, để không sửa nhầm bảng của nơi gọi
    con = np.flatnonzero(ro)          # số thứ tự những điểm còn phải dời tiếp
    for _ in range(SO_LAN_DOI):
        if len(con) == 0:
            break
        o_nay, tp_nay = bo_sang(cat_o(nay, doan[con], O))
        lech = mau[con] - o_nay * tuong_phan[con] / tp_nay   # cho tương phản bằng nhau rồi mới trừ
        tx = (lech * doc_x[con]).sum(axis=(1, 2))
        ty = (lech * doc_y[con]).sum(axis=(1, 2))
        # Giải 2 phương trình 2 ẩn để ra phải dời ngang và dời dọc bao nhiêu.
        doi = np.column_stack([yy[con] * tx - xy[con] * ty, xx[con] * ty - xy[con] * tx]) / chia[con, None]
        doan[con] += doi
        con = con[(doi ** 2).sum(axis=1) > DU_NHO ** 2]   # điểm nào gần như đứng yên thì thôi
    return doan, ro


def theo_doi(cac_tang_truoc, cac_tang_nay, diem):
    """Đầu vào: các tầng của hai hình, N điểm ở hình trước. Đầu ra: N vị trí mới, N giá trị dò được hay không."""
    doan = diem / 2 ** SO_TANG       # lúc đầu đoán là điểm đứng yên. ** là lũy thừa
    for tang in reversed(range(SO_TANG)):      # reversed: đi từ hình nhỏ nhất tới hình gốc
        # Sang hình to gấp đôi thì vị trí cũng nhân đôi.
        doan, ro = do_mot_tang(cac_tang_truoc[tang], cac_tang_nay[tang], diem / 2 ** tang, doan * 2)
    cao, rong = np.array(cac_tang_nay[0].shape) - 2 * LE     # cỡ hình thật, không tính viền
    trong_hinh = ((doan >= 0) & (doan <= [rong - 1, cao - 1])).all(axis=1)   # all: đúng cả x lẫn y
    return doan, ro & trong_hinh


def theo_doi_chac(cac_tang_truoc, cac_tang_nay, diem):
    """Như theo_doi, nhưng bỏ thêm những điểm đáng ngờ. Cũng trả về vị trí mới và N giá trị giữ/bỏ."""
    moi, giu = theo_doi(cac_tang_truoc, cac_tang_nay, diem)
    # Dò ngược từ hình này về hình trước. Đúng thì phải về lại chỗ cũ.
    ve, duoc = theo_doi(cac_tang_nay, cac_tang_truoc, moi)
    giu &= duoc & (np.linalg.norm(ve - diem, axis=1) < LECH_VE)   # norm: khoảng cách giữa hai điểm
    con = np.flatnonzero(giu)
    giu[con] = loai_sai(diem[con], moi[con])      # bỏ điểm trôi không đúng quy luật chung (việc 8)
    return moi, giu


def them_diem(bo_tim_diem, hinh, diem):
    """Tìm điểm mới cho những ô của lưới đang thiếu điểm. Trả về bảng M x 2, chỉ gồm điểm mới."""
    cao, rong = hinh.shape
    dem = np.zeros((SO_HANG, SO_COT), dtype=int)     # mỗi ô đang có mấy điểm
    np.add.at(dem, ((diem[:, 1] * SO_HANG / cao).astype(int), (diem[:, 0] * SO_COT / rong).astype(int)), 1)

    # cam đánh dấu những chỗ không được lấy điểm nữa: quanh mỗi điểm đã có.
    cam = np.zeros(hinh.shape, dtype=np.uint8)
    for x, y in diem:
        cv2.circle(cam, (round(x), round(y)), CACH_NHAU, 1, -1)   # -1 là tô kín hình tròn

    them = []
    # Xếp từ điểm rõ nhất tới mờ nhất, rồi lần lượt xét.
    for d in sorted(bo_tim_diem.detect(hinh, None), key=lambda d: d.response, reverse=True):
        x, y = d.pt
        o = int(y * SO_HANG / cao), int(x * SO_COT / rong)
        if dem[o] < MOI_O_KLT and not cam[int(y), int(x)]:
            dem[o] += 1
            cv2.circle(cam, (round(x), round(y)), CACH_NHAU, 1, -1)
            them.append((x, y))
    # Điểm trôi có thể dồn vào vài ô, nên vẫn phải chặn tổng số điểm.
    con_cho = max(0, SO_DIEM_KLT - len(diem))
    return np.array(them[:con_cho], dtype=float).reshape(-1, 2)   # reshape để bảng rỗng vẫn có đúng 2 cột


def main():
    bo_tim_diem = tao_bo_tim_diem()
    cac_tang_truoc = None
    # Mỗi điểm một hàng, ghi vị trí ở 11 hình gần nhất, cột cuối là hình mới nhất.
    # nan nghĩa là "không có số": lúc đó điểm này chưa được theo dõi.
    vet = np.empty((0, SO_HINH_NHO, 2))

    def xu_ly(hinh):
        nonlocal cac_tang_truoc, vet
        bat_dau = time.perf_counter()
        cac_tang_nay = tao_cac_tang(hinh)
        if len(vet):
            moi, giu = theo_doi_chac(cac_tang_truoc, cac_tang_nay, vet[:, -1])
            # Bỏ cột cũ nhất, thêm vị trí mới vào cuối, chỉ giữ điểm còn theo dõi được.
            vet = np.concatenate([vet[:, 1:], moi[:, None]], axis=1)[giu]
        them = them_diem(bo_tim_diem, hinh, vet[:, -1])
        vet_moi = np.full((len(them), SO_HINH_NHO, 2), np.nan)
        vet_moi[:, -1] = them
        vet = np.concatenate([vet, vet_moi])
        cac_tang_truoc = cac_tang_nay
        ms = (time.perf_counter() - bat_dau) * 1000

        lau = ~np.isnan(vet[:, 0, 0])    # cột cũ nhất đã có số, tức là sống đủ 11 hình
        hinh_mau = cv2.cvtColor(hinh, cv2.COLOR_GRAY2BGR)
        for v, da_lau in zip(vet, lau):
            mau = XANH_LA if da_lau else VANG
            duong = np.rint(v[~np.isnan(v[:, 0])]).astype(np.int32)   # rint là làm tròn
            cv2.polylines(hinh_mau, [duong], False, mau, 1)           # False: không nối điểm cuối về đầu
            cv2.circle(hinh_mau, tuple(map(int, duong[-1])), 3, mau, 1)
        return hinh_mau, f"{len(vet)} diem, {lau.sum()} diem da theo tu 11 hinh", ms

    chay_video("Theo doi diem KLT - nhan q de thoat", xu_ly)


if __name__ == "__main__":
    main()
