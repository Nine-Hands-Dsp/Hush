#!/bin/bash
# ===================================================================
#  Hush (NINE HANDS | DSP) - compilation locale macOS (binaire universel arm64 + x86_64)
#  Meme chaine que le build GitHub : CMake + Xcode, JUCE 8.0.15
#  Prerequis : Xcode (ou ses outils en ligne de commande), CMake 3.22+, Git
#  Option : ./build_macos.sh install  -> copie aussi le .vst3 dans ~/Library/Audio/Plug-Ins/VST3
# ===================================================================
set -e
cd "$(dirname "$0")"

command -v cmake >/dev/null || { echo "[Hush] CMake introuvable (brew install cmake)"; exit 1; }
command -v git   >/dev/null || { echo "[Hush] Git introuvable (xcode-select --install)"; exit 1; }

echo "[Hush] Configuration..."
cmake -B build-mac -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"

echo "[Hush] Compilation (Release)..."
cmake --build build-mac --config Release --parallel

OUT="build-mac/Hush_artefacts/Release/VST3/Hush.vst3"
[ -d "$OUT" ] || { echo "[Hush] Plugin introuvable apres la compilation"; exit 1; }

# signature ad hoc (sinon macOS peut refuser de charger le plugin)
codesign --force --deep --sign - "$OUT" || true

mkdir -p dist
rm -rf dist/Hush.vst3
cp -R "$OUT" dist/
echo "[Hush] OK : dist/Hush.vst3"

if [ "$1" = "install" ]; then
    mkdir -p "$HOME/Library/Audio/Plug-Ins/VST3"
    rm -rf "$HOME/Library/Audio/Plug-Ins/VST3/Hush.vst3"
    cp -R "$OUT" "$HOME/Library/Audio/Plug-Ins/VST3/"
    xattr -dr com.apple.quarantine "$HOME/Library/Audio/Plug-Ins/VST3/Hush.vst3" 2>/dev/null || true
    echo "[Hush] Installe dans ~/Library/Audio/Plug-Ins/VST3"
fi
