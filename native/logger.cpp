#include "logger.h"
#include <iostream>
#include <fstream>
#include <string>
#include <ctime>
#include <chrono>
#include <iomanip>
#include <sstream>      // ← 添加这个头文件

std::ofstream Logger::logFile;

void Logger::init(const std::string& filePath) {
    logFile.open(filePath, std::ios::app);
}

void Logger::info(const std::string& message) {
    log("INFO", message);
}

void Logger::error(const std::string& message) {
    log("ERROR", message);
}

void Logger::log(const std::string& level, const std::string& message) {
    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::system_clock::to_time_t(now);
    
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
    
    std::string logMsg = "[" + ss.str() + "] [" + level + "] " + message;
    
    std::cout << logMsg << std::endl;
    if (logFile.is_open()) {
        logFile << logMsg << std::endl;
    }
}