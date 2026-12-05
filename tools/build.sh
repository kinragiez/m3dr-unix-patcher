#!/bin/sh
# Builds the patch DLLs and the downloadable patch file:
#   dist/m3dr-linux-patch.tar.gz          the patch (what m3dr-patcher downloads)
#   dist/m3dr-linux-patch.tar.gz.sha256   its checksum
#   dist/m3dr-patcher                     the patcher itself
# Needs the MinGW-w64 cross compiler (x86_64-w64-mingw32-gcc).
set -eu
cd "$(dirname "$0")/.."
CC="${CC:-x86_64-w64-mingw32-gcc}"
VERSION="$(sed -n 's/^PATCHER_VERSION="\(.*\)"/\1/p' m3dr-patcher)"
OUT=build/m3dr-linux-patch
# Same sources, same bytes: no build timestamp in the DLLs, so "is it up to
# date" checks can compare files.
REPRO="-Wl,--no-insert-timestamp"

rm -rf build dist
mkdir -p "$OUT/dlls" "$OUT/tv" "$OUT/tools" dist

# ncrypt.dll: Wine 11.23's dlls/ncrypt/main.c, unmodified, as a native DLL
# (the launcher needs NCryptImportKey with EC curve names; Wine 8.3 lacks it).
"$CC" -O2 -Wall -Wno-format -Wno-missing-prototypes -Isrc/ncrypt/shim -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 \
    -shared -static-libgcc -s $REPRO -o "$OUT/dlls/ncrypt.dll" \
    src/ncrypt/main.c src/ncrypt/stubs.c src/ncrypt/ncrypt.def -lbcrypt

# rebornmf.dll: TV video (backend switch, http/HLS, picture bridge, seeking)
# and the WASD fixes.
"$CC" -O2 -Wall -shared -s $REPRO -o "$OUT/dlls/rebornmf.dll" \
    src/rebornmf/rebornmf.c src/rebornmf/d3dbridge.c src/rebornmf/wasd.c src/rebornmf/rebornmf.def \
    -lmfplat -lmfuuid -lole32 -lwinhttp -luuid -ldxguid

cp tv/reborn_tv_helper.py "$OUT/tv/"
cp tools/m3dr_tool.py "$OUT/tools/"
cp manifest.json m3dr-patcher "$OUT/"
chmod +x "$OUT/m3dr-patcher" "$OUT/tv/reborn_tv_helper.py" "$OUT/tools/m3dr_tool.py"
echo "$VERSION" >"$OUT/VERSION"

tar --sort=name --owner=0 --group=0 --numeric-owner --mtime=@0 -C build -czf dist/m3dr-linux-patch.tar.gz m3dr-linux-patch
(cd dist && sha256sum m3dr-linux-patch.tar.gz >m3dr-linux-patch.tar.gz.sha256)
cp m3dr-patcher dist/
chmod +x dist/m3dr-patcher
echo "built patch $VERSION:"
ls -l "$OUT/dlls" dist
