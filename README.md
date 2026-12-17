# C8JH Virtual Lab ｜ 计算机组成原理虚拟实验箱

## 下载与运行

### Windows 64 位（x64）

**[下载 Windows 免安装版](https://github.com/hellocheng37/C8JHVirtualLab/releases/download/v0.1.0/C8JHVirtualLab-Windows-x64.zip)**

1. 右键点击下载的 ZIP，选择「全部解压」。
2. 打开解压后的 `C8JHVirtualLab` 文件夹，双击 `C8JHVirtualLab.exe`。

请保留解压后的目录结构。运行库、插件和指导书已随程序打包。

### macOS Apple Silicon（ARM64）

**[下载 Mac 免安装版](https://github.com/hellocheng37/C8JHVirtualLab/releases/download/v0.1.0/C8JHVirtualLab-macOS-arm64.zip)**

适用于 Apple M 系列芯片和 macOS 13 或更新版本。

1. 在访达中双击下载的 ZIP，解压出 `C8JHVirtualLab.app`。
2. 将 App 拖入「应用程序」文件夹，双击打开。Qt 运行库已内置。
3. 如果首次启动被拦截，确认文件来自本项目的发布页后，在「系统设置 → 隐私与安全性」点击「仍要打开」。此版本使用临时签名，尚未经过 Apple 公证。[Apple 官方说明](https://support.apple.com/zh-cn/guide/mac-help/mh40616/mac)

两份程序包都列在 [v0.1.0 发布页](https://github.com/hellocheng37/C8JHVirtualLab/releases/tag/v0.1.0) 的 **Assets** 中。GitHub 自动生成的 `Source code` 压缩包供开发者编译使用。

## 第一次做实验

C8JH Virtual Lab 参照 DVCC-C8JH 实物实验箱绘制面板，适合在上机前练习接线、拨码和读数。应用内置器件手册和操作知识册，可离线查阅。

从左侧进入 **实验中心**，选择 **8 位算术逻辑运算 → 读取 DR1 (35H)**，点击 **演示完整流程**。当黄色框标出「手动脉冲」时暂停，观察右侧局部放大图。用「上一步」和「执行下一步」对照 T4 脉冲前后的 DR1，检查它是否锁存了 35H。

![实验中心演示手动脉冲与寄存器装载](docs/Experiment_Pulse.png)

想自己操作时，点击顶部的「在硬件面板检查」。滚轮可以放大面板，拖动空白处可以平移。单击芯片可以查看工作状态和信号说明。红色重置按钮会清除实验写入、操作历史和标注。

![硬件面板与实时实验工作台](docs/Physical_Panel_Preview.png)

## 实验与工具

| 实验 | 观察重点 |
| --- | --- |
| 8 位算术逻辑运算 | 写入 DR1、DR2，切换 74LS181 功能码并读回结果 |
| 带进位的 8 位运算 | 用 T4 锁存进位，观察 CY 反馈 |
| 16 位算术逻辑运算 | 连接高位排线，核对高低字节和级联进位 |
| 移位运算器 | 对比循环移位与带进位移位 |
| 静态存储器 | 在 44H 地址写入 66H，再读回验证 |
| 微控制器 | 观察取指、执行和跳转，跟踪 IN、ADD、STA、OUT、JMP |

六项实验共提供 16 种数据配置。可在数据通路、微码编辑器、存储器、逻辑分析仪和调试器中继续跟踪实验状态。部分扩展器件仅展示接线位置与用途，具体仿真范围见[操作面板说明](docs/Physical_Panel.md)。

## 从源码构建

项目使用 C++20、CMake 和 Qt 6 Widgets / Concurrent。使用 CMake 预设需要 CMake 3.25 或更高版本。

```sh
git clone https://github.com/hellocheng37/C8JHVirtualLab.git
cd C8JHVirtualLab
```

### Windows

已验证的构建环境为 Visual Studio 2022（含 MSVC 和 Windows SDK）与 Qt 6.8.3（MSVC x64）。

在 PowerShell 中将以下示例路径换成本机的安装位置，再运行构建脚本。脚本会编译程序并运行核心回归测试。

```powershell
$env:C8JH_VS_ROOT = 'C:\Program Files\Microsoft Visual Studio\2022\Community'
$env:C8JH_QT_ROOT = 'C:\Qt\6.8.3\msvc2022_64'
$env:C8JH_DEPS_ROOT = Join-Path $PWD 'build'
$env:C8JH_BUILD_ROOT = $env:C8JH_DEPS_ROOT
.\tools\build_windows.cmd
```

生成的程序位于 `build\windows-x64\C8JHVirtualLab.exe`。

### macOS

在 Apple Silicon Mac 上使用 Xcode 命令行工具、CMake 3.24 或更新版本和 Qt 6.8.3。将示例中的 Qt 路径替换为本机的安装位置。

```sh
cmake -S . -B build/macos-arm64 \
  -DCMAKE_PREFIX_PATH="$HOME/Qt/6.8.3/macos" \
  -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build/macos-arm64 --parallel 3
ctest --test-dir build/macos-arm64 --output-on-failure
open build/macos-arm64/C8JHVirtualLab.app
```

GitHub Actions 中的 [Build Apple Silicon](.github/workflows/apple.yml) 提供可手动运行的构建、测试和 ZIP 打包流程。

参考仓库 [DvccSimulationEnvironment](https://github.com/HarleyEhrich/DvccSimulationEnvironment) 以可选 Git 子模块保存，运行 `git submodule update --init` 可取回对应版本。芯片资料的厂商与来源见[离线资料目录](assets/help/library.json)。

## 作者与使用说明

作者 **[XvChenCheng](https://space.bilibili.com/698197394)**

- B 站 UID　[698197394](https://space.bilibili.com/698197394)
- 作者邮箱　[hellocheng46@gmail.com](mailto:hellocheng46@gmail.com)

**非盈利开源教学项目，杜绝二次贩卖销售**

项目中的第三方资料、参考代码与运行库归各自权利人所有，适用各自的许可条款。
