#include "TcpServer.h"
#include <charconv>
#include <cstring>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    int port = 8080;
    if (argc > 1) {
        const auto end = argv[1] + std::strlen(argv[1]);
        const auto parsed = std::from_chars(argv[1], end, port);
        if (parsed.ec != std::errc{} || parsed.ptr != end || port < 1 || port > 65535) {
            std::cerr << "Usage: synctalk-server [port]\n";
            return 2;
        }
    }
    TcpServer server;
    if (!server.start(static_cast<unsigned short>(port))) {
        std::cerr << "Could not listen on TCP port " << port << '\n';
        return 1;
    }
    std::cout << "Listening on " << port << ". Press Enter to stop." << std::endl;
    std::string line;
    std::getline(std::cin, line);
}
