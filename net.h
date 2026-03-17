#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace input_forwarder {

class TcpSocket {
public:
    TcpSocket();
    explicit TcpSocket(uintptr_t handle);
    TcpSocket(const TcpSocket&) = delete;
    TcpSocket& operator=(const TcpSocket&) = delete;
    TcpSocket(TcpSocket&& other) noexcept;
    TcpSocket& operator=(TcpSocket&& other) noexcept;
    ~TcpSocket();

    bool IsValid() const;
    uintptr_t RawHandle() const;
    void Close();
    bool SendAll(const uint8_t* data, size_t size) const;
    bool RecvAll(uint8_t* data, size_t size) const;

private:
    uintptr_t handle_;
};

bool CreateClient(const std::string& host, int port, TcpSocket& out);
bool CreateServer(int port, TcpSocket& out);
bool AcceptClient(const TcpSocket& server, TcpSocket& out);

} // namespace input_forwarder



