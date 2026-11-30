#!/usr/bin/env bash
# Run locally in Ubuntu/WSL2. No third-party source is downloaded by this script.
set -euo pipefail
cd -- "$(dirname -- "$0")"
JOBS=${JOBS:-4}
MODE=${1:-standard}
case "$MODE" in standard|gwnum) ;; *) echo 'Usage: bash setup_wsl.sh [standard|gwnum] [Prime95 source root]'; exit 2;; esac
if [[ "$MODE" == gwnum ]]; then
    GWROOT=${2:-/mnt/c/Prime95}
    if [[ $# -lt 2 && -t 0 ]]; then
        read -r -p "Prime95 source root [$GWROOT]: " input
        GWROOT=${input:-$GWROOT}
    fi
    # Accept an ordinary Windows drive-letter path as well as a Linux path.
    if [[ "$GWROOT" =~ ^[A-Za-z]: ]]; then GWROOT=$(wslpath -u "$GWROOT"); fi
    GWROOT=$(realpath -m -- "$GWROOT")
    if [[ "$GWROOT" =~ [[:space:]] ]]; then echo 'Use a Prime95 source path without spaces (e.g. C:\Prime95).'; exit 2; fi
    if [[ ! -f "$GWROOT/gwnum/gwnum.h" ]]; then
        echo "Missing $GWROOT/gwnum/gwnum.h. Extract the official Prime95 source package first. The prime95.exe binary alone is insufficient."
        echo 'https://www.mersenne.org/download/'
        exit 2
    fi
fi
printf 'Installing Ubuntu build dependencies (sudo may request your password).\n'
sudo apt-get update
sudo apt-get install -y build-essential libgmp-dev zlib1g-dev libfftw3-dev libsqlite3-dev python3 python3-tk m4 nasm
make -j"$JOBS" all fft
if [[ "$MODE" == gwnum ]]; then
    if [[ ! -f "$GWROOT/gwnum/gwnum.a" ]]; then
        if [[ -f "$GWROOT/gwnum/make64" ]]; then
            make -C "$GWROOT/gwnum" -f make64 -j"$JOBS" gwnum.a
        elif [[ -f "$GWROOT/gwnum/Makefile" || -f "$GWROOT/gwnum/makefile" ]]; then
            make -C "$GWROOT/gwnum" -j"$JOBS" gwnum.a
        else
            echo 'No supported gwnum makefile found. Follow the build documentation for your Prime95 release.'; exit 2
        fi
    else
        echo "Using existing archive: $GWROOT/gwnum/gwnum.a"
    fi
    make -B -j"$JOBS" gwnum GWROOT="$GWROOT"
    echo 'Testing gwnum against exact GMP. This can take a minute or more on some systems.'
    /usr/bin/python3 test_gwnum.py
fi
/usr/bin/python3 test_v12.py
/usr/bin/python3 test_v13.py
printf '\nBuild and smoke tests completed. Run Open_Mersenne66.bat or /usr/bin/python3 gui.py.\n'
