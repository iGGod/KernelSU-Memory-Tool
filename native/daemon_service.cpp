#include "daemon_service.h"
#include "logger.h"

DaemonService& DaemonService::getInstance() {
    static DaemonService instance;
    return instance;
}

bool DaemonService::start() {
    LOG_INFO("Daemon service started");
    return true;
}

void DaemonService::stop() {
    LOG_INFO("Daemon service stopped");
}