#!/bin/bash

echo "========================================="
echo " Building KernelSU Memory Tool"
echo "========================================="

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$PROJECT_DIR/build"

# 清理
rm -rf "$BUILD_DIR"
mkdir -p "$BUILD_DIR"

# 编译
cd "$BUILD_DIR"

cmake "$PROJECT_DIR/native" \
    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI=arm64-v8a \
    -DANDROID_PLATFORM=android-34 \
    -DANDROID_STL=c++_static \
    -DCMAKE_BUILD_TYPE=Release

cmake --build . -j$(nproc)

echo ""
echo "========================================="
echo " Build complete!"
echo "========================================="
echo "Output: $BUILD_DIR/memtool_daemon"