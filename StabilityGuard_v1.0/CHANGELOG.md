# Changelog

## 1.0.0 - diagnostic release candidate
- Corrected F4SE interface field order and use the official QueryInterface slot.
- Added F4SE Messaging Interface listener for game/save lifecycle events.
- Added periodic module presence audit and process/system memory telemetry.
- Added edge-triggered private-memory threshold warnings to avoid repeated warning spam.
- Added MCM settings page and default INI.
- Added Windows x64 CMake build script and read-only log collection helper.
- Explicitly documents features not implemented: true FPS, player movement, Cell transitions, Havok hooks, and automatic Havok repair.
- Not yet compiled or runtime-tested on Windows/Fallout 4; release candidate pending user-side build and test.
