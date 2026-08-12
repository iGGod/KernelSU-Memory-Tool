#!/system/bin/sh

MODDIR=${0%/*}
DAEMON="$MODDIR/system/bin/memtool_daemon"
LOGFILE="/data/local/tmp/memtool.log"

# 等待系统启动完成
while [ "$(getprop sys.boot_completed)" != "1" ]; do
    sleep 2
done

# 额外等待一下确保系统稳定
sleep 5

# 启动守护进程
echo "[$(date)] Starting daemon..." > $LOGFILE
nohup $DAEMON >> $LOGFILE 2>&1 &
echo "[$(date)] Daemon PID: $!" >> $LOGFILE