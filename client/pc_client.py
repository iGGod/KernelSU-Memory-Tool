#!/usr/bin/env python3
import subprocess
import time
import socket

ADB = '/mnt/c/platform-tools/adb.exe'

def socket_cmd(cmd):
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.settimeout(5)
        s.connect(('127.0.0.1', 27042))
        s.send(cmd.encode())
        result = s.recv(4096).decode()
        s.close()
        return result.strip()
    except Exception as e:
        return f"ERROR: {e}"

def adb_shell(cmd):
    result = subprocess.run(
        [ADB, 'shell', 'su', '-c', cmd],
        capture_output=True, text=True
    )
    return result.stdout.strip()

def send_cmd(cmd):
    subprocess.run([ADB, 'shell', f"su -c 'echo {cmd} > /data/local/tmp/memtool_cmd.txt'"], capture_output=True)
    time.sleep(0.5)

def get_result():
    result = subprocess.run(
        [ADB, 'shell', 'su', '-c', 'cat /data/local/tmp/memtool_result.txt'],
        capture_output=True, text=True
    )
    return result.stdout.strip()

def get_process_list():
    send_cmd('list')
    time.sleep(1)
    processes = []
    for i in range(3):
        result = adb_shell('cat /data/local/tmp/memtool_processes.txt')
        if result.strip():
            break
        time.sleep(1)
    for line in result.split('\n'):
        if line.strip():
            parts = line.split(maxsplit=1)
            if len(parts) == 2:
                processes.append((int(parts[0]), parts[1]))
    return processes

def get_search_results():
    results = []
    data = adb_shell('cat /data/local/tmp/memtool_search_results.txt')
    for line in data.split('\n'):
        if line.strip():
            results.append(line.strip())
    return results

def main():
    print("╔══════════════════════════════════════╗")
    print("║   KernelSU Memory Tool PC Client    ║")
    print("╚══════════════════════════════════════╝")
    
    target_pid = None
    processes = []
    
    while True:
        print(f"\n{'='*50}")
        print(f"当前目标: {target_pid if target_pid else '未选择'}")
        print(f"{'='*50}")
        print("1. 刷新进程列表")
        print("2. 选择目标进程")
        print("3. 查看进程详情")
        print("4. 搜索内存值")
        print("5. 查看/管理锁定地址")
        print("6. 退出")
        
        choice = input("请选择: ").strip()
        
        if choice == '1':
            print("正在刷新...")
            processes = get_process_list()
            print(f"\n{'序号':<6}{'PID':<8}{'进程名'}")
            print("-" * 50)
            for i, (pid, name) in enumerate(processes, 1):
                print(f"{i:<6}{pid:<8}{name}")
            print(f"\n共 {len(processes)} 个进程")
            
        elif choice == '2':
            if not processes:
                print("请先刷新进程列表")
                continue
            try:
                idx = int(input(f"输入序号 (1-{len(processes)}): "))
                if 1 <= idx <= len(processes):
                    target_pid = processes[idx-1][0]
                    send_cmd(f'target {target_pid}')
                    print(f"已选择: {processes[idx-1][1]} (PID: {target_pid})")
                else:
                    print("无效序号")
            except ValueError:
                print("请输入数字")
                
        elif choice == '3':
            if not target_pid:
                print("请先选择目标进程")
                continue
            check = adb_shell(f'test -d /proc/{target_pid} && echo OK || echo GONE')
            if 'GONE' in check:
                print(f"进程 {target_pid} 已退出")
                target_pid = None
                continue
            print(f"\nPID: {target_pid}")
            print("-" * 40)
            print(adb_shell(f'cat /proc/{target_pid}/status | head -10'))
            
        elif choice == '4':
            if not target_pid:
                print("请先选择目标进程")
                continue
            
            check = adb_shell(f'test -d /proc/{target_pid} && echo OK || echo GONE')
            if check.strip() != 'OK':
                print(f"进程 {target_pid} 已退出 (检查结果: {check!r})")
                target_pid = None
                continue
            
            print("\n类型: 1.int  2.float  3.int64  4.double")
            type_choice = input("选择(默认1): ").strip()
            type_map = {'1':'int','2':'float','3':'int64','4':'double'}
            search_type = type_map.get(type_choice, 'int')
            search_value = input("输入搜索值: ").strip()
            
            print(f"\n搜索 {search_value} ({search_type})...")
            send_cmd(f'search {search_value} {search_type}')
            time.sleep(3)
            print(get_result())
            
            search_results = get_search_results()
            
            # 内部循环：显示结果 + 操作
            while search_results:
                show = min(len(search_results), 20)
                print(f"\n结果 (前{show}条):")
                print(f"{'序号':<6}{'地址'}")
                print("-" * 30)
                for i in range(show):
                    print(f"{i+1:<6}0x{search_results[i]}")
                if len(search_results) > 20:
                    print(f"... 还有 {len(search_results)-20} 条")
                
                print(f"\n操作: 序号=修改 | s序号=保存并锁定 | all=全部修改 | f=筛选 | n=临近搜索 | z=模糊 | 0=返回")
                act = input("> ").strip()
                
                if act == '0' or act == '':
                    break
                elif act == 'z':
                    print("\n模糊搜索类型:")
                    print("1. 改变 (changed)")
                    print("2. 未变 (unchanged)")
                    print("3. 变大 (increased)")
                    print("4. 变小 (decreased)")
                    ztype = input("选择: ").strip()
                    zmap = {'1':'changed','2':'unchanged','3':'increased','4':'decreased'}
                    fuzzy_type = zmap.get(ztype, 'changed')
                    send_cmd(f'fuzzy {fuzzy_type}')
                    time.sleep(2)
                    print(get_result())
                    search_results = get_search_results()
                elif act == 'n':
                    val = input("临近搜索值: ").strip()
                    rng = input("范围(默认4096): ").strip()
                    if not rng:
                        rng = "4096"
                    send_cmd(f'nearby {val} {search_type} {rng}')
                    time.sleep(2)
                    print(get_result())
                    search_results = get_search_results()
                elif act == 'f':
                    t = input("类型(默认1): ").strip()
                    refine_type = type_map.get(t, 'int')
                    refine_val = input("输入新值: ").strip()
                    send_cmd(f'refine {refine_val} {refine_type}')
                    time.sleep(2)
                    print(get_result())
                    search_results = get_search_results()
                elif act == 'all':
                    new_val = input(f"将所有 {len(search_results)} 个地址修改为: ").strip()
                    count = 0
                    for addr in search_results:
                        time.sleep(0.3)
                        adb_shell('rm -f /data/local/tmp/memtool_cmd.txt')
                        time.sleep(0.1)
                        send_cmd(f'modify {addr} {new_val} {search_type}')
                        time.sleep(0.5)
                        if 'OK' in get_result():
                            count += 1
                        print(f"\r进度: {count}/{len(search_results)}", end='', flush=True)
                    print(f"\n完成: {count}/{len(search_results)} 修改成功")
                elif act.startswith('s') or act.startswith('S'):
                    num_str = act[1:]
                    try:
                        idx = int(num_str)
                        if 1 <= idx <= len(search_results):
                            addr = search_results[idx-1]
                            val = input(f"为 0x{addr} 设置锁定值(回车={search_value}): ").strip()
                            if not val:
                                val = search_value
                            send_cmd(f'lock {addr} {val} {search_type}')
                            time.sleep(0.5)
                            print(get_result())
                        else:
                            print("无效序号")
                    except ValueError:
                        print("格式: s1 或 s3")
                else:
                    try:
                        idx = int(act)
                        if 1 <= idx <= len(search_results):
                            addr = search_results[idx-1]
                            new_val = input(f"将 0x{addr} 修改为: ").strip()
                            send_cmd(f'modify {addr} {new_val} {search_type}')
                            time.sleep(0.5)
                            print(get_result())
                        else:
                            print("无效序号")
                    except ValueError:
                        print("请输入数字")
            
            if not search_results:
                print("没有结果")

        elif choice == '5':
            while True:
                send_cmd('locklist')
                time.sleep(0.5)
                raw = get_result()
                
                if not raw or raw == "No locked addresses":
                    print("\n暂无锁定的地址")
                    input("按回车返回...")
                    break
                
                lines = raw.strip().split('\n')
                print(f"\n{'序号':<6}{'地址':<20}{'锁定值':<15}{'类型'}")
                print("-" * 55)
                for i, line in enumerate(lines, 1):
                    parts = line.split()
                    if len(parts) >= 3:
                        print(f"{i:<6}0x{parts[0]:<16}{parts[1]:<15}{parts[2]}")
                
                print(f"\n操作: 序号=解锁 | 0=返回")
                act = input("> ").strip()
                if act == '0':
                    break
                try:
                    idx = int(act)
                    if 1 <= idx <= len(lines):
                        addr = lines[idx-1].split()[0]
                        send_cmd(f'unlock {addr}')
                        time.sleep(0.5)
                        print(get_result())
                    else:
                        print("无效序号")
                except ValueError:
                    print("请输入数字")
            
        elif choice == '6':
            send_cmd('clearlock')
            time.sleep(0.3)
            print("已清空锁定地址")
            print("再见！")
            break

if __name__ == '__main__':
    main()