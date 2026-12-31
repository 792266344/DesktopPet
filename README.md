# DesktopPet · 暹罗猫

<img src="Assets/Siamese.png" alt="戴红项圈和金铃铛的蓝眼睛暹罗猫" width="200">

一只可以拖动的 Windows 和 macOS 桌宠。猫咪以 200 × 200 逻辑像素的透明浮窗显示，默认在屏幕右下角。两个版本共用 Blender 预渲染的暹罗猫图片，运行时无需安装 Blender。

猫咪脚下有一块带小花的草地，左边放着粉色橡皮筋，右边放着绿色耳塞。两件玩具都可以用鼠标左键、触控板或 Windows 触屏按住约 0.35 秒，拖动瞄准后松开。短按、原地松开或拖回起点松开都可以取消。

## 弹绿色耳塞

按住耳塞，等白手套出现后朝目标拖动。绿点预览起始弧线，准星标记落点。拖动距离会放大 2.5 倍，最远可到当前显示器的四边。

松手后，耳塞沿抛物线飞出。小猫追上去，低头叼住耳塞，跑回原来的草地，再把它放回右边。追逐期间草地和橡皮筋留在原处，不能重复触发互动。

## 弹皮筋

长按皮筋，白手套会逐渐把它拉开。向左拖选画面左眼，向右拖选右眼，也可以直接拖向目标眼睛。粉色虚线会跟着选择更新。松手后，皮筋弹向选中的眼睛，小猫会眯起那只眼睛，快速眨几下再睁开。

按住猫咪本身仍能拖动，右键点击猫咪可退出。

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

长按皮筋，先向左再向右拖动，确认粉色虚线跟随切换。松开时只有最后选中的眼睛应该眨动。再直接拖到另一只眼睛松开，检查落点。短按或拖回原处松开不应触发动画。

## 验证弹耳塞

把猫咪拖到屏幕中间，再分别朝四角、左右和上下弹射。检查飞行轨迹是否为抛物线、落点与准星是否一致，叼回途中耳塞应随嘴部移动。归位后再次弹射，确认猫咪没有位置偏移，左侧皮筋仍能使用。Windows 可在项目根目录运行以下命令检查两端共用的运动逻辑。

```powershell
zig cc Tests/fetch.c -o build/test.exe
.\build\test.exe
```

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

`Assets/Interaction.png` 是 8 × 8 的透明图集，每格覆盖窗口左下方 160 × 160 逻辑像素。两端共用 `Sources/Interaction.h` 中的触摸范围和播放顺序。动画结束后计时器停止。

### 重新渲染追逐动作

```bash
blender -b --factory-startup --python-exit-code 1 -P Art/fetch.py
blender -b --factory-startup --python-exit-code 1 -P Art/toy.py
blender -b --factory-startup --python-exit-code 1 -P Art/ground.py
python3 Art/pack_fetch.py
```

四行四列的 `Assets/Fetch.png` 包含 8 帧奔跑、4 帧转身和 4 帧俯身动作。`Assets/Toy.png` 保存耳塞和白手套的两个姿势。`Assets/Ground.png` 是留在出发点的草地。如果调整猫咪的模型或姿势，把 `fetch.py` 输出的嘴部坐标同步到 `Sources/Fetch.h` 的 `petMouth` 数组。
