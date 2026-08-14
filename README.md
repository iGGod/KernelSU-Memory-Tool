# KernelSU Memory Tool

基于 KernelSU 的 Android 内存修改工具。支持进程管理、内存搜索、数值修改与锁定。

## 功能

- 进程列表（过滤系统进程，只显示用户 App）
- 内存搜索（int / float / int64 / double）
- 二次筛选（refine）
- 临近搜索（nearby）
- 内存修改（单个 / 批量）
- 数值锁定（循环写入，退出自动清空）
- PC 客户端（Python 命令行）
- Android App（WebView 套壳，蓝白毛玻璃 UI）

## 架构

Android App 通过 Socket (127.0.0.1:27042) 连接 memtool_daemon 守护进程。
守护进程通过 KernelSU Root 权限读写 /proc/pid/mem。

## 环境要求

- Android 12+ 手机（需 KernelSU Root）
- WSL2 (Ubuntu)
- Android NDK r26d
- Android SDK（platform-34, build-tools 34.0.0）
- JDK 17
- Gradle 8.0

## 编译部署

编译守护进程、打包 KernelSU 模块并推送：
startmake
手机 KernelSU Manager 安装模块后重启。

构建 Android App：
buildapp

## 使用

### Android App

1. 打开 MemTool
2. 刷新进程列表，选择目标进程
3. 输入搜索值，点搜索
4. 在结果中修改或锁定
5. 再次搜索可缩小范围

### PC 客户端


## 项目结构

- native/ 守护进程 C++ 源码
- client/ PC 端 Python 客户端
- app/ Android App（WebView 壳 + HTML/CSS/JS）
- module/ KernelSU 模块
- deploy.sh 一键部署脚本

## 免责声明

本项目仅供学习和研究使用，请勿用于非法用途。使用本工具修改游戏或应用数据可能违反相关服务条款。

## License

MIT License
