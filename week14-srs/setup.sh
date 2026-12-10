#!/usr/bin/env bash
# Ubuntu (WSL) үшін бір реттік орнату: компилятор, GLFW, GLM, glad, stb_image
set -e
cd "$(dirname "$0")"

sudo apt update
sudo apt install -y build-essential cmake git curl python3 python3-pip \
    libglfw3-dev libglm-dev libgl1-mesa-dev mesa-utils

# glad (gl:core=3.3). Ubuntu 24.04-те pip үшін --break-system-packages керек
pip install --user --break-system-packages glad2 2>/dev/null || pip install --user glad2
python3 -m glad --api gl:core=3.3 --out-path third_party/glad c

# stb_image.h
mkdir -p third_party/stb
curl -L -o third_party/stb/stb_image.h \
    https://raw.githubusercontent.com/nothings/stb/master/stb_image.h

echo "Дайын. Енді: cmake -S . -B build && cmake --build build -j && ./build/app"
