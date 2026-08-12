# KernelSU Memory Tool

基于 KernelSU 的 Android 内存修改工具

## 功能
- 进程列表（用户App过滤）
- 内存搜索（int/float/int64/double）
- 多次筛选（refine）
- 内存修改（单个/批量）
- 数值锁定（循环写入）

## 环境要求
- Android 12+ 手机
- KernelSU Root
- WSL2 + Android NDK r26d

## 编译部署
\`\`\`bash
./deploy.sh          # 编译打包推送
# 手机 KernelSU Manager → 安装模块 → 重启
\`\`\`

## 使用
\`\`\`bash
start                # 启动 Python 客户端
\`\`\`
