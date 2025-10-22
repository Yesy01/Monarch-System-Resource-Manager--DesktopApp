# Monarch  – System Resource Manager

Monarch is a lightweight, cross‑platform system resource monitor built with **C++17** and **Qt6**. It visualizes real‑time CPU, memory, disk, and network activity, and offers a simple process viewer/manager. The project is designed to be educational and hackable—clean CMake, clear modules, and minimal external deps.

## Run the App (Executable)

A prebuilt executable can be found in the repository. Launch it directly (double‑click or run from a terminal). The file path to the executable can be found upin cloning the repository: 
- Commonly `../monarch/build/monarch`

## Edit / Build from Source (Developers)

**Prerequisites:** Git, CMake ≥ 3.20, a C++17 compiler, Qt6 (Core, Widgets, Charts).

**macOS (Homebrew):**
```bash
brew install qt cmake
git clone <repos-Url> monarch && cd monarch
cmake -S . -B build -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build -j
./build/monarch
```

**Ubuntu/Debian:**
```bash
sudo apt update && sudo apt install -y build-essential cmake qt6-base-dev qt6-charts-dev
git clone <repo-url> monarch && cd monarch
cmake -S . -B build
cmake --build build -j
./build/monarch
```

Qt Creator: *File → Open…* the project’s `CMakeLists.txt`, then Build/Run.

## Features
- Per‑core CPU usage charts
- Memory & swap tracking
- Disk and network throughput (aggregate; per‑device/interface where available)
- Process viewer (Applications/Background), search & sort
- Terminate and refresh actions
- Themes: System/Light/Dark
- Clean CMake + Qt6, macOS primary, Linux supported

## License & Support
License: MIT (or project license). Issues and questions via repository Issues.

## Documentation
See the full report: `Monarch_Documentation.pdf`
