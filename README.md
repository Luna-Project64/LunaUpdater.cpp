# LunaU

Updater for [Luna's Project64](https://github.com/Luna-Project64/Luna-Project64). It downloads the latest GitHub release and installs it over the folder `LunaU.exe` is in.

Luna starts it as `LunaU.exe <path> v<current version>`. Without a version it always offers the latest release.

## Build

Visual Studio:

    cmake -B build -A Win32
    cmake --build build --config MinSizeRel

MinGW on Linux:

    cmake -B build -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_C_COMPILER=i686-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=i686-w64-mingw32-g++ -DCMAKE_RC_COMPILER=i686-w64-mingw32-windres -DCMAKE_BUILD_TYPE=MinSizeRel
    cmake --build build

Linux, with the SDK of dows in `/opt/dows`:

    cmake -S linux -B build
    cmake --build build

`LunaU` and `LunaU.res` belong next to `Project64`. On Linux the releases of [Luna-Project64_Linux](https://github.com/Luna-Project64/Luna-Project64_Linux) are used.
