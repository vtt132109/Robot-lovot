# Tách bộ ảnh VFace10K thành mỗi người một thư mục, để train_mat.py đọc được.
#
# Bộ này là ảnh mặt do máy tạo, không phải người thật, đã cắt sẵn 112 x 112.
# Tải file vface10k.lmdb (1,6 GB) ở: https://huggingface.co/datasets/BooBooWu/Vec2Face_plus
# .lmdb là một file duy nhất chứa rất nhiều mục, tra bằng khóa như tra từ điển.
#
# Cần thêm: pip install lmdb msgpack
# Chạy:  python python/tach_vface.py data/vface10k.lmdb data/vface10k

import sys
from pathlib import Path

import lmdb        # đọc file .lmdb
import msgpack     # mở gói dữ liệu bên trong từng mục


def main():
    if len(sys.argv) != 3:        # sys.argv: những gì gõ sau chữ python, kể cả tên file này
        sys.exit("Cách dùng: python python/tach_vface.py <file .lmdb> <thư mục ra>")
    file_lmdb, thu_muc_ra = Path(sys.argv[1]), Path(sys.argv[2])
    if not file_lmdb.is_file():
        sys.exit(f"Không thấy file {file_lmdb}")
    if thu_muc_ra.exists():
        sys.exit(f"{thu_muc_ra} đã có rồi. Đổi tên khác để khỏi lẫn ảnh cũ với ảnh mới.")

    # Chỉ đọc, không khóa file. subdir=False vì đây là một file, không phải thư mục.
    kho = lmdb.open(str(file_lmdb), subdir=False, readonly=True, lock=False, readahead=False)
    with kho.begin() as doc:
        cac_khoa = msgpack.loads(doc.get(b"__keys__"))     # danh sách khóa của mọi ảnh
        so_nguoi = msgpack.loads(doc.get(b"__classnum__"))
        for so in range(so_nguoi):
            (thu_muc_ra / f"{so:06d}").mkdir(parents=True)  # :06d là viết đủ 6 chữ số, 000012

        for i, khoa in enumerate(cac_khoa):
            muc = msgpack.loads(doc.get(khoa))
            anh_jpg, nguoi = muc[0], muc[1]
            # Ghi thẳng phần JPG có sẵn, không nén lại, nên ảnh không bị giảm chất lượng.
            (thu_muc_ra / f"{int(nguoi):06d}" / f"{i:07d}.jpg").write_bytes(anh_jpg)
            if (i + 1) % 100_000 == 0:
                print(f"Đã tách {i + 1}/{len(cac_khoa)} ảnh", flush=True)

    print(f"Xong: {len(cac_khoa)} ảnh, {so_nguoi} người, nằm ở {thu_muc_ra}")


if __name__ == "__main__":
    main()
