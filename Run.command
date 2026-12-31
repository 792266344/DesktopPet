#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"

if [[ "$(uname -s)" != Darwin ]]; then
    echo "DesktopPet 需要在 macOS 上构建和运行。" >&2
    exit 1
fi
if ! xcrun --find swiftc >/dev/null 2>&1; then
    echo "请先在终端运行 xcode-select --install，安装完成后重新运行。" >&2
    exit 1
fi

app="$PWD/build/DesktopPet.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
xcrun --sdk macosx swiftc -O -target "$(uname -m)-apple-macosx12.0" \
    -import-objc-header Sources/Interaction.h Sources/main.swift -o "$app/Contents/MacOS/DesktopPet"
cp -X Sources/Info.plist "$app/Contents/"
cp -X Assets/Siamese.png Assets/Interaction.png Assets/Fetch.png Assets/Toy.png Assets/Ground.png "$app/Contents/Resources/"
codesign --force --sign - "$app"
codesign --verify --strict "$app"
echo "构建完成 $app"
if [[ "${1:-}" != --build-only ]]; then
    open "$app"
fi
