#!/bin/bash
# Đổi mạng tự train sang 8 bit rồi biên dịch cho DPU B4096 của KV260. Chạy bên trong Docker của AMD.
#
# Cần có trước: Docker trong WSL, và bộ công cụ: docker pull xilinx/vitis-ai-cpu:2.5 (tải 6,4 GB).
# Tải và dùng bộ này nghĩa là đồng ý với điều khoản của AMD:
#   https://github.com/Xilinx/Vitis-AI/blob/v2.5/docker/dockerfiles/PROMPT.txt
#
# Chạy trong PowerShell, đứng ở thư mục Robot-lovot:
#   wsl -d Lovot -u root -- docker run --rm --network none --memory 4g --entrypoint bash -v .:/workspace -w /workspace xilinx/vitis-ai-cpu:2.5 dpu/chay.sh data/train/vface10k-bd40/diem-luu.pt data/dpu/mat
#
# --rm: chạy xong thì xóa máy ảo tạm. --network none: không cho ra mạng.
# --memory 4g: dùng nhiều nhất 4 GB RAM, kẻo laptop đứng máy. -v: cho máy ảo thấy thư mục này.

set -eo pipefail                          # lệnh nào hỏng thì dừng luôn
MANG=$1; RA=$2                            # hai thứ gõ sau tên file: mạng đã train, thư mục ra
source /opt/vitis_ai/conda/etc/profile.d/conda.sh
conda activate vitis-ai-pytorch           # bật đúng môi trường PyTorch của AMD
mkdir -p "$RA"

for luot in calib test xuat; do           # ba lượt, xem đầu file doi_8bit.py
    echo "== $luot"
    python dpu/doi_8bit.py $luot "$MANG" "$RA"
done

echo "== bien dich cho B4096"
vai_c_xir -x "$RA"/MobileFaceNet_int.xmodel -a /opt/vitis_ai/compiler/arch/DPUCZDX8G/KV260/arch.json -o "$RA" -n mat
# Liệt kê các phần của mạng, phần nào DPU làm, phần nào CPU làm.
xir subgraph "$RA"/mat.xmodel
