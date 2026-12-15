# 从源码构建

## 公共依赖

仓库根目录执行 `python3 tools/deps.py`。建议 Python 3.12，兼容已包含 tarfile 安全过滤器的新版 Python 3.10。脚本下载并校验三个固定版本的依赖，放入被 Git 忽略的 vendor。一次准备后可用于所有平台。运行时不访问下载地址。

## Ubuntu

建议在目标发行版本地编译。需要 C++20、Qt 6.2+、CMake 3.22+、Ninja、Perl、Python。

```sh
sudo apt install build-essential cmake ninja-build perl python3 qt6-base-dev qt6-qpa-plugins qt6-gtk-platformtheme libqt6svg6 libsecret-tools
python3 tools/deps.py
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4 --target Near pair_test chat_test recovery_test discovery_test group_test
ctest --test-dir build --output-on-failure
bash tools/deb.sh
```

无需界面时配置 -DNEAR_DESKTOP=OFF。大文件测试要有 3 GiB 以上临时空间，执行 `cmake --build build --target bulk_test && (cd build && ./bulk_test)`。测试用固定回环端口 43995–43997，不并发运行多套测试。NEAR_HOME 可以为桌面测试指定独立绝对目录。

生成的安装包为 `build/Near-Ubuntu-amd64.deb`。运行自动发现测试前，确认测试端口未被其他实例占用。桌面冒烟测试可在虚拟显示中执行，以下命令只使用新建的临时数据目录。

```sh
python3 - <<'PYTHON'
import os, subprocess, tempfile
with tempfile.TemporaryDirectory() as home:
    env = dict(os.environ, NEAR_HOME=home, QT_QPA_PLATFORM="offscreen")
    subprocess.run(["./build/Near", "--smoke"], env=env, check=True, timeout=15)
PYTHON
```

## Android

先运行公共依赖脚本，再用 Android Studio 打开 apps/android。需要 JDK 17、Gradle 8.11.1、AGP 8.9.1、Android SDK 35、NDK 27.2.12479018 和 CMake。工程未提交 Gradle Wrapper，可在 apps/android 执行 `gradle :app:assembleDebug`。开发时 ARM64 和 x86_64 两个 ABI 均有配置。发布还需持久保管自己的签名密钥。

工程包名为 `dev.near.chat`。覆盖安装前确认签名和目标设备，保管好原有签名密钥。调试签名和已安装包不一致时不要卸载覆盖。当前实测构建路径见[验证记录](results.md)。

## Windows

建议 Qt 6.8.2、与 Qt 匹配的 64 位 MSVC 或 LLVM-MinGW 工具链、CMake、Ninja、Perl、NASM 和 Python 3.12。在对应编译器环境中执行以下命令。用实际 Qt 路径替换示例。

```powershell
python tools/deps.py
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.8.2/msvc2022_64
cmake --build build --target Near
windeployqt --release build/Near.exe
```

部署时保留 Qt 平台及 SVG 图像插件。Windows 需单独验证启动、凭据、文件引用和系统托盘。
