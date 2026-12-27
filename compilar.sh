#!/bin/bash
# Compila Pantallazos y su instalador en Linux (Ubuntu 24.04).
# Necesita: nsis g++-mingw-w64-x86-64-posix cmake nasm git
set -e
cd "$(dirname "$0")"
LJT="$PWD/build/libjpeg-turbo"
if [ ! -f "$LJT/b/libturbojpeg.a" ]; then
  git clone -q --depth 1 -b 3.0.4 https://github.com/libjpeg-turbo/libjpeg-turbo.git "$LJT"
  cmake -S "$LJT" -B "$LJT/b" -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=AMD64 \
    -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc-posix -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres \
    -DENABLE_SHARED=0 -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$LJT/out" >/dev/null
  make -C "$LJT/b" -j"$(nproc)" turbojpeg-static >/dev/null
fi
cd src
x86_64-w64-mingw32-windres app.rc -O coff -o ../build/app.res
x86_64-w64-mingw32-g++-posix -std=c++17 -O2 -Wall -municode -mwindows -static main.cpp ../build/app.res -o Pantallazos.exe \
  -I "$LJT/src" -I "$LJT" "$LJT/b/libturbojpeg.a" -lgdiplus -lwinhttp -lbcrypt -lole32 -loleaut32 -luuid -lwindowscodecs \
  -lshell32 -lshlwapi -ldwmapi -lwinmm -lshcore -lgdi32 -ladvapi32 -s
makensis -V2 instalador.nsi
mv Instalar-Pantallazos.exe ..
echo "Listo: Instalar-Pantallazos.exe"
