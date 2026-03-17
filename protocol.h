#pragma once

#include <cstdint>
#include <cstddef>

namespace input_forwarder {

enum class EventType : uint8_t {
    MouseMove = 1,
    MouseButton = 2,
    MouseWheel = 3,
    Key = 4
};

struct InputMessage {
    EventType type = EventType::MouseMove;
    uint8_t code = 0;
    int32_t a = 0;
    int32_t b = 0;
    int32_t c = 0;
    int32_t d = 0;
};

constexpr size_t kMessageSize = 20;

void EncodeMessage(const InputMessage& message, uint8_t out[kMessageSize]);
bool DecodeMessage(const uint8_t in[kMessageSize], InputMessage& message);

} // namespace input_forwarder

