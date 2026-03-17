#include "net.h"

#include <cstring>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace input_forwarder {
namespace {
#if defined(_WIN32)
using SocketHandle = SOCKET;
constexpr SocketHandle kInvalidSocket = INVALID_SOCKET;
#else
using SocketHandle = int;
constexpr SocketHandle kInvalidSocket = -1;
#endif

SocketHandle ToHandle(uintptr_t handle) {
    return static_cast<SocketHandle>(handle);
}

uintptr_t FromHandle(SocketHandle handle) {
    return static_cast<uintptr_t>(handle);
}

class NetInitializer {
public:
    NetInitializer() {
#if defined(_WIN32)
        WSADATA data;
        WSAStartup(MAKEWORD(2, 2), &data);
#endif
    }

    ~NetInitializer() {
#if defined(_WIN32)
        WSACleanup();
#endif
    }
};

NetInitializer& GetNetInitializer() {
    static NetInitializer init;
    return init;
}

void CloseSocket(SocketHandle handle) {
#if defined(_WIN32)
    closesocket(handle);
#else
    close(handle);
#endif
}

bool SendAllInternal(SocketHandle handle, const uint8_t* data, size_t size) {
    size_t sent = 0;
    while (sent < size) {
#if defined(_WIN32)
        int result = send(handle, reinterpret_cast<const char*>(data + sent),
                          static_cast<int>(size - sent), 0);
#else
        ssize_t result = send(handle, data + sent, size - sent, 0);
#endif
        if (result <= 0) {
            return false;
        }
        sent += static_cast<size_t>(result);
    }
    return true;
}

bool RecvAllInternal(SocketHandle handle, uint8_t* data, size_t size) {
    size_t received = 0;
    while (received < size) {
#if defined(_WIN32)
        int result = recv(handle, reinterpret_cast<char*>(data + received),
                          static_cast<int>(size - received), 0);
#else
        ssize_t result = recv(handle, data + received, size - received, 0);
#endif
        if (result <= 0) {
            return false;
        }
        received += static_cast<size_t>(result);
    }
    return true;
}
} // namespace

TcpSocket::TcpSocket() : handle_(FromHandle(kInvalidSocket)) {}

TcpSocket::TcpSocket(uintptr_t handle) : handle_(handle) {}

TcpSocket::TcpSocket(TcpSocket&& other) noexcept : handle_(other.handle_) {
    other.handle_ = FromHandle(kInvalidSocket);
}

TcpSocket& TcpSocket::operator=(TcpSocket&& other) noexcept {
    if (this != &other) {
        Close();
        handle_ = other.handle_;
        other.handle_ = FromHandle(kInvalidSocket);
    }
    return *this;
}

TcpSocket::~TcpSocket() {
    Close();
}

bool TcpSocket::IsValid() const {
    return ToHandle(handle_) != kInvalidSocket;
}

uintptr_t TcpSocket::RawHandle() const {
    return handle_;
}

void TcpSocket::Close() {
    SocketHandle handle = ToHandle(handle_);
    if (handle != kInvalidSocket) {
        CloseSocket(handle);
        handle_ = FromHandle(kInvalidSocket);
    }
}

bool TcpSocket::SendAll(const uint8_t* data, size_t size) const {
    if (!IsValid()) {
        return false;
    }
    return SendAllInternal(ToHandle(handle_), data, size);
}

bool TcpSocket::RecvAll(uint8_t* data, size_t size) const {
    if (!IsValid()) {
        return false;
    }
    return RecvAllInternal(ToHandle(handle_), data, size);
}

bool CreateClient(const std::string& host, int port, TcpSocket& out) {
    GetNetInitializer();
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* result = nullptr;
    std::string port_str = std::to_string(port);
    if (getaddrinfo(host.c_str(), port_str.c_str(), &hints, &result) != 0) {
        return false;
    }

    SocketHandle sock = kInvalidSocket;
    for (addrinfo* it = result; it != nullptr; it = it->ai_next) {
        sock = socket(it->ai_family, it->ai_socktype, it->ai_protocol);
        if (sock == kInvalidSocket) {
            continue;
        }
        if (connect(sock, it->ai_addr, static_cast<int>(it->ai_addrlen)) == 0) {
            break;
        }
        CloseSocket(sock);
        sock = kInvalidSocket;
    }

    freeaddrinfo(result);
    if (sock == kInvalidSocket) {
        return false;
    }
    out = TcpSocket(FromHandle(sock));
    return true;
}

bool CreateServer(int port, TcpSocket& out) {
    GetNetInitializer();
    SocketHandle sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == kInvalidSocket) {
        return false;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(port));

    int opt = 1;
#if defined(_WIN32)
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));
#else
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

    if (bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        CloseSocket(sock);
        return false;
    }

    if (listen(sock, 1) != 0) {
        CloseSocket(sock);
        return false;
    }

    out = TcpSocket(FromHandle(sock));
    return true;
}

bool AcceptClient(const TcpSocket& server, TcpSocket& out) {
    if (!server.IsValid()) {
        return false;
    }
    SocketHandle client = accept(ToHandle(server.RawHandle()), nullptr, nullptr);
    if (client == kInvalidSocket) {
        return false;
    }
    out = TcpSocket(FromHandle(client));
    return true;
}

} // namespace input_forwarder


