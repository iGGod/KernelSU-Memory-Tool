#ifndef LOGGER_H
#define LOGGER_H

#include <string>
#include <fstream>
#include <sstream>

#define LOG_INFO(msg) Logger::info(msg)
#define LOG_ERROR(msg) Logger::error(msg)

class Logger {
public:
    static void init(const std::string& filePath);
    static void info(const std::string& message);
    static void error(const std::string& message);
    
private:
    static std::ofstream logFile;
    static void log(const std::string& level, const std::string& message);
};

#endif