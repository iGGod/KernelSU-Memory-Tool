#ifndef DAEMON_SERVICE_H
#define DAEMON_SERVICE_H

class DaemonService {
public:
    static DaemonService& getInstance();
    bool start();
    void stop();
};

#endif