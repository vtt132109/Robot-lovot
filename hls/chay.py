# Chạy Vitis HLS cho một khối. Đứng ở thư mục Robot-lovot:
#   .venv\Scripts\python.exe hls\chay.py klt csim                 chỉ chạy thử như chương trình C
#   .venv\Scripts\python.exe hls\chay.py klt csynth cosim         đổi thành mạch rồi giả lập mạch
#   .venv\Scripts\python.exe hls\chay.py klt export noi_mach      nối với ARM, tạo file nạp cho PYNQ-Z1
#   .venv\Scripts\python.exe hls\chay.py klt kv260 csynth impl    tính cho chip của KV260, không tạo file nạp
# Thay klt bằng xam_mo để làm khối đổi xám + làm mờ.
# Báo cáo và file nạp được chép về build/hls/ (của KV260 thì ở build/hls-kv260/).
#
# Vitis HLS bị lỗi khi đường dẫn có dấu ngoặc hay dấu cách ("New folder (265)"),
# nên file này chép mọi thứ sang thư mục tạm của Windows rồi chạy ở đó.

import os
import shutil           # chép file
import subprocess       # gọi chương trình khác
import sys
import tempfile         # cho biết thư mục tạm nằm ở đâu
from pathlib import Path

VITIS = r"D:\xilinix\Vitis_HLS\2024.1\bin\vitis_hls.bat"
VIVADO = r"D:\xilinix\Vivado\2024.1\bin\vivado.bat"
CAC_BUOC = ["csim", "csynth", "cosim", "impl", "export", "noi_mach"]
# Mỗi khối cần những file mẫu nào trong data/mau. Dấu * là "gì cũng được".
CAC_KHOI = {"xam_mo": ["doi_xam.vao.bin", "lam_mo.ra.bin"], "klt": ["klt*.bin"]}
# Chip nào, mỗi nhịp mấy nano giây: 10 là 100 MHz, 5 là 200 MHz
CAC_BOARD = {"pynq": ("xc7z020clg400-1", "10"), "kv260": ("xck26-sfvc784-2LV-c", "5")}


def main():
    khoi, *buoc = sys.argv[1:] or [""]     # chữ đầu là tên khối, phần còn lại là các bước
    if khoi not in CAC_KHOI:
        sys.exit(f"Chữ đầu tiên phải là tên khối: {', '.join(CAC_KHOI)}")
    board = "pynq"
    if buoc and buoc[0] in CAC_BOARD:
        board = buoc.pop(0)                # pop(0): lấy ra và bỏ khỏi danh sách
    if not buoc or not set(buoc) <= set(CAC_BUOC):     # <= giữa hai tập hợp: mọi phần tử đều nằm trong
        sys.exit(f"Ghi ít nhất một bước, trong số: {', '.join(CAC_BUOC)}")
    if board != "pynq" and "noi_mach" in buoc:
        sys.exit("noi_mach mới viết cho PYNQ-Z1.")
    chip, ns = CAC_BOARD[board]

    goc = Path(__file__).resolve().parent.parent
    tam = Path(tempfile.gettempdir()) / "lovot-hls" / f"{khoi}-{board}"
    (tam / "mau").mkdir(parents=True, exist_ok=True)
    for f in (goc / "hls").iterdir():
        shutil.copy(f, tam)
    for kieu in CAC_KHOI[khoi]:
        for f in (goc / "data/mau").glob(kieu):
            shutil.copy(f, tam / "mau")

    # cwd: đứng ở thư mục nào khi chạy. env: biến môi trường, để báo cho hai file .tcl biết phải làm gì.
    dan = {**os.environ, "LOVOT_KHOI": khoi, "LOVOT_BUOC": " ".join(buoc), "LOVOT_CHIP": chip, "LOVOT_NS": ns}
    ma = 0
    if set(buoc) != {"noi_mach"}:          # noi_mach là việc của Vivado, còn lại là của Vitis HLS
        ma = subprocess.run([VITIS, "-f", "chay.tcl"], cwd=tam, env=dan).returncode
    if ma == 0 and "noi_mach" in buoc:
        ma = subprocess.run([VIVADO, "-mode", "batch", "-source", "noi_mach.tcl"], cwd=tam, env=dan).returncode

    ra = goc / ("build/hls" if board == "pynq" else f"build/hls-{board}")
    ra.mkdir(parents=True, exist_ok=True)
    for kieu in (f"{khoi}/bai/*/report/*.rpt", f"{khoi}/bai/impl/report/verilog/*.rpt", "*.rpt", f"{khoi}.bit", f"{khoi}.hwh"):
        for f in tam.glob(kieu):
            # Báo cáo của Vivado khối nào cũng trùng tên, nên thêm tên khối vào trước.
            shutil.copy(f, ra / (f.name if f.name.startswith(khoi) else f"{khoi}_{f.name}"))
    sys.exit(ma)


if __name__ == "__main__":
    main()
