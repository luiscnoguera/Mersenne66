#!/usr/bin/env bash
# Run from MSYS2 UCRT64. Builds native engines without gwnum.
set -euo pipefail
cd -- "$(dirname -- "$0")"
if [[ ${MSYSTEM:-} != UCRT64 ]]; then echo 'Use the MSYS2 UCRT64 terminal (x86-64).'; exit 1; fi
# Avoid -march=native so binaries can run on other x64 PCs.
make -B -j4 EXEEXT=.exe CC=gcc CFLAGS='-O3 -march=x86-64 -mtune=generic -flto -std=c11 -Wall -Wextra' all fft
mkdir -p dist/Windows/examples dist/Windows/licenses
cp mersenne66.exe mersenne66_fft.exe README.md LICENSE NOTICE CITATION.cff gui.py dist/Windows/
cp examples/*.cert dist/Windows/examples/
# Recursively copy the toolchain DLLs actually used by the binary.
# Operating system DLLs are not redistributed.
shopt -s nullglob
queue=(mersenne66.exe mersenne66_fft.exe)
for ((i=0;i<${#queue[@]};i++)); do
    while IFS= read -r dll; do
        if [[ -f /ucrt64/bin/$dll && ! -f dist/Windows/$dll ]]; then
            cp "/ucrt64/bin/$dll" dist/Windows/
            queue+=("dist/Windows/$dll")
        fi
    done < <(objdump -p "${queue[i]}" | awk '/DLL Name:/ {print $3}')
done
pacman -Q > dist/Windows/msys2_versions.txt
for pkg in mingw-w64-ucrt-x86_64-gmp mingw-w64-ucrt-x86_64-fftw mingw-w64-ucrt-x86_64-zlib mingw-w64-ucrt-x86_64-gcc-libs mingw-w64-ucrt-x86_64-libwinpthread; do
    [[ -d /ucrt64/share/licenses/$pkg ]] && cp -r "/ucrt64/share/licenses/$pkg" dist/Windows/licenses/ || true
done
# Test distributable engines against the included example.
(cd dist/Windows; ./mersenne66.exe verify examples/M127.mpn.cert --fresh; ./mersenne66_fft.exe benchmark 3217 100 --threads 2; rm -f examples/*.vckp)
printf 'Native engines ready in dist/Windows. Package the GUI with PyInstaller if desired.\n'
