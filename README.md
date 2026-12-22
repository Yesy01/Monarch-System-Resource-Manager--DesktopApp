# Monarch – System Resource Manager

Monarch is a C++17 and Qt 6 desktop monitor for macOS. It shows CPU, memory, disk and network activity alongside the processes running on your machine.

Sarthak Rathi and I built Monarch for a course project. I worked on the performance charts, process controls, macOS network metrics and Qt tests.

[Project report](Final_project_report_Monarch.pdf) · [v1.0.0 release](https://github.com/Yesy01/Monarch-System-Resource-Manager--DesktopApp/releases/tag/Monarch_Release_v1.0.0)

The release contains a standalone executable. To build the macOS app bundle against your installed Qt libraries, follow the steps below.

## Build and run on macOS

Use a C++17 compiler, CMake 3.21 or later and Qt 6.5 or later with Core, Widgets, Charts and Test. With Homebrew and the Xcode command line tools installed, run

```bash
brew install qt cmake
git clone https://github.com/Yesy01/Monarch-System-Resource-Manager--DesktopApp.git monarch
cd monarch
cmake -S . -B build -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build -j 4
open build/monarch.app
```

In Qt Creator, open `CMakeLists.txt` and select a macOS Qt kit.

The repository includes a Linux adapter, but the current CMake target does not compile that file. Linux support is unverified.

## Tests

The default build enables `ENABLE_TESTS`. Run the CPU usage and exponential moving average tests from the repository root.

```bash
./build/tests/test_cpu_math
```

CTest registers this executable as `cpu_math`. Its current command passes `-platform offscreen`, which the app-less Qt test runner rejects with Qt 6.9.3. Running the executable directly avoids that argument.

## Features
- Per‑core CPU usage charts
- Memory & swap tracking
- Disk and network throughput (aggregate; per‑device/interface where available)
- Process viewer (Applications/Background), search & sort
- Terminate and refresh actions
- Themes: System/Light/Dark
