#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>
#include <unistd.h>
#include <iomanip>

// 执行命令并返回结果
std::string exec(const std::string& cmd) {
    std::string result;
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return "";
    char buffer[256];
    while (fgets(buffer, sizeof(buffer), pipe)) {
        result += buffer;
    }
    pclose(pipe);
    return result;
}

// 发送命令给守护进程
void sendCmd(const std::string& cmd) {
    system(("su -c 'echo " + cmd + " > /data/local/tmp/memtool_cmd.txt'").c_str());
    usleep(500000); // 等待0.5秒
}

// 获取结果
std::string getResult() {
    return exec("su -c 'cat /data/local/tmp/memtool_result.txt'");
}

// 获取进程列表
std::vector<std::pair<int, std::string>> getProcesses() {
    std::vector<std::pair<int, std::string>> procs;
    std::ifstream file("/data/local/tmp/memtool_processes.txt");
    if (!file.is_open()) {
        // 文件可能在不同路径，让守护进程刷新
        sendCmd("list");
        file.open("/data/local/tmp/memtool_processes.txt");
    }
    if (file.is_open()) {
        std::string line;
        while (std::getline(file, line)) {
            std::istringstream iss(line);
            int pid;
            std::string name;
            if (iss >> pid >> name) {
                procs.push_back({pid, name});
            }
        }
    }
    return procs;
}

int main() {
    std::cout << "╔══════════════════════════════════════╗" << std::endl;
    std::cout << "║   KernelSU Memory Tool Client v1.0  ║" << std::endl;
    std::cout << "╚══════════════════════════════════════╝" << std::endl;
    
    int targetPid = -1;
    
    while (true) {
        std::cout << "\n━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━" << std::endl;
        std::cout << "当前目标: " << (targetPid > 0 ? std::to_string(targetPid) : "未选择") << std::endl;
        std::cout << "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━" << std::endl;
        std::cout << "1. 列出所有进程" << std::endl;
        std::cout << "2. 搜索进程" << std::endl;
        std::cout << "3. 选择目标进程" << std::endl;
        std::cout << "4. 查看进程详情" << std::endl;
        std::cout << "5. 搜索内存值" << std::endl;
        std::cout << "6. 退出" << std::endl;
        std::cout << "请选择: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 1) {
            // 刷新进程列表
            std::cout << "正在刷新进程列表..." << std::endl;
            sendCmd("list");
            usleep(500000);
            std::string result = getResult();
            std::cout << result;
            
            auto processes = getProcesses();
            std::cout << "\n┌──────┬──────────────────────────────────────────┐" << std::endl;
            std::cout << "│ 序号 │ PID    │ 进程名" << std::endl;
            std::cout << "├──────┼────────┼──────────────────────────────────┤" << std::endl;
            
            for (size_t i = 0; i < processes.size(); i++) {
                std::cout << "│ " << std::setw(4) << (i + 1) 
                          << " │ " << std::setw(6) << processes[i].first
                          << " │ " << std::setw(32) << std::left << processes[i].second.substr(0, 32)
                          << "│" << std::endl;
            }
            std::cout << "└──────┴────────┴──────────────────────────────────┘" << std::endl;
            std::cout << "共 " << processes.size() << " 个进程" << std::endl;
            
        } else if (choice == 2) {
            std::cout << "输入关键字: ";
            std::string keyword;
            std::getline(std::cin, keyword);
            
            sendCmd("find " + keyword);
            usleep(500000);
            std::string result = getResult();
            std::cout << result << std::endl;
            
            if (result.find("Found PID:") != std::string::npos) {
                // 提取PID
                size_t pos = result.find("PID:");
                if (pos != std::string::npos) {
                    int pid = std::stoi(result.substr(pos + 5));
                    targetPid = pid;
                    std::cout << "✅ 已自动选择 PID: " << pid << std::endl;
                }
            }
            
        } else if (choice == 3) {
            auto processes = getProcesses();
            if (processes.empty()) {
                std::cout << "请先列出进程（选项1）" << std::endl;
                continue;
            }
            
            std::cout << "输入序号 (1-" << processes.size() << "): ";
            int idx;
            std::cin >> idx;
            std::cin.ignore();
            
            if (idx >= 1 && idx <= (int)processes.size()) {
                targetPid = processes[idx - 1].first;
                sendCmd("target " + std::to_string(targetPid));
                std::cout << "✅ 已选择: " << processes[idx - 1].second 
                          << " (PID: " << targetPid << ")" << std::endl;
            } else {
                std::cout << "❌ 无效序号" << std::endl;
            }
            
        } else if (choice == 4) {
            if (targetPid <= 0) {
                std::cout << "请先选择目标进程" << std::endl;
                continue;
            }
            std::cout << "目标 PID: " << targetPid << std::endl;
            // 显示内存映射
            std::string cmd = "su -c 'cat /proc/" + std::to_string(targetPid) + "/status | head -10'";
            std::cout << exec(cmd) << std::endl;
            
        } else if (choice == 5) {
            if (targetPid <= 0) {
                std::cout << "请先选择目标进程" << std::endl;
                continue;
            }
            std::cout << "搜索功能开发中..." << std::endl;
            
        } else if (choice == 6) {
            std::cout << "再见！" << std::endl;
            break;
        }
    }
    return 0;
}