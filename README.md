# DesktopPet · 暹罗猫

<img src="Assets/Siamese.png" alt="戴红项圈和金铃铛的蓝眼睛暹罗猫" width="200">

一只可以拖动的 Windows 和 macOS 桌宠。猫咪以 200 × 200 逻辑像素的透明浮窗显示，默认在屏幕右下角。两个版本共用 Blender 预渲染的暹罗猫图片，运行时无需安装 Blender。

## 弹皮筋

点击猫咪左下角的粉色皮筋，白手套会拉开皮筋再松手。皮筋碰到眼皮后，猫咪会眯起那只眼睛，快速眨几下再睁开。一次约 2.75 秒，结束后可再次点击。

| 操作 | 目标（以画面为准） |
| --- | --- |
| 直接点击皮筋 | 第一次是左眼，之后左右交替 |
| 按住 Shift 点击 | 左眼 |
| 按住 Alt（Mac 上是 Option）点击 | 右眼 |

点击皮筋不会拖动窗口。按住猫咪本身仍能拖动，右键点击猫咪可退出。

## 在 Windows 上运行

支持 Windows 10（1703 或更高版本）和 Windows 11 的 x64 系统。

- **已有可执行文件**　双击 `DesktopPet.exe`。图片已内置，可单独复制到其他文件夹，无需安装运行库。
- **从源码构建**　下载 [Zig 0.14.1](https://ziglang.org/download/#release-0.14.1) 的 Windows x86_64 版本，解压并将 `zig.exe` 所在目录加入 `PATH`。在项目根目录双击 `Run.cmd`，首次编译可能需要几分钟。之后可以直接运行 `build\DesktopPet.exe`。
- **只构建**　在项目根目录的 PowerShell 或命令提示符中运行 `.\Run.cmd --build-only`。再次构建前，请先退出旧版本。

按住猫咪用鼠标左键拖动，松开后停在原处。透明区域可以点击下方窗口。应用不显示任务栏图标，右键点击猫咪，选择「退出桌宠」（非中文系统显示「Exit DesktopPet」）。

Windows 版使用 Win32 分层窗口和 Windows Imaging Component。修改造型后，重新构建会嵌入新的 `Assets/Siamese.png`，文件图标由 `Assets/Siamese.ico` 单独提供。

## 在 Mac 上运行

需要 macOS 12 或更高版本，支持 Apple 芯片和 Intel。首次构建需要 Xcode 或 Apple 命令行工具。如果还没安装，在终端运行 `xcode-select --install`，按提示完成安装。

1. 解压项目，双击 `Run.command`。也可以在项目目录的终端执行 `bash Run.command`。
2. 按住猫咪用鼠标左键拖动，松开后它会留在当前位置。应用不显示 Dock 图标，右键点击猫咪并选择「退出桌宠」即可关闭。
3. 以后直接打开 `build/DesktopPet.app` 即可，也可以把它复制到「应用程序」文件夹。

修改代码后，先退出旧版本，再重新运行脚本。只构建不启动可运行 `bash Run.command --build-only`。脚本针对当前 Mac 编译并做本机临时签名。

## 验证拖动

在另一个应用处于前台时，分别从猫头、爪子和尾巴按下并拖动。确认第一次按下就能拖动，鼠标和抓取位置保持一致，松开后猫咪不再跟随。切换应用后确认猫咪仍可见，最后检查右键退出。

## 验证弹皮筋

连续播放两次，检查两边的手套动作和皮筋落点。只有目标眼睛应该眨动。动画中再次点击皮筋不应重启动画，结束后猫咪和按钮应恢复原样。再分别试用两个快捷键，并在动画期间拖动猫咪，检查窗口没有跳回原位。

## 重新生成模型和图片（可选）

用 Blender 4.3 在项目根目录执行以下命令，会生成可编辑的场景并更新 `Assets/Siamese.png`。macOS 上如果终端找不到 `blender`，可使用 `/Applications/Blender.app/Contents/MacOS/Blender`。

```bash
mkdir -p build
BLEND="$PWD/build/Siamese.blend" blender -b --factory-startup --python-exit-code 1 -P Art/siamese.py
```

调整造型时，可用较低采样和分辨率预览，保留应用原图。

```bash
mkdir -p build
SAMPLES=8 SIZE=512 OUTPUT="$PWD/build/preview.png" blender -b --factory-startup --python-exit-code 1 -P Art/siamese.py
```

### 重新渲染互动动画

以下命令在项目根目录执行。前两步使用 Blender 4.3 自带的 Python，最后一步需要安装 Pillow 和 NumPy 的 Python 3。正常构建应用直接使用仓库中的图集。

```bash
blender -b --factory-startup --python-exit-code 1 -P Art/eyelids.py
blender -b --factory-startup --python-exit-code 1 -P Art/elastic.py
python3 Art/pack_interaction.py
```

`Assets/Interaction.png` 是 8 × 8 的透明图集，每格覆盖窗口左下方 160 × 160 逻辑像素。两端共用 `Sources/Interaction.h` 中的按钮范围和播放顺序。动画结束后计时器停止。
