# DesktopPet · 暹罗猫

<img src="Assets/Siamese.png" alt="戴红项圈和金铃铛的蓝眼睛暹罗猫" width="200">

一只可以拖动的 macOS 桌宠。猫咪以 200 × 200 点的透明浮窗显示，默认在屏幕右下角。图像由 Blender 模型预先渲染，运行时使用 Swift 和 AppKit，无需安装 Blender。

## 在 Mac 上运行

需要 macOS 12 或更高版本，支持 Apple 芯片和 Intel。首次构建需要 Xcode 或 Apple 命令行工具。如果还没安装，在终端运行 `xcode-select --install`，按提示完成安装。

1. 解压项目，双击 `Run.command`。也可以在项目目录的终端执行 `bash Run.command`。
2. 按住猫咪用鼠标左键拖动，松开后它会留在当前位置。应用不显示 Dock 图标，右键点击猫咪并选择「退出桌宠」即可关闭。
3. 以后直接打开 `build/DesktopPet.app` 即可，也可以把它复制到「应用程序」文件夹。

修改代码后，先退出旧版本，再重新运行脚本。只构建不启动可运行 `bash Run.command --build-only`。脚本针对当前 Mac 编译并做本机临时签名。

## 验证拖动

在另一个应用处于前台时，分别从猫头、爪子和尾巴按下并拖动。确认第一次按下就能拖动，鼠标和抓取位置保持一致，松开后猫咪不再跟随。切换应用后确认猫咪仍可见，最后检查右键退出。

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
