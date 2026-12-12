cmake_minimum_required(VERSION 3.21)
project(SyncTalk VERSION 1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/utf-8)
endif()
find_package(Threads REQUIRED)

option(SYNCTALK_GUI "Build the Qt desktop application" ON)

add_library(synctalk_core
    src/TcpServer.cpp
    src/SharedMemory.cpp
    src/LocalChannel.cpp)
target_include_directories(synctalk_core PUBLIC include)
target_link_libraries(synctalk_core PUBLIC Threads::Threads)
if(WIN32)
    target_sources(synctalk_core PRIVATE src/WinIpc.cpp)
    target_link_libraries(synctalk_core PRIVATE ws2_32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(synctalk_core PRIVATE src/SemaphoreManager.cpp src/MessageQueue.cpp)
    target_link_libraries(synctalk_core PUBLIC rt)
else()
    message(FATAL_ERROR "SyncTalk supports Linux and Windows.")
endif()

add_executable(synctalk-server src/server_main.cpp)
target_link_libraries(synctalk-server PRIVATE synctalk_core)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(ipc_demo tests/ipc_demo.cpp)
    target_link_libraries(ipc_demo PRIVATE synctalk_core)
endif()

include(CTest)

if(SYNCTALK_GUI)
    find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Network Svg)
    add_library(synctalk_ui
        src/MainWindow.cpp src/ChatSession.cpp
        include/MainWindow.h include/ChatSession.h)
    set_target_properties(synctalk_ui PROPERTIES AUTOMOC ON)
    target_link_libraries(synctalk_ui PUBLIC synctalk_core Qt6::Widgets Qt6::Network Qt6::Svg)

    qt_add_resources(synctalk_ui theme PREFIX "/" FILES synctalk.qss dark.qss
        assets/logo.svg assets/network.svg assets/local.svg assets/chats.svg
        assets/users.svg assets/monitor.svg assets/settings.svg assets/home.svg
        assets/switch.svg assets/disconnect.svg assets/back.svg assets/send.svg)
    add_executable(SyncTalk WIN32 src/main.cpp)
    target_link_libraries(SyncTalk PRIVATE synctalk_ui)
endif()

if(BUILD_TESTING)
    find_package(Python3 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME tcp_integration COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/tcp_integration.py" "$<TARGET_FILE:synctalk-server>")
        set_tests_properties(tcp_integration PROPERTIES TIMEOUT 25)
    endif()

    add_executable(local_integration tests/local_integration.cpp)
    target_link_libraries(local_integration PRIVATE synctalk_core)
    if(Python3_Interpreter_FOUND)
        add_test(NAME local_integration COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/local_integration.py" "$<TARGET_FILE:local_integration>")
        set_tests_properties(local_integration PROPERTIES TIMEOUT 25)
    endif()

    if(TARGET ipc_demo)
        add_test(NAME posix_mqueue_demo COMMAND ipc_demo)
        set_tests_properties(posix_mqueue_demo PROPERTIES TIMEOUT 20)
    endif()

    if(SYNCTALK_GUI)
        add_executable(gui_integration tests/gui_integration.cpp)
        target_link_libraries(gui_integration PRIVATE synctalk_ui)
        add_test(NAME gui_integration COMMAND gui_integration)
        add_test(NAME local_gui_process COMMAND gui_integration --cross-process)
        set_tests_properties(gui_integration local_gui_process PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()
endif()

