# 构建与验证

## 公共依赖

仓库根目录执行 `python3 tools/deps.py`。建议 Python 3.12，兼容已包含 tarfile 安全过滤器的新版 Python 3.10。脚本下载并校验三个固定版本的依赖，放入被 Git 忽略的 vendor。一次准备后可用于所有平台。运行时不访问下载地址。

## Ubuntu

建议在目标发行版本地编译。需要 C++20、Qt 6.2+、CMake 3.22+、Ninja、Perl、Python。

```sh
sudo apt install build-essential cmake ninja-build perl python3 qt6-base-dev qt6-qpa-plugins libqt6svg6 libsecret-tools
python3 tools/deps.py
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4 --target Near pair_test chat_test recovery_test discovery_test group_test
ctest --test-dir build --output-on-failure
./build/Near
./tools/deb.sh
```

无需界面时配置 -DNEAR_DESKTOP=OFF。大文件测试要有 3 GiB 以上临时空间，执行 `cmake --build build --target bulk_test && (cd build && ./bulk_test)`。测试用固定回环端口 43995–43997，不并发运行多套测试。NEAR_HOME 可以为桌面测试指定独立绝对目录。

本次测试包使用 Debian 构建机与 Ubuntu Jammy 的 Qt 6.2.4 开发文件和运行库，静态链接 C++ 运行时，用 tools/jammy_compat.c 将较新工具链的 C23 整数解析、扫描和随机函数适配到旧 glibc。原生 Ubuntu 构建不需要该文件。

## Android

先运行公共依赖脚本，再用 Android Studio 打开 apps/android。需要 JDK 17、Gradle 8.11.1、AGP 8.9.1、Android SDK 35、NDK 27.2.12479018 和 CMake。工程未提交 Gradle Wrapper，可在 apps/android 执行 `gradle :app:assembleDebug`。开发时 ARM64 和 x86_64 两个 ABI 均有配置。发布还需持久保管自己的签名密钥。

交付的 ARM64 测试包通过 NDK CMake、Kotlin 2.1.20 命令行编译器和 D8 8.9.35、SDK Build Tools 35 的 aapt2、zipalign、apksigner 构建。完整 Gradle 路径未在本环境运行。测试签名私钥不在仓库。

## Windows

建议 Qt 6.8.2、与 Qt 匹配的 64 位 MSVC 或 LLVM-MinGW 工具链、CMake、Ninja、Perl、NASM 和 Python 3.12。在对应编译器环境中执行以下命令。用实际 Qt 路径替换示例。

```powershell
python tools/deps.py
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.8.2/msvc2022_64
cmake --build build --target Near
windeployqt --release build/Near.exe
```

跨平台测试包使用 LLVM-MinGW 19 和 Qt 6.8.2 LLVM-MinGW x64。跨编译时关闭了 BoringSSL 的汇编优化，性能需单独测试。原生构建优先启用汇编优化。
