# macOS before 26

Only what older Macs need done differently. They use everything else from `../macos`.

- `decimal.cpp`: reads decimal numbers. It takes the place of `src/core/decimal.cpp`, which
  uses a C++ function that Apple added in macOS 26.

`CMakeLists.txt` picks this folder by itself when building for a macOS before 26.
