#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <sstream>
#include <unistd.h>
#include <dirent.h>
#include <cstring>
#include <algorithm>
#include <fcntl.h>
#include <sys/types.h>
#include <cstdint>
#include <thread>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

struct ProcessInfo {
    int pid;
    std::string name;
};

std::string getProcessCmdline(int pid) {
    std::string path = "/proc/" + std::to_string(pid) + "/cmdline";
    std::ifstream file(path);
    if (!file.is_open()) return "";
    std::string cmdline;
    std::getline(file, cmdline);
    file.close();
    return cmdline;
}

bool isUserApp(const std::string& name, const std::string& cmdline) {
    std::vector<std::string> systemPrefixes = {
        "/system/", "/vendor/", "/sbin/", "/init",
        "android.", "com.android.", "system.", "radio.",
        "surfaceflinger", "zygote", "audioserver",
        "servicemanager", "hwservicemanager", "vold",
        "logd", "lmkd", "installd", "keystore",
        "netd", "storaged", "ueventd", "watchdogd",
        "[", "kworker", "jbd2", "f2fs", "mmcqd",
        "loop", "spi", "binder", "healthd",
        "adbd", "logcat", "sh", "su", "daemonsu",
        "magisk", "ksu", "kernel", "memtool",
    };
    
    for (const auto& prefix : systemPrefixes) {
        if (name.find(prefix) == 0 || cmdline.find(prefix) == 0) return false;
    }
    
    if (name.find("com.") != std::string::npos ||
        name.find("org.") != std::string::npos ||
        name.find("net.") != std::string::npos ||
        name.find("io.") != std::string::npos ||
        name.find("app.") != std::string::npos) return true;
    
    if (cmdline.find("/data/app/") != std::string::npos) return true;
    return false;
}

std::string getProcessName(int pid) {
    std::string cmdline = getProcessCmdline(pid);
    if (cmdline.empty()) return "";
    size_t pos = cmdline.find_last_of('/');
    if (pos != std::string::npos) cmdline = cmdline.substr(pos + 1);
    if (cmdline.length() > 60) cmdline = cmdline.substr(0, 60);
    size_t nullPos = cmdline.find('\0');
    if (nullPos != std::string::npos) cmdline = cmdline.substr(0, nullPos);
    return cmdline;
}

std::vector<ProcessInfo> getProcessList() {
    std::vector<ProcessInfo> allProcesses;
    std::vector<ProcessInfo> userProcesses;
    
    DIR* dir = opendir("/proc");
    if (!dir) return userProcesses;
    
    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (entry->d_type == DT_DIR) {
            int pid = 0;
            bool isNumber = true;
            for (int i = 0; entry->d_name[i] != '\0'; i++) {
                if (entry->d_name[i] < '0' || entry->d_name[i] > '9') {
                    isNumber = false;
                    break;
                }
                pid = pid * 10 + (entry->d_name[i] - '0');
            }
            if (isNumber && pid > 0) {
                std::string cmdline = getProcessCmdline(pid);
                std::string name = getProcessName(pid);
                if (!name.empty() && !cmdline.empty()) {
                    allProcesses.push_back({pid, name});
                    if (isUserApp(name, cmdline)) {
                        userProcesses.push_back({pid, name});
                    }
                }
            }
        }
    }
    closedir(dir);
    
    std::cout << "[INFO] Total: " << allProcesses.size() 
              << ", User apps: " << userProcesses.size() << std::endl;
    std::cout.flush();
    return userProcesses;
}

void saveProcessList(const std::vector<ProcessInfo>& processes) {
    std::ofstream file("/data/local/tmp/memtool_processes.txt");
    if (!file.is_open()) return;
    for (const auto& p : processes) {
        file << p.pid << " " << p.name << std::endl;
    }
    file.close();
}


void lockThread() {
    std::string pidFile = "/data/local/tmp/memtool_target.pid";
    std::string lockPath = "/data/local/tmp/memtool_locked_addrs.txt";
    
    while (true) {
        std::ifstream lockFile(lockPath);
        if (lockFile.is_open()) {
            std::ifstream pidF(pidFile);
            int targetPid = -1;
            if (pidF.is_open()) { pidF >> targetPid; pidF.close(); }
            
            if (targetPid > 0) {
                std::string memPath = "/proc/" + std::to_string(targetPid) + "/mem";
                int fd = open(memPath.c_str(), O_RDWR);
                if (fd >= 0) {
                    std::string line;
                    while (std::getline(lockFile, line)) {
                        std::istringstream iss(line);
                        std::string addrStr, valStr, typeStr;
                        if (iss >> addrStr >> valStr >> typeStr) {
                            uint64_t addr = std::stoull(addrStr, nullptr, 16);
                            std::vector<uint8_t> data;
                            if (typeStr == "int") {
                                int32_t v = std::stoi(valStr);
                                data.resize(4); memcpy(data.data(), &v, 4);
                            } else if (typeStr == "float") {
                                float v = std::stof(valStr);
                                data.resize(4); memcpy(data.data(), &v, 4);
                            } else if (typeStr == "int64") {
                                int64_t v = std::stoll(valStr);
                                data.resize(8); memcpy(data.data(), &v, 8);
                            } else if (typeStr == "double") {
                                double v = std::stod(valStr);
                                data.resize(8); memcpy(data.data(), &v, 8);
                            }
                            if (!data.empty()) {
                                lseek64(fd, addr, SEEK_SET);
                                write(fd, data.data(), data.size());
                            }
                        }
                    }
                    close(fd);
                }
            }
            lockFile.close();
        }
        usleep(100000);
    }
}

void socketServer() {
    int serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (serverFd < 0) {
        std::cout << "[ERROR] Socket create failed" << std::endl;
        return;
    }
    
    int opt = 1;
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(27042);
    addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    
    if (bind(serverFd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        std::cout << "[ERROR] Bind failed" << std::endl;
        close(serverFd);
        return;
    }
    
    listen(serverFd, 5);
    std::cout << "[INFO] Socket server listening on 127.0.0.1:27042" << std::endl;
    std::cout.flush();
    
    while (true) {
        int clientFd = accept(serverFd, nullptr, nullptr);
        if (clientFd < 0) continue;
        
        char buffer[4096];
        ssize_t n = recv(clientFd, buffer, sizeof(buffer) - 1, 0);
        if (n > 0) {
            buffer[n] = '\0';
            std::string cmd(buffer);
            
            // 去掉换行
            while (!cmd.empty() && (cmd.back() == '\n' || cmd.back() == '\r')) cmd.pop_back();
            
            // 把命令写入命令文件，复用现有逻辑
            std::ofstream cmdFile("/data/local/tmp/memtool_cmd.txt");
            cmdFile << cmd;
            cmdFile.close();
            
            // 等待处理完成
            usleep(500000);
            
            // 读取结果返回
            std::ifstream resultFile("/data/local/tmp/memtool_result.txt");
            std::string result;
            std::string line;
            while (std::getline(resultFile, line)) {
                result += line + "\n";
            }
            resultFile.close();
            
            send(clientFd, result.c_str(), result.size(), 0);
        }
        close(clientFd);
    }
}

void checkCommands() {
    std::string cmdFile = "/data/local/tmp/memtool_cmd.txt";
    std::string resultFile = "/data/local/tmp/memtool_result.txt";
    std::string pidFile = "/data/local/tmp/memtool_target.pid";
    
    while (true) {
        std::ifstream file(cmdFile);
        if (file.is_open()) {
            std::string cmd;
            std::getline(file, cmd);
            file.close();
            
            if (!cmd.empty()) {
                std::cout << "[INFO] Command: " << cmd << std::endl;
                std::cout.flush();
                
                std::ofstream result(resultFile);
                
                if (cmd == "list") {
                    auto processes = getProcessList();
                    saveProcessList(processes);
                    result << "OK " << processes.size() << " user apps listed" << std::endl;
                    for (const auto& p : processes) {
                        result << p.pid << " " << p.name << std::endl;
                    }
                } else if (cmd.find("target ") == 0) {
                    int pid = std::stoi(cmd.substr(7));
                    std::ofstream pidF(pidFile);
                    pidF << pid;
                    pidF.close();
                    result << "OK Target PID: " << pid << std::endl;
                } else if (cmd == "status") {
                    std::ifstream pidF(pidFile);
                    int pid = -1;
                    if (pidF.is_open()) { pidF >> pid; pidF.close(); }
                    result << (pid > 0 ? "OK Target: " + std::to_string(pid) : "OK No target") << std::endl;
                } else if (cmd.find("search ") == 0) {
                    std::string params = cmd.substr(7);
                    std::istringstream iss(params);
                    std::string valueStr, typeStr;
                    iss >> valueStr >> typeStr;
                    if (typeStr.empty()) typeStr = "int";
                    
                    std::ifstream pidF(pidFile);
                    int targetPid = -1;
                    if (pidF.is_open()) { pidF >> targetPid; pidF.close(); }
                    
                    if (targetPid <= 0) {
                        result << "ERROR No target process" << std::endl;
                    } else {
                        std::vector<uint8_t> pattern;
                        size_t valueSize = 4;
                        
                        if (typeStr == "int") {
                            int32_t val = std::stoi(valueStr);
                            pattern.resize(4); memcpy(pattern.data(), &val, 4); valueSize = 4;
                        } else if (typeStr == "float") {
                            float val = std::stof(valueStr);
                            pattern.resize(4); memcpy(pattern.data(), &val, 4); valueSize = 4;
                        } else if (typeStr == "int64") {
                            int64_t val = std::stoll(valueStr);
                            pattern.resize(8); memcpy(pattern.data(), &val, 8); valueSize = 8;
                        } else if (typeStr == "double") {
                            double val = std::stod(valueStr);
                            pattern.resize(8); memcpy(pattern.data(), &val, 8); valueSize = 8;
                        }
                        
                        std::string resultPath = "/data/local/tmp/memtool_search_results.txt";
                        std::ofstream resultFile(resultPath);
                        std::ofstream snapshotFile("/data/local/tmp/memtool_snapshot.txt");
                        
                        std::string mapsPath = "/proc/" + std::to_string(targetPid) + "/maps";
                        std::ifstream maps(mapsPath);
                        std::string line;
                        int totalFound = 0;
                        int regionsScanned = 0;
                        
                        while (std::getline(maps, line)) {
                            if (line.find("rw") == std::string::npos) continue;
                            size_t dashPos = line.find('-');
                            size_t spacePos = line.find(' ');
                            if (dashPos == std::string::npos || spacePos == std::string::npos) continue;
                            uint64_t startAddr = std::stoull(line.substr(0, dashPos), nullptr, 16);
                            uint64_t endAddr = std::stoull(line.substr(dashPos + 1, spacePos), nullptr, 16);
                            uint64_t size = endAddr - startAddr;
                            if (size > 20*1024*1024 || size < valueSize) continue;
                            
                            std::string memPath = "/proc/" + std::to_string(targetPid) + "/mem";
                            int fd = open(memPath.c_str(), O_RDONLY);
                            if (fd < 0) continue;
                            lseek64(fd, startAddr, SEEK_SET);
                            std::vector<uint8_t> buffer(size);
                            ssize_t bytesRead = read(fd, buffer.data(), size);
                            close(fd);
                            if (bytesRead <= 0) continue;
                            regionsScanned++;
                            
                            for (size_t i = 0; i <= bytesRead - valueSize; i += valueSize) {
                                if (memcmp(buffer.data() + i, pattern.data(), valueSize) == 0) {
                                    uint64_t foundAddr = startAddr + i;
                                    resultFile << std::hex << foundAddr << std::dec << std::endl;
                                    int32_t snapVal;
                                    memcpy(&snapVal, buffer.data() + i, 4);
                                    snapshotFile << std::hex << foundAddr << std::dec << " " << snapVal << std::endl;
                                    totalFound++;
                                }
                            }
                        }
                        resultFile.close();
                        snapshotFile.close();
                        maps.close();
                        result << "OK " << totalFound << " results (scanned " << regionsScanned << " regions)" << std::endl;
                    }
                } else if (cmd.find("modify ") == 0) {
                    std::string params = cmd.substr(7);
                    std::istringstream iss(params);
                    std::string addrStr, valueStr, typeStr;
                    iss >> addrStr >> valueStr >> typeStr;
                    if (typeStr.empty()) typeStr = "int";
                    
                    std::ifstream pidF(pidFile);
                    int targetPid = -1;
                    if (pidF.is_open()) { pidF >> targetPid; pidF.close(); }
                    
                    if (targetPid <= 0) {
                        result << "ERROR No target" << std::endl;
                    } else {
                        uint64_t addr = std::stoull(addrStr, nullptr, 16);
                        std::vector<uint8_t> data;
                        if (typeStr == "int") {
                            int32_t val = std::stoi(valueStr);
                            data.resize(4); memcpy(data.data(), &val, 4);
                        } else if (typeStr == "float") {
                            float val = std::stof(valueStr);
                            data.resize(4); memcpy(data.data(), &val, 4);
                        } else if (typeStr == "int64") {
                            int64_t val = std::stoll(valueStr);
                            data.resize(8); memcpy(data.data(), &val, 8);
                        } else if (typeStr == "double") {
                            double val = std::stod(valueStr);
                            data.resize(8); memcpy(data.data(), &val, 8);
                        }
                        
                        std::string memPath = "/proc/" + std::to_string(targetPid) + "/mem";
                        int fd = open(memPath.c_str(), O_RDWR);
                        if (fd < 0) {
                            result << "ERROR Cannot open memory" << std::endl;
                        } else {
                            lseek64(fd, addr, SEEK_SET);
                            ssize_t written = write(fd, data.data(), data.size());
                            close(fd);
                            result << (written == (ssize_t)data.size() ? "success" : "ERROR Write failed") << std::endl;
                        }
                    }
                } else if (cmd.find("refine ") == 0) {
                    std::string params = cmd.substr(7);
                    std::istringstream iss(params);
                    std::string valueStr, typeStr;
                    iss >> valueStr >> typeStr;
                    if (typeStr.empty()) typeStr = "int";
                    
                    std::ifstream pidF(pidFile);
                    int targetPid = -1;
                    if (pidF.is_open()) { pidF >> targetPid; pidF.close(); }
                    
                    if (targetPid <= 0) {
                        result << "ERROR No target" << std::endl;
                    } else {
                        std::vector<uint8_t> pattern;
                        size_t valueSize = 4;
                        if (typeStr == "int") {
                            int32_t val = std::stoi(valueStr);
                            pattern.resize(4); memcpy(pattern.data(), &val, 4); valueSize = 4;
                        } else if (typeStr == "float") {
                            float val = std::stof(valueStr);
                            pattern.resize(4); memcpy(pattern.data(), &val, 4); valueSize = 4;
                        } else if (typeStr == "int64") {
                            int64_t val = std::stoll(valueStr);
                            pattern.resize(8); memcpy(pattern.data(), &val, 8); valueSize = 8;
                        } else if (typeStr == "double") {
                            double val = std::stod(valueStr);
                            pattern.resize(8); memcpy(pattern.data(), &val, 8); valueSize = 8;
                        }
                        
                        std::string oldPath = "/data/local/tmp/memtool_search_results.txt";
                        std::ifstream oldFile(oldPath);
                        std::vector<uint64_t> oldAddrs;
                        std::string line;
                        while (std::getline(oldFile, line)) {
                            if (!line.empty()) oldAddrs.push_back(std::stoull(line, nullptr, 16));
                        }
                        oldFile.close();
                        
                        std::string memPath = "/proc/" + std::to_string(targetPid) + "/mem";
                        int fd = open(memPath.c_str(), O_RDONLY);
                        if (fd < 0) {
                            result << "ERROR Cannot open memory" << std::endl;
                        } else {
                            std::string newPath = oldPath + ".new";
                            std::ofstream newFile(newPath);
                            int matchCount = 0;
                            std::vector<uint8_t> buf(valueSize);
                            for (uint64_t addr : oldAddrs) {
                                lseek64(fd, addr, SEEK_SET);
                                if (read(fd, buf.data(), valueSize) == (ssize_t)valueSize) {
                                    if (memcmp(buf.data(), pattern.data(), valueSize) == 0) {
                                        newFile << std::hex << addr << std::dec << std::endl;
                                        matchCount++;
                                    }
                                }
                            }
                            newFile.close();
                            close(fd);
                            rename(newPath.c_str(), oldPath.c_str());
                            
                            std::ifstream showFile(oldPath);
                            std::string addrLine;
                            int shown = 0;
                            while (std::getline(showFile, addrLine) && shown < 100) {
                                if (!addrLine.empty()) {
                                    result << addrLine << std::endl;
                                    shown++;
                                }
                            }
                            showFile.close();
                            
                            result << "OK " << matchCount << " results remaining" << std::endl;
                        }
                    }
                } else if (cmd.find("fuzzy ") == 0) {
                    std::string fuzzyType = cmd.substr(6);
                    
                    std::ifstream pidF(pidFile);
                    int targetPid = -1;
                    if (pidF.is_open()) { pidF >> targetPid; pidF.close(); }
                    
                    if (targetPid <= 0) {
                        result << "ERROR No target" << std::endl;
                    } else {
                        std::string snapshotPath = "/data/local/tmp/memtool_snapshot.txt";
                        std::ifstream snap(snapshotPath);
                        if (!snap.is_open()) {
                            result << "ERROR No snapshot, do a search first" << std::endl;
                        } else {
                            std::string memPath = "/proc/" + std::to_string(targetPid) + "/mem";
                            int fd = open(memPath.c_str(), O_RDONLY);
                            if (fd < 0) {
                                result << "ERROR Cannot open memory" << std::endl;
                            } else {
                                std::string outPath = "/data/local/tmp/memtool_search_results.txt";
                                std::ofstream out(outPath);
                                int matchCount = 0;
                                
                                std::string line;
                                while (std::getline(snap, line)) {
                                    if (line.empty()) continue;
                                    std::istringstream iss(line);
                                    std::string addrStr;
                                    int64_t oldVal;
                                    iss >> addrStr >> oldVal;
                                    
                                    uint64_t addr = std::stoull(addrStr, nullptr, 16);
                                    int32_t curVal;
                                    lseek64(fd, addr, SEEK_SET);
                                    if (read(fd, &curVal, 4) == 4) {
                                        bool matched = false;
                                        if (fuzzyType == "changed") matched = (curVal != oldVal);
                                        else if (fuzzyType == "unchanged") matched = (curVal == oldVal);
                                        else if (fuzzyType == "increased") matched = (curVal > oldVal);
                                        else if (fuzzyType == "decreased") matched = (curVal < oldVal);
                                        
                                        if (matched) {
                                            out << std::hex << addr << std::dec << std::endl;
                                            matchCount++;
                                        }
                                    }
                                }
                                out.close();
                                close(fd);
                                snap.close();
                                result << "OK " << matchCount << " fuzzy results (" << fuzzyType << ")" << std::endl;
                            }
                        }
                    }
                } else if (cmd.find("nearby ") == 0) {
                    std::string params = cmd.substr(7);
                    std::istringstream iss(params);
                    std::string valueStr, typeStr;
                    uint64_t range = 4096;
                    iss >> valueStr >> typeStr >> range;
                    if (typeStr.empty()) typeStr = "int";
                    
                    std::ifstream pidF(pidFile);
                    int targetPid = -1;
                    if (pidF.is_open()) { pidF >> targetPid; pidF.close(); }
                    
                    if (targetPid <= 0) {
                        result << "ERROR No target" << std::endl;
                    } else {
                        std::vector<uint8_t> pattern;
                        size_t valueSize = 4;
                        if (typeStr == "int") {
                            int32_t val = std::stoi(valueStr);
                            pattern.resize(4); memcpy(pattern.data(), &val, 4); valueSize = 4;
                        } else if (typeStr == "float") {
                            float val = std::stof(valueStr);
                            pattern.resize(4); memcpy(pattern.data(), &val, 4); valueSize = 4;
                        } else if (typeStr == "int64") {
                            int64_t val = std::stoll(valueStr);
                            pattern.resize(8); memcpy(pattern.data(), &val, 8); valueSize = 8;
                        } else if (typeStr == "double") {
                            double val = std::stod(valueStr);
                            pattern.resize(8); memcpy(pattern.data(), &val, 8); valueSize = 8;
                        }
                        
                        std::string oldPath = "/data/local/tmp/memtool_search_results.txt";
                        std::ifstream oldFile(oldPath);
                        std::vector<uint64_t> oldAddrs;
                        std::string line;
                        while (std::getline(oldFile, line)) {
                            if (!line.empty()) oldAddrs.push_back(std::stoull(line, nullptr, 16));
                        }
                        oldFile.close();
                        
                        std::string memPath = "/proc/" + std::to_string(targetPid) + "/mem";
                        int fd = open(memPath.c_str(), O_RDONLY);
                        if (fd < 0) {
                            result << "ERROR Cannot open memory" << std::endl;
                        } else {
                            std::string newPath = oldPath + ".new";
                            std::ofstream newFile(newPath);
                            int totalFound = 0;
                            
                            std::vector<uint8_t> buffer(range * 2);
                            for (uint64_t base : oldAddrs) {
                                uint64_t start = (base > range) ? (base - range) : 0;
                                lseek64(fd, start, SEEK_SET);
                                ssize_t bytesRead = read(fd, buffer.data(), range * 2);
                                if (bytesRead <= 0) continue;
                                
                                for (size_t i = 0; i <= bytesRead - valueSize; i += valueSize) {
                                    if (memcmp(buffer.data() + i, pattern.data(), valueSize) == 0) {
                                        uint64_t addr = start + i;
                                        bool dup = false;
                                        for (uint64_t old : oldAddrs) {
                                            if (old == addr) { dup = true; break; }
                                        }
                                        if (!dup) {
                                            newFile << std::hex << addr << std::dec << std::endl;
                                            totalFound++;
                                        }
                                    }
                                }
                            }
                            newFile.close();
                            close(fd);
                            rename(newPath.c_str(), oldPath.c_str());
                            result << "OK " << totalFound << " nearby results found (range " << range << ")" << std::endl;
                        }
                    }
                } else if (cmd.find("lock ") == 0) {
                    std::string params = cmd.substr(5);
                    std::istringstream iss(params);
                    std::string addrStr, valStr, typeStr;
                    iss >> addrStr >> valStr >> typeStr;
                    if (typeStr.empty()) typeStr = "int";
                    
                    std::string lockPath = "/data/local/tmp/memtool_locked_addrs.txt";
                    std::ofstream lockFile(lockPath, std::ios::app);
                    lockFile << addrStr << " " << valStr << " " << typeStr << std::endl;
                    lockFile.close();
                    result << "OK Locked " << addrStr << " -> " << valStr << std::endl;
                } else if (cmd.find("unlock ") == 0) {
                    std::string addrStr = cmd.substr(7);
                    std::string lockPath = "/data/local/tmp/memtool_locked_addrs.txt";
                    std::ifstream lockFile(lockPath);
                    std::vector<std::string> lines;
                    std::string line;
                    while (std::getline(lockFile, line)) {
                        if (line.find(addrStr) != 0) lines.push_back(line);
                    }
                    lockFile.close();
                    std::ofstream lockOut(lockPath);
                    for (const auto& l : lines) lockOut << l << std::endl;
                    lockOut.close();
                    result << "OK Unlocked " << addrStr << std::endl;
                } else if (cmd == "locklist") {
                    std::ifstream lockFile("/data/local/tmp/memtool_locked_addrs.txt");
                    std::string line;
                    int count = 0;
                    while (std::getline(lockFile, line)) {
                        if (!line.empty()) {
                            result << line << std::endl;
                            count++;
                        }
                    }
                    lockFile.close();
                    if (count == 0) result << "No locked addresses" << std::endl;
                } else if (cmd == "clearlock") {
                    std::ofstream lockFile("/data/local/tmp/memtool_locked_addrs.txt", std::ios::trunc);
                    lockFile.close();
                    result << "OK All locks cleared" << std::endl;
                }
                
                result.close();
                std::ofstream clearCmd(cmdFile, std::ios::trunc);
                clearCmd.close();
            }
        }
        sleep(1);
    }
}

int main() {
    std::cout << "[INFO] ====================================" << std::endl;
    std::cout << "[INFO] KernelSU Memory Tool Daemon v1.0.0" << std::endl;
    std::cout << "[INFO] ====================================" << std::endl;
    std::cout << "[INFO] PID: " << getpid() << std::endl;
    
    getProcessList();
    std::cout << "[INFO] Listening for commands..." << std::endl;
    std::cout.flush();
    
    // 启动锁定线程
    std::thread lock(lockThread);
    lock.detach();

    std::thread socket(socketServer);
    socket.detach();
    
    checkCommands();
    return 0;
}