#include "win_inject.h"

#include "net.h"
#include "protocol.h"

#include <Windows.h>
#include <iostream>

namespace input_forwarder {
namespace {
struct SenderBounds {
    int32_t width = 0;
    int32_t height = 0;
};

struct MouseSmoother {
    bool initialized = false;
    double x = 0.0;
    double y = 0.0;
};

uint16_t MapMacKeycodeToVk(int32_t keycode) {
    switch (keycode) {
        case 0: return 'A';
        case 1: return 'S';
        case 2: return 'D';
        case 3: return 'F';
        case 4: return 'H';
        case 5: return 'G';
        case 6: return 'Z';
        case 7: return 'X';
        case 8: return 'C';
        case 9: return 'V';
        case 11: return 'B';
        case 12: return 'Q';
        case 13: return 'W';
        case 14: return 'E';
        case 15: return 'R';
        case 16: return 'Y';
        case 17: return 'T';
        case 18: return '1';
        case 19: return '2';
        case 20: return '3';
        case 21: return '4';
        case 22: return '6';
        case 23: return '5';
        case 24: return VK_OEM_PLUS;
        case 25: return '9';
        case 26: return '7';
        case 27: return VK_OEM_MINUS;
        case 28: return '8';
        case 29: return '0';
        case 30: return VK_OEM_6;
        case 31: return 'O';
        case 32: return 'U';
        case 33: return VK_OEM_4;
        case 34: return 'I';
        case 35: return 'P';
        case 36: return VK_RETURN;
        case 37: return 'L';
        case 38: return 'J';
        case 39: return VK_OEM_7;
        case 40: return 'K';
        case 41: return VK_OEM_1;
        case 42: return VK_OEM_5;
        case 43: return VK_OEM_COMMA;
        case 44: return VK_OEM_2;
        case 45: return 'N';
        case 46: return 'M';
        case 47: return VK_OEM_PERIOD;
        case 48: return VK_TAB;
        case 49: return VK_SPACE;
        case 50: return VK_OEM_3;
        case 51: return VK_BACK;
        case 53: return VK_ESCAPE;
        case 55: return VK_LWIN;
        case 56: return VK_LSHIFT;
        case 57: return VK_CAPITAL;
        case 58: return VK_LMENU;
        case 59: return VK_LCONTROL;
        case 60: return VK_RSHIFT;
        case 61: return VK_RMENU;
        case 62: return VK_RCONTROL;
        default: return 0;
    }
}

int32_t ClampInt32(int32_t value, int32_t min_value, int32_t max_value) {
    if (max_value < min_value) {
        return value;
    }
    if (value < min_value) {
        return min_value;
    }
    if (value > max_value) {
        return max_value;
    }
    return value;
}

int32_t ScaleCoord(int32_t value, int32_t sender_size, int32_t receiver_size) {
    if (sender_size <= 1 || receiver_size <= 1) {
        return value;
    }
    double scaled = (static_cast<double>(value) * (receiver_size - 1)) / (sender_size - 1);
    if (scaled < 0.0) {
        scaled = 0.0;
    }
    double max_value = static_cast<double>(receiver_size - 1);
    if (scaled > max_value) {
        scaled = max_value;
    }
    return static_cast<int32_t>(scaled + 0.5);
}

POINT SmoothMove(MouseSmoother& smoother, int32_t target_x, int32_t target_y) {
    constexpr double kAlpha = 0.35;
    if (!smoother.initialized) {
        smoother.x = static_cast<double>(target_x);
        smoother.y = static_cast<double>(target_y);
        smoother.initialized = true;
    } else {
        smoother.x = smoother.x + kAlpha * (static_cast<double>(target_x) - smoother.x);
        smoother.y = smoother.y + kAlpha * (static_cast<double>(target_y) - smoother.y);
    }
    POINT out{};
    out.x = static_cast<LONG>(smoother.x + 0.5);
    out.y = static_cast<LONG>(smoother.y + 0.5);
    return out;
}

void InjectMouseMove(int32_t x, int32_t y, const SenderBounds& sender_bounds, MouseSmoother& smoother) {
    int32_t screen_w = GetSystemMetrics(SM_CXSCREEN);
    int32_t screen_h = GetSystemMetrics(SM_CYSCREEN);

    int32_t mapped_x = x;
    int32_t mapped_y = y;
    if (sender_bounds.width > 0 && sender_bounds.height > 0 &&
        screen_w > 0 && screen_h > 0) {
        mapped_x = ScaleCoord(x, sender_bounds.width, screen_w);
        mapped_y = ScaleCoord(y, sender_bounds.height, screen_h);
    }

    if (screen_w > 0 && screen_h > 0) {
        mapped_x = ClampInt32(mapped_x, 0, screen_w - 1);
        mapped_y = ClampInt32(mapped_y, 0, screen_h - 1);
    }

    POINT smoothed = SmoothMove(smoother, mapped_x, mapped_y);
    SetCursorPos(smoothed.x, smoothed.y);
}

void InjectMouseButton(int32_t button, int32_t down) {
    DWORD flag = 0;
    if (button == 0) {
        flag = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
    } else if (button == 1) {
        flag = down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP;
    } else if (button == 2) {
        flag = down ? MOUSEEVENTF_MIDDLEDOWN : MOUSEEVENTF_MIDDLEUP;
    } else {
        return;
    }
    INPUT input{};
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = flag;
    SendInput(1, &input, sizeof(INPUT));
}

void InjectMouseWheel(int32_t delta_y, int32_t delta_x) {
    if (delta_y != 0) {
        INPUT input{};
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = MOUSEEVENTF_WHEEL;
        input.mi.mouseData = static_cast<DWORD>(delta_y * WHEEL_DELTA);
        SendInput(1, &input, sizeof(INPUT));
    }
    if (delta_x != 0) {
        INPUT input{};
        input.type = INPUT_MOUSE;
        input.mi.dwFlags = MOUSEEVENTF_HWHEEL;
        input.mi.mouseData = static_cast<DWORD>(delta_x * WHEEL_DELTA);
        SendInput(1, &input, sizeof(INPUT));
    }
}

void InjectKey(int32_t keycode, int32_t down) {
    uint16_t vk = MapMacKeycodeToVk(keycode);
    if (vk == 0) {
        return;
    }
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = vk;
    input.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
    SendInput(1, &input, sizeof(INPUT));
}
} // namespace
} // namespace input_forwarder

int RunWindowsReceiver(int port) {
    using namespace input_forwarder;

    TcpSocket server;
    if (!CreateServer(port, server)) {
        std::cerr << "Failed to listen on port " << port << ".\n";
        return 1;
    }

    std::cout << "Waiting for macOS sender on port " << port << "...\n";
    TcpSocket client;
    if (!AcceptClient(server, client)) {
        std::cerr << "Failed to accept connection.\n";
        return 1;
    }

    std::cout << "Connected. Injecting input...\n";
    uint8_t buffer[kMessageSize] = {};
    InputMessage message;
    SenderBounds sender_bounds;
    MouseSmoother smoother;
    while (client.RecvAll(buffer, kMessageSize)) {
        if (!DecodeMessage(buffer, message)) {
            continue;
        }
        switch (message.type) {
            case EventType::MouseMove:
                if (message.c > 0 && message.d > 0) {
                    sender_bounds.width = message.c;
                    sender_bounds.height = message.d;
                }
                InjectMouseMove(message.a, message.b, sender_bounds, smoother);
                break;
            case EventType::MouseButton:
                InjectMouseButton(message.a, message.b);
                break;
            case EventType::MouseWheel:
                InjectMouseWheel(message.a, message.b);
                break;
            case EventType::Key:
                InjectKey(message.a, message.b);
                break;
            default:
                break;
        }
    }

    std::cerr << "Connection closed.\n";
    return 0;
}
