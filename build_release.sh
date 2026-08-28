#!/bin/sh
set -eu

JOBS="${JOBS:-4}"

for image in \
    pic/album_01_mountain.bmp \
    pic/album_02_home.bmp \
    pic/album_03_coast.bmp \
    pic/album_04_forest.bmp
do
    if [ ! -r "$image" ]; then
        echo "缺少相册图片：$image" >&2
        exit 1
    fi
done

for track in \
    music/morning_light.wav \
    music/coastal_breeze.wav \
    music/starlit_home.wav \
    music/jay_chou_dao_xiang.wav
do
    if [ ! -r "$track" ]; then
        echo "缺少测试音乐：$track" >&2
        exit 1
    fi
done

echo "[1/2] 配置 ARM Release 工程"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release

echo "[2/2] 重新编译灵犀智家程序"
cmake --build build --clean-first -- -j"${JOBS}"

echo "编译完成：$(pwd)/bin/main"
