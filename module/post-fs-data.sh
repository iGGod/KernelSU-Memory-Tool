#!/system/bin/sh

# 文件系统挂载后立即执行
MODDIR=${0%/*}

# 创建必要目录
mkdir -p /data/local/tmp/memtool
chmod 755 /data/local/tmp/memtool