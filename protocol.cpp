#include "protocol.h"

#include <cstring>

#if defined(_WIN32)
#include <winsock2.h>
#else
#include <arpa/inet.h>
#endif

namespace input_forwarder {
namespace {
uint32_t ToNet(int32_t value) {
    return htonl(static_cast<uint32_t>(value));
}

int32_t FromNet(uint32_t value) {
    return static_cast<int32_t>(ntohl(value));
}
} // namespace

void EncodeMessage(const InputMessage& message, uint8_t out[kMessageSize]) {
    out[0] = static_cast<uint8_t>(message.type);
    out[1] = message.code;
    out[2] = 0;
    out[3] = 0;

    uint32_t a = ToNet(message.a);
    uint32_t b = ToNet(message.b);
    uint32_t c = ToNet(message.c);
    uint32_t d = ToNet(message.d);

    std::memcpy(out + 4, &a, sizeof(a));
    std::memcpy(out + 8, &b, sizeof(b));
    std::memcpy(out + 12, &c, sizeof(c));
    std::memcpy(out + 16, &d, sizeof(d));
}

bool DecodeMessage(const uint8_t in[kMessageSize], InputMessage& message) {
    if (!in) {
        return false;
    }
    message.type = static_cast<EventType>(in[0]);
    message.code = in[1];

    uint32_t a = 0;
    uint32_t b = 0;
    uint32_t c = 0;
    uint32_t d = 0;
    std::memcpy(&a, in + 4, sizeof(a));
    std::memcpy(&b, in + 8, sizeof(b));
    std::memcpy(&c, in + 12, sizeof(c));
    std::memcpy(&d, in + 16, sizeof(d));

    message.a = FromNet(a);
    message.b = FromNet(b);
    message.c = FromNet(c);
    message.d = FromNet(d);
    return true;
}

} // namespace input_forwarder


