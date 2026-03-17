# Input Forwarder (macOS to Windows)

This project captures macOS mouse/keyboard input and forwards it to a Windows machine for injection.

## Features

- macOS sender: captures mouse, scroll wheel, and keyboard (including modifiers).
- Windows receiver: injects mouse and keyboard events using `SendInput`.
- Simple TCP transport with a small binary protocol.

## Build

Use CMake with a Debug or Release build directory.

### Windows (receiver)

```
cmake -S . -B cmake-build-debug
cmake --build cmake-build-debug
```

### macOS (sender)

```
cmake -S . -B cmake-build-debug
cmake --build cmake-build-debug
```

## Run

1) On Windows, start the receiver:

```
cmake-build-debug\input_forwarder.exe --mode recv --port 5000
```

2) On macOS, start the sender and point it at the Windows IP:

```
./cmake-build-debug/input_forwarder --mode send --host <windows_ip> --port 5000
```

The sender suppresses local input handling by default. To let macOS handle the input too, add `--allow-local`.

## Permissions (macOS)

Grant the app both Accessibility and Input Monitoring permissions:

- System Settings -> Privacy & Security -> Accessibility
- System Settings -> Privacy & Security -> Input Monitoring

You may need to restart the app after granting permissions.

## Notes and limitations

- Key mapping covers common US-layout keys only. Some keys are ignored.
- Mouse coordinates are sent as absolute pixels; use similar display scale on both machines.
- Mouse moves are scaled to the Windows primary display using the macOS primary display size.
- The Windows receiver applies light smoothing to mouse moves to reduce visual stutter.
- Trackpad gestures are treated as mouse move + scroll only.

## Tests

A small protocol round-trip test is included:

```
cmake --build cmake-build-debug --target protocol_test
ctest --test-dir cmake-build-debug -R protocol_test
```
