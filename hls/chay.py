# Chạy Vitis HLS cho khối đổi xám + làm mờ. Đứng ở thư mục Robot-lovot:
#   .venv\Scripts\python.exe hls\chay.py csim             chỉ chạy thử như chương trình C
#   .venv\Scripts\python.exe hls\chay.py csynth cosim     đổi thành mạch rồi giả lập mạch
#   .venv\Scripts\python.exe hls\chay.py export noi_mach  nối với ARM, tạo file nạp cho board
# Báo cáo và file nạp (xam_mo.bit, xam_mo.hwh) được chép về build/hls/.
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
CAC_BUOC = ["csim", "csynth", "cosim", "export", "noi_mach"]


def main():
    buoc = sys.argv[1:] or CAC_BUOC        # không ghi bước nào thì làm hết
    if not set(buoc) <= set(CAC_BUOC):     # <= giữa hai tập hợp: mọi phần tử đều nằm trong
        sys.exit(f"Chỉ có các bước: {', '.join(CAC_BUOC)}")

    goc = Path(__file__).resolve().parent.parent
    tam = Path(tempfile.gettempdir()) / "lovot-hls"
    (tam / "mau").mkdir(parents=True, exist_ok=True)
    for f in (goc / "hls").iterdir():
        shutil.copy(f, tam)
    for ten in ("doi_xam.vao.bin", "lam_mo.ra.bin"):
        shutil.copy(goc / "data/mau" / ten, tam / "mau")

    # cwd: đứng ở thư mục nào khi chạy. env: biến môi trường, để báo cho chay.tcl biết các bước.
    ma = 0
    if set(buoc) != {"noi_mach"}:          # noi_mach là việc của Vivado, còn lại là của Vitis HLS
        ma = subprocess.run([VITIS, "-f", "chay.tcl"], cwd=tam,
                            env={**os.environ, "LOVOT_BUOC": " ".join(buoc)}).returncode
    if ma == 0 and "noi_mach" in buoc:
        ma = subprocess.run([VIVADO, "-mode", "batch", "-source", "noi_mach.tcl"], cwd=tam).returncode

    ra = goc / "build/hls"
    ra.mkdir(parents=True, exist_ok=True)
    for kieu in ("xam_mo/bai/*/report/*.rpt", "*.rpt", "xam_mo.bit", "xam_mo.hwh"):
        for f in tam.glob(kieu):
            shutil.copy(f, ra)
    sys.exit(ma)


if __name__ == "__main__":
    main()
