#!/bin/bash

echo "========================================="
echo "  一键编译、打包、推送"
echo "========================================="

PROJECT_DIR=~/KernelSU_MemoryTool
cd $PROJECT_DIR

# 1. 编译守护进程
echo "[1/5] 编译守护进程..."
cd build && make -j$(nproc) && cd ..

# 2. 编译客户端
echo "[2/5] 编译客户端..."
mkdir -p client/build
cd client/build
cmake .. \
    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI=arm64-v8a \
    -DANDROID_PLATFORM=android-34 \
    -DANDROID_STL=c++_static \
    -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
cd $PROJECT_DIR

# 3. 打包模块
echo "[3/5] 打包模块..."
cp build/memtool_daemon module/system/bin/
cp client/build/memtool_client module/system/bin/
rm -f kernel_memtool.zip
cd module && zip -r ../kernel_memtool.zip ./* && cd ..

# 4. 推送
echo "[4/5] 推送..."
/mnt/c/platform-tools/adb.exe push kernel_memtool.zip /sdcard/

# 5. 清理
echo "[5/5] 清理..."
rm -f kernel_memtool.zip

echo "✅ 完成！手机 KernelSU Manager → 安装模块 → 重启"
echo "重启后运行: su -c /data/adb/modules/kernel_memtool/system/bin/memtool_client"