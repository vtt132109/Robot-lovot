# VIỆC 3: đăng ký người quen. Mỗi người có nhiều ảnh, gộp lại thành MỘT dãy số.
#
# Cách xếp ảnh: mỗi người một thư mục, tên thư mục là tên người (viết không dấu).
#   data/nguoi-than/Andre_Agassi/anh1.jpg
#   data/nguoi-than/Andre_Agassi/anh2.jpg
# Thêm, bớt người hoặc ảnh thì chạy lại file này.

import sys                 # dùng để dừng chương trình và báo lỗi

import numpy as np         # numpy: tính toán trên cả dãy số một lần

# Mượn lại những thứ đã viết ở việc 1 và việc 2.
from so_mat import do_giong, doc_anh_thanh_day_so, tao_bo_doi_so
from tim_mat import THU_MUC_DU_AN, tao_bo_tim_mat


THU_MUC_NGUOI_THAN = THU_MUC_DU_AN / "data" / "nguoi-than"

# Kết quả đăng ký. Đuôi .npz là kiểu file của numpy, cất được nhiều bảng số.
# Nằm trong data/ nên không bị đưa lên GitHub.
FILE_DANG_KY = THU_MUC_DU_AN / "data" / "nguoi-than.npz"


def trung_binh(cac_day_so):
    """Gộp nhiều dãy số của một người thành một dãy trung bình."""
    # Đưa mỗi mũi tên về độ dài 1 trước, để ảnh nào cũng góp phần như nhau.
    # Viết [... for d in ...] là tạo danh sách mới bằng cách làm lần lượt từng cái.
    cung_do_dai = [d / np.linalg.norm(d) for d in cac_day_so]

    # axis=0: cộng theo cột, tức số thứ 1 với số thứ 1, số thứ 2 với số thứ 2...
    return np.mean(cung_do_dai, axis=0)


def main():
    """Đọc ảnh từng người, tính dãy trung bình rồi lưu lại."""
    if not THU_MUC_NGUOI_THAN.exists():
        sys.exit(f"Chưa có thư mục ảnh: {THU_MUC_NGUOI_THAN}")

    bo_tim_mat = tao_bo_tim_mat()
    bo_doi_so = tao_bo_doi_so()

    ten_nguoi = []    # danh sách tên
    day_so_nguoi = []  # dãy trung bình, cùng thứ tự với tên

    # iterdir: liệt kê mọi thứ trong thư mục. sorted: xếp theo tên.
    for thu_muc in sorted(THU_MUC_NGUOI_THAN.iterdir()):
        cac_anh = sorted(thu_muc.glob("*.jpg"))  # mọi file có đuôi .jpg
        if not cac_anh:                          # danh sách rỗng thì bỏ qua
            continue

        cac_day_so = [doc_anh_thanh_day_so(bo_tim_mat, bo_doi_so, anh) for anh in cac_anh]
        chung = trung_binh(cac_day_so)

        # Kiểm tra: ảnh nào khác hẳn dãy trung bình thì có thể là ảnh của người khác.
        diem = [do_giong(d, chung) for d in cac_day_so]
        thap_nhat = min(diem)
        ten_anh = cac_anh[diem.index(thap_nhat)].name
        print(f"{thu_muc.name:<20} {len(cac_anh)} ảnh, thấp nhất {thap_nhat:.3f} ({ten_anh})")

        ten_nguoi.append(thu_muc.name)  # append: thêm vào cuối danh sách
        day_so_nguoi.append(chung)

    if not ten_nguoi:
        sys.exit(f"Không có ảnh .jpg nào trong {THU_MUC_NGUOI_THAN}")

    np.savez(FILE_DANG_KY, ten=ten_nguoi, day_so=day_so_nguoi)
    print(f"Đã đăng ký {len(ten_nguoi)} người vào {FILE_DANG_KY.name}")


if __name__ == "__main__":
    main()
