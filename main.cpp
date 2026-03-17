#include <iostream>
#include <string>

#include "net.h"

#if defined(__APPLE__)
#include "mac_capture.h"
#endif

#if defined(_WIN32)
#include "win_inject.h"
#endif

namespace {
struct Args {
    std::string mode;
    std::string host = "127.0.0.1";
    int port = 5000;
    bool suppress_local = true;
    bool ok = true;
};

Args ParseArgs(int argc, char** argv) {
    Args args;
    for (int i = 1; i < argc; ++i) {
        std::string key = argv[i];
        if (key == "--mode" && i + 1 < argc) {
            args.mode = argv[++i];
        } else if (key == "--host" && i + 1 < argc) {
            args.host = argv[++i];
        } else if (key == "--port" && i + 1 < argc) {
            args.port = std::stoi(argv[++i]);
        } else if (key == "--allow-local") {
            args.suppress_local = false;
        } else if (key == "--suppress-local") {
            args.suppress_local = true;
        } else if (key == "--help" || key == "-h") {
            args.ok = false;
        } else {
            args.ok = false;
        }
    }
    if (args.mode.empty()) {
        args.ok = false;
    }
    return args;
}

void PrintUsage() {
    std::cout << "Usage:\n"
              << "  --mode send --host <windows_ip> --port <port> [--allow-local]\n"
              << "  --mode recv --port <port>\n";
}
} // namespace

int main(int argc, char** argv) {
    Args args = ParseArgs(argc, argv);
    if (!args.ok) {
        PrintUsage();
        return 1;
    }

    if (args.mode == "send") {
#if defined(__APPLE__)
        return RunMacSender(args.host, args.port, args.suppress_local);
#else
        std::cerr << "send mode is only supported on macOS.\n";
        return 1;
#endif
    }

    if (args.mode == "recv") {
#if defined(_WIN32)
        return RunWindowsReceiver(args.port);
#else
        std::cerr << "recv mode is only supported on Windows.\n";
        return 1;
#endif
    }

    PrintUsage();
    return 1;
}