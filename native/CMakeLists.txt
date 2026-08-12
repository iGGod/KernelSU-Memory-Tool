cmake_minimum_required(VERSION 3.18)

# 守护进程
add_executable(memtool_daemon
    main.cpp
    daemon_service.cpp
    process_manager.cpp
    memory_engine.cpp
    kernel_helper.cpp
    logger.cpp
)

target_include_directories(memtool_daemon PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(memtool_daemon log)