#include "mac_capture.h"

#include "net.h"
#include "protocol.h"

#include <ApplicationServices/ApplicationServices.h>
#include <CoreFoundation/CoreFoundation.h>
#include <iostream>

namespace input_forwarder {
namespace {
struct SenderState {
    TcpSocket socket;
    bool suppress_local = true;
    int32_t sender_width = 0;
    int32_t sender_height = 0;
};

bool SendMessage(SenderState* state, const InputMessage& message) {
    uint8_t buffer[kMessageSize] = {};
    EncodeMessage(message, buffer);
    return state->socket.SendAll(buffer, kMessageSize);
}

CGEventFlags ModifierMaskForKeycode(int64_t keycode) {
    switch (keycode) {
        case 55: return kCGEventFlagMaskCommand;
        case 56: return kCGEventFlagMaskShift;
        case 57: return kCGEventFlagMaskAlphaShift;
        case 58: return kCGEventFlagMaskAlternate;
        case 59: return kCGEventFlagMaskControl;
        case 60: return kCGEventFlagMaskShift;
        case 61: return kCGEventFlagMaskAlternate;
        case 62: return kCGEventFlagMaskControl;
        default: return 0;
    }
}

CGEventRef TapCallback(CGEventTapProxy, CGEventType type, CGEventRef event, void* user_info) {
    auto* state = static_cast<SenderState*>(user_info);
    if (!state || !state->socket.IsValid()) {
        return event;
    }

    InputMessage message;

    if (type == kCGEventMouseMoved || type == kCGEventLeftMouseDragged ||
        type == kCGEventRightMouseDragged || type == kCGEventOtherMouseDragged) {
        CGPoint point = CGEventGetLocation(event);
        message.type = EventType::MouseMove;
        message.a = static_cast<int32_t>(point.x);
        message.b = static_cast<int32_t>(point.y);
        message.c = state->sender_width;
        message.d = state->sender_height;
        SendMessage(state, message);
        return state->suppress_local ? nullptr : event;
    }

    if (type == kCGEventLeftMouseDown || type == kCGEventLeftMouseUp ||
        type == kCGEventRightMouseDown || type == kCGEventRightMouseUp ||
        type == kCGEventOtherMouseDown || type == kCGEventOtherMouseUp) {
        int64_t button = CGEventGetIntegerValueField(event, kCGMouseEventButtonNumber);
        bool down = (type == kCGEventLeftMouseDown || type == kCGEventRightMouseDown ||
                     type == kCGEventOtherMouseDown);
        message.type = EventType::MouseButton;
        message.a = static_cast<int32_t>(button);
        message.b = down ? 1 : 0;
        SendMessage(state, message);
        return state->suppress_local ? nullptr : event;
    }

    if (type == kCGEventScrollWheel) {
        int64_t delta_y = CGEventGetIntegerValueField(event, kCGScrollWheelEventDeltaAxis1);
        int64_t delta_x = CGEventGetIntegerValueField(event, kCGScrollWheelEventDeltaAxis2);
        message.type = EventType::MouseWheel;
        message.a = static_cast<int32_t>(delta_y);
        message.b = static_cast<int32_t>(delta_x);
        SendMessage(state, message);
        return state->suppress_local ? nullptr : event;
    }

    if (type == kCGEventKeyDown || type == kCGEventKeyUp) {
        int64_t keycode = CGEventGetIntegerValueField(event, kCGKeyboardEventKeycode);
        bool down = (type == kCGEventKeyDown);
        message.type = EventType::Key;
        message.a = static_cast<int32_t>(keycode);
        message.b = down ? 1 : 0;
        SendMessage(state, message);
        return state->suppress_local ? nullptr : event;
    }

    if (type == kCGEventFlagsChanged) {
        int64_t keycode = CGEventGetIntegerValueField(event, kCGKeyboardEventKeycode);
        CGEventFlags mask = ModifierMaskForKeycode(keycode);
        if (mask != 0) {
            bool down = (CGEventGetFlags(event) & mask) != 0;
            message.type = EventType::Key;
            message.a = static_cast<int32_t>(keycode);
            message.b = down ? 1 : 0;
            SendMessage(state, message);
        }
        return state->suppress_local ? nullptr : event;
    }

    return event;
}

bool CheckAccessibilityTrusted() {
    const void* keys[] = {kAXTrustedCheckOptionPrompt};
    const void* values[] = {kCFBooleanTrue};
    CFDictionaryRef options = CFDictionaryCreate(kCFAllocatorDefault, keys, values, 1,
                                                 &kCFCopyStringDictionaryKeyCallBacks,
                                                 &kCFTypeDictionaryValueCallBacks);
    bool trusted = AXIsProcessTrustedWithOptions(options);
    if (options) {
        CFRelease(options);
    }
    return trusted;
}
} // namespace
} // namespace input_forwarder

int RunMacSender(const std::string& host, int port, bool suppress_local) {
    using namespace input_forwarder;

    if (!CheckAccessibilityTrusted()) {
        std::cerr << "Enable Accessibility and Input Monitoring for this app in macOS settings.\n";
    }

    TcpSocket socket;
    if (!CreateClient(host, port, socket)) {
        std::cerr << "Failed to connect to " << host << ":" << port << ".\n";
        return 1;
    }

    CGRect bounds = CGDisplayBounds(CGMainDisplayID());
    int32_t sender_width = static_cast<int32_t>(bounds.size.width);
    int32_t sender_height = static_cast<int32_t>(bounds.size.height);

    SenderState state{std::move(socket), suppress_local, sender_width, sender_height};
    CGEventMask mask = CGEventMaskBit(kCGEventMouseMoved) |
                       CGEventMaskBit(kCGEventLeftMouseDragged) |
                       CGEventMaskBit(kCGEventRightMouseDragged) |
                       CGEventMaskBit(kCGEventOtherMouseDragged) |
                       CGEventMaskBit(kCGEventLeftMouseDown) |
                       CGEventMaskBit(kCGEventLeftMouseUp) |
                       CGEventMaskBit(kCGEventRightMouseDown) |
                       CGEventMaskBit(kCGEventRightMouseUp) |
                       CGEventMaskBit(kCGEventOtherMouseDown) |
                       CGEventMaskBit(kCGEventOtherMouseUp) |
                       CGEventMaskBit(kCGEventScrollWheel) |
                       CGEventMaskBit(kCGEventKeyDown) |
                       CGEventMaskBit(kCGEventKeyUp) |
                       CGEventMaskBit(kCGEventFlagsChanged);

    CFMachPortRef tap = CGEventTapCreate(kCGSessionEventTap, kCGHeadInsertEventTap,
                                        kCGEventTapOptionDefault,
                                        mask, TapCallback, &state);
    if (!tap) {
        std::cerr << "Failed to create event tap.\n";
        return 1;
    }

    CFRunLoopSourceRef source = CFMachPortCreateRunLoopSource(kCFAllocatorDefault, tap, 0);
    if (!source) {
        std::cerr << "Failed to create run loop source.\n";
        CFRelease(tap);
        return 1;
    }

    CFRunLoopAddSource(CFRunLoopGetCurrent(), source, kCFRunLoopCommonModes);
    CGEventTapEnable(tap, true);
    std::cout << "Sending input to " << host << ":" << port << "...\n";
    CFRunLoopRun();

    CFRelease(source);
    CFRelease(tap);
    return 0;
}
