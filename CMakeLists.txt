cmake_minimum_required(VERSION 3.18)
project(KernelSU_MemoryTool VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 子目录
add_subdirectory(native)
add_subdirectory(client)