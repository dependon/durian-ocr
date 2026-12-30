#!/bin/bash
# Build durian-ocr inside quay.io/pypa/manylinux2014_x86_64 (glibc 2.17)
# and produce a self-contained AppImage.
#
# Expected mounts:
#   /src  - repository checkout (read-only)
#   /out  - output directory on the host
set -euxo pipefail

# ---------- Toolchain ----------
# Prefer a devtoolset/gcc-toolset compiler when the image provides one.
for enable_script in /opt/rh/devtoolset-*/enable /opt/rh/gcc-toolset-*/enable; do
    if [ -f "$enable_script" ]; then
        # The enable scripts reference optional variables such as MANPATH and
        # break under `set -u`, so temporarily disable it while sourcing.
        set +u
        # shellcheck disable=SC1090
        source "$enable_script"
        set -u
        break
    fi
done
export CC=gcc
export CXX=g++
gcc --version
g++ --version

# ---------- Python tooling (cmake / aqtinstall) ----------
# /opt/python/cpXXX entries are symlinks to /opt/_internal/cpython-*, so test
# them directly (find does not descend into symlinked directories by default).
PYTHON=""
for ver in cp312-cp312 cp311-cp311 cp310-cp310 cp313-cp313 cp39-cp39; do
    for exe in "/opt/python/${ver}/bin/python3" "/opt/python/${ver}/bin/python"; do
        if [ -x "$exe" ]; then
            PYTHON="$exe"
            break 2
        fi
    done
done
if [ -z "$PYTHON" ]; then
    for candidate in /usr/local/bin/python3.12 /usr/local/bin/python3.11 \
            /usr/local/bin/python3.10 /usr/local/bin/python3 /usr/bin/python3; do
        if [ -x "$candidate" ]; then
            PYTHON="$candidate"
            break
        fi
    done
fi
echo "Using python: ${PYTHON:-<none>}"
[ -n "$PYTHON" ]
export PATH="$(dirname "$PYTHON"):$PATH"
"$PYTHON" -m pip install --upgrade pip
"$PYTHON" -m pip install "cmake<4" aqtinstall
cmake --version

# ---------- System libraries required by the Qt5 xcb/offscreen plugins ----------
yum install -y epel-release || true
yum install -y \
    pkgconfig make patch which file squashfs-tools \
    mesa-libGL-devel mesa-libEGL-devel \
    libX11-devel libXext-devel libXrender-devel libXi-devel \
    libSM libICE \
    libXcursor-devel libXrandr-devel libXfixes-devel \
    libXinerama-devel libXcomposite-devel libXdamage-devel \
    libxcb-devel xcb-util-devel xcb-util-image-devel xcb-util-keysyms-devel \
    xcb-util-renderutil-devel xcb-util-wm-devel \
    libxkbcommon-devel libxkbcommon-x11-devel \
    fontconfig-devel freetype-devel dbus-devel openblas-devel

# ---------- Qt 5.15.2 (built on RHEL/CentOS 7, glibc 2.17 compatible) ----------
QT_VERSION=5.15.2
QT_ROOT="/opt/Qt/${QT_VERSION}/gcc_64"
if [ ! -x "$QT_ROOT/bin/qmake" ]; then
    "$PYTHON" -m aqt install-qt linux desktop "$QT_VERSION" gcc_64 -O /opt/Qt
fi
test -f "$QT_ROOT/lib/libQt5Core.so.5"

# ---------- Copy sources into a writable directory ----------
rm -rf /work
mkdir -p /work
cp -a /src/. /work/
rm -rf /work/.git /work/build /work/build_win /work/build_app /work/AppDir /work/dist
cd /work

# ---------- Build third-party static libraries (OpenCV + ncnn) ----------
bash build3rdparty.sh

# ---------- Build durian-ocr ----------
set +e
(
cmake -S . -B build_app \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_PREFIX_PATH="$QT_ROOT" \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
    -DDURIAN_BUILD_3RDPARTY=OFF \
    -DDURIAN_BUILD_TESTS=OFF \
    -DDURIAN_ENABLE_TRANSLATIONS=OFF \
    -DQT_DEFAULT_MAJOR_VERSION=5 && \
cmake --build build_app -j"$(nproc)"
) 2>&1 | tee /tmp/build_app.log
build_code=${PIPESTATUS[0]}
set -e
if [ "$build_code" -ne 0 ]; then
    set +e
    errs=$(grep -nE "error:|CMake Error|FATAL|undefined reference|Failed|Error [0-9]" /tmp/build_app.log | tail -20)
    [ -n "$errs" ] || errs=$(tail -20 /tmp/build_app.log)
    printf '%s\n' "$errs" | sed 's/^/::error::/'
    set -e
    exit "$build_code"
fi

# ---------- Assemble AppDir ----------
APP_DIR=/work/AppDir
rm -rf "$APP_DIR"
mkdir -p "$APP_DIR/usr/lib/qt5/plugins"

DESTDIR="$APP_DIR" cmake --install build_app
test -x "$APP_DIR/usr/bin/durian-ocr"
test -f "$APP_DIR/usr/share/durian-ocr/model/PP_OCRv5_mobile_det.ncnn.bin"
test -f "$APP_DIR/usr/share/durian-ocr/model/PP_OCRv5_mobile_rec.ncnn.bin"
if [ -d /work/assets/translate ]; then
    cp -a /work/assets/translate "$APP_DIR/usr/share/durian-ocr/"
fi

# Root-level desktop file and icon required by the AppImage spec.
cp /work/durian-ocr.desktop "$APP_DIR/durian-ocr.desktop"
cp /work/assets/durian-ocr.svg "$APP_DIR/durian-ocr.svg"

# AppRun entry point.
cat > "$APP_DIR/AppRun" <<'APPRUN'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
export PATH="$HERE/usr/bin:$PATH"
export LD_LIBRARY_PATH="$HERE/usr/lib:$HERE/usr/lib/x86_64-linux-gnu:${LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$HERE/usr/lib/qt5/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="$HERE/usr/lib/qt5/plugins/platforms"
export XDG_DATA_DIRS="$HERE/usr/share:${XDG_DATA_DIRS}"
exec "$HERE/usr/bin/durian-ocr" "$@"
APPRUN
chmod +x "$APP_DIR/AppRun"

# Qt plugins (only the ones the application needs).
copy_plugin() {
    local subdir="$1"
    shift
    for name in "$@"; do
        if [ -f "$QT_ROOT/plugins/$subdir/$name" ]; then
            mkdir -p "$APP_DIR/usr/lib/qt5/plugins/$subdir"
            cp -L "$QT_ROOT/plugins/$subdir/$name" "$APP_DIR/usr/lib/qt5/plugins/$subdir/$name"
        fi
    done
}
copy_plugin platforms libqxcb.so libqoffscreen.so libqminimal.so
copy_plugin imageformats libqsvg.so libqico.so libqjpeg.so
copy_plugin iconengines libqsvgicon.so
copy_plugin platforminputcontexts libcomposeplatforminputcontextplugin.so libibusplatforminputcontextplugin.so
copy_plugin xcbglintegrations libqxcb-glx-integration.so libqxcb-egl-integration.so
test -f "$APP_DIR/usr/lib/qt5/plugins/platforms/libqxcb.so"

# Collect all non-core shared library dependencies into AppDir/usr/lib.
export LD_LIBRARY_PATH="$APP_DIR/usr/lib:$QT_ROOT/lib:${LD_LIBRARY_PATH:-}"

copy_dependencies() {
    local target="$1"
    local lib base missing
    missing="$(ldd "$target" 2>/dev/null | grep 'not found' || true)"
    if [ -n "$missing" ]; then
        echo "ERROR: unresolved dependencies for $target:" >&2
        echo "$missing" >&2
        exit 1
    fi
    while IFS= read -r lib; do
        [ -n "$lib" ] || continue
        [ -e "$lib" ] || continue
        base="$(basename "$lib")"
        case "$base" in
            libc.so.*|libm.so.*|libdl.so.*|libpthread.so.*|librt.so.*|libresolv.so.*|libutil.so.*|libnsl.so.*|libcrypt.so.*)
                continue ;;
            ld-linux*|linux-vdso*)
                continue ;;
            libstdc++.so.*|libgcc_s.so.*|libgomp.so.*)
                continue ;;
            libGL.so.*|libEGL.so.*|libGLX.so.*|libOpenGL.so.*|libGLdispatch.so.*|libdrm.so.*)
                continue ;;
        esac
        if [ ! -e "$APP_DIR/usr/lib/$base" ]; then
            cp -L "$lib" "$APP_DIR/usr/lib/$base"
            copy_dependencies "$APP_DIR/usr/lib/$base"
        fi
    done < <(ldd "$target" 2>/dev/null | awk '
        /=> \// { print $3 }
        /^[[:space:]]*\/.* \(0x/ { print $1 }
    ' | sort -u)
}

copy_dependencies "$APP_DIR/usr/bin/durian-ocr"
while IFS= read -r plugin; do
    copy_dependencies "$plugin"
done < <(find "$APP_DIR/usr/lib/qt5/plugins" -type f -name '*.so' | sort)

# Bundle the compiler runtime used to build the application (from devtoolset).
copy_runtime_lib() {
    local name="$1"
    local path
    path="$(g++ -print-file-name="$name" 2>/dev/null || true)"
    if [ -f "$path" ]; then
        cp -L "$path" "$APP_DIR/usr/lib/$name"
        return 0
    fi
    path="$(find /opt/rh -name "$name" 2>/dev/null | head -n 1 || true)"
    if [ -n "$path" ] && [ -f "$path" ]; then
        cp -L "$path" "$APP_DIR/usr/lib/$name"
        return 0
    fi
    return 1
}
copy_runtime_lib "libstdc++.so.6"
copy_runtime_lib "libgcc_s.so.1"
copy_runtime_lib "libgomp.so.1" || true
test -f "$APP_DIR/usr/lib/libstdc++.so.6"

# ---------- Smoke test ----------
QT_QPA_PLATFORM=offscreen "$APP_DIR/AppRun" --version

# ---------- Verify the maximum required glibc symbol version ----------
MAX_GLIBC="$(find "$APP_DIR" -type f \( -perm -111 -o -name '*.so*' \) -print0 \
    | xargs -0 -r objdump -T 2>/dev/null \
    | grep -oE 'GLIBC_[0-9]+\.[0-9]+' \
    | sort -Vu | tail -n 1 || true)"
echo "Maximum required glibc symbol version: ${MAX_GLIBC:-unknown}"
if [ -n "$MAX_GLIBC" ]; then
    NEWEST="$(printf '%s\n' "$MAX_GLIBC" "GLIBC_2.17" | sort -V | tail -n 1)"
    if [ "$NEWEST" != "GLIBC_2.17" ]; then
        echo "ERROR: AppDir requires $MAX_GLIBC which is newer than glibc 2.17" >&2
        exit 1
    fi
fi

# ---------- Create AppImage ----------
mkdir -p /out
OUTPUT="/out/durian-ocr-linux-x86_64.AppImage"
rm -f "$OUTPUT"

curl -fL --retry 3 -o /tmp/appimagetool-x86_64.AppImage \
    "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage"
chmod +x /tmp/appimagetool-x86_64.AppImage

# appimagetool is self-contained; extract-and-run avoids requiring FUSE in Docker.
rm -rf /tmp/squashfs-root
cd /tmp
/tmp/appimagetool-x86_64.AppImage --appimage-extract >/dev/null 2>&1 || true
if [ -x /tmp/squashfs-root/AppRun ]; then
    ARCH=x86_64 /tmp/squashfs-root/AppRun "$APP_DIR" "$OUTPUT"
else
    ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 /tmp/appimagetool-x86_64.AppImage "$APP_DIR" "$OUTPUT"
fi
test -s "$OUTPUT"

# ---------- Hand files back to the host runner user ----------
if [ -n "${HOST_UID:-}" ] && [ -n "${HOST_GID:-}" ]; then
    chown -R "${HOST_UID}:${HOST_GID}" /out
fi

echo "AppImage created: $OUTPUT"
ls -lh "$OUTPUT"
