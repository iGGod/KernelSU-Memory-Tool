#!/system/bin/sh

# 安装时执行
MODDIR=${0%/*}

ui_print "====================================="
ui_print "  KernelSU Memory Tool"
ui_print "  Version: v1.0.0"
ui_print "====================================="

# 设置权限
set_perm_recursive $MODPATH/system/bin 0 0 0755 0755
set_perm $MODPATH/service.sh 0 0 0755