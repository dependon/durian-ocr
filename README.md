# Durian OCR (durian-ocr)

**English** | [简体中文](README_zh.md)

A local, offline OCR and translation desktop app built with **Qt + ncnn + PP-OCRv5 + CTranslate2**, supporting **Windows** and **Linux**.
All recognition, translation and image processing run entirely on your machine — no network connection is required, and no images or text are ever uploaded.

[![CI](https://github.com/dependon/durian-ocr/actions/workflows/ci.yml/badge.svg)](https://github.com/dependon/durian-ocr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/dependon/durian-ocr?label=release)](https://github.com/dependon/durian-ocr/releases/latest)
[![License](https://img.shields.io/badge/license-GPLv3-blue.svg)](LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%20%7C%20Linux-lightgrey)

## Highlights

- **Offline OCR**: powered by PP-OCRv5 mobile detection/recognition models running on ncnn 20261020. A single recognition model handles Simplified Chinese, Traditional Chinese, English and Japanese — no internet needed.
- **Select and copy text directly on the image**: recognition results are overlaid back onto the original image. Click a line to copy the whole line, drag to select arbitrary characters or multiple lines, with `Ctrl+C`, `Ctrl+A`, `Esc` and a right-click menu. A subtle toast confirms each copy.
- **Result panel**: shows the full recognized text with line and character counts, one-click copy-all and TXT export.
- **Offline translation (Chinese ↔ English)**: bundled OPUS-MT bidirectional models (CTranslate2 int8 + SentencePiece + OpenBLAS). Click the translate button on the result card to translate the whole text, and switch back to the source text at any time.
- **Automatic language detection**: the translation direction is chosen automatically from the recognized text (Chinese → English / English → Chinese). Mixed Chinese–English text is scored by Chinese character count plus weighted English word count. When Japanese, Korean or other languages are detected, the app reports that they are unsupported instead of forcing the wrong model.
- **Dual themes**: warm-paper light theme and dark theme, switchable with one click and persisted automatically. Frameless rounded window with a custom-drawn title bar. In dark mode a soft dark overlay is drawn over the original image so white-background images are not glaring (display only — recognition and export are unaffected).
- **Flexible image input**: PNG / JPG / JPEG / BMP / WEBP / GIF, plus drag & drop, file picking and `Ctrl+V` clipboard paste.
- **Image viewing**: fit to window, mouse-wheel zoom, `Ctrl+=` / `Ctrl+-` zoom, drag on empty area to pan.
- **Complete state pages**: empty state / loading state / result / no-result state.

## Screenshots

| OCR result · light | OCR result · dark |
|---|---|
| ![OCR result light](doc/screenshots/01-ocr-light.png) | ![OCR result dark](doc/screenshots/02-ocr-dark.png) |

| Select and copy text on image | No-result state |
|---|---|
| ![Select and copy on image](doc/screenshots/03-select-copy.png) | ![No result](doc/screenshots/09-no-result.png) |

| Offline translation (zh → en) · light | Offline translation (zh → en) · dark |
|---|---|
| ![Translation light](doc/screenshots/04-translate-light.png) | ![Translation dark](doc/screenshots/05-translate-dark.png) |

| Auto-detected English → Chinese | Empty state · light |
|---|---|
| ![English to Chinese](doc/screenshots/06-translate-en-zh.png) | ![Empty state light](doc/screenshots/07-empty-light.png) |

![Empty state dark](doc/screenshots/08-empty-dark.png)

## Download and Installation

Get the latest build from [Releases](https://github.com/dependon/durian-ocr/releases/latest) (currently **v1.4.3**):

| Platform | File | Notes |
|---|---|---|
| Windows 10/11 x64 | `durian-ocr-windows-x64.zip` (about 175 MB) | Portable package — unzip and run `durian-ocr.exe` |
| Linux x86_64 | `durian-ocr-linux-x86_64.AppImage` (about 188 MB) | Built in a manylinux2014 environment (glibc ≥ 2.17); `chmod +x` and run |

> Most of the package size comes from the bundled offline translation models (about 81 MB per direction); the OCR models are about 11 MB.
> Keep the `assets/` directory next to the executable (the zip and AppImage are already laid out correctly).

### Windows

1. Unzip `durian-ocr-windows-x64.zip` to any directory.
2. Double-click `durian-ocr.exe` to open the main window. You can also drop an image onto the window, paste a screenshot with `Ctrl+V`, or run `durian-ocr.exe <image path>` from the command line to recognize it directly.

### Linux

```bash
chmod +x durian-ocr-linux-x86_64.AppImage
./durian-ocr-linux-x86_64.AppImage            # open the main window
./durian-ocr-linux-x86_64.AppImage image.png  # recognize the given image directly
```

## Usage

### 1. Open an image and run OCR

- Click "Open Image", drop an image into the window, or paste a screenshot with `Ctrl+V`.
- Supported formats: PNG, JPG, JPEG, BMP, WEBP, GIF.
- Recognition starts automatically in the background; the recognized text, line count and character count appear on the right, while a selectable text layer is overlaid on the image on the left.

### 2. Select and copy text on the image

After recognition, hovering over text in the image shows a text cursor:

- **Click a line**: copies the whole line;
- **Drag**: selects a character range or multiple lines, highlighted and copied automatically;
- `Ctrl+C` copies the selection, `Ctrl+A` selects all text, `Esc` clears the selection;
- **Right-click menu**: copy line / copy selection / select all / copy all text;
- A toast at the bottom shows "Copied to clipboard"; clicking an empty area clears the selection, and dragging on empty areas still pans the image.

### 3. Result panel actions

- The result card header shows line and character counts. Click "Copy all" to copy everything, or the download button to export a TXT file.
- Click the globe "Translate" button to open the offline translation page.

### 4. Offline translation and automatic language detection

- Clicking the translate button makes the app **detect the language and pick the direction automatically**:
  - Chinese text → `简体中文 → English`;
  - English text → `English → 简体中文`;
  - mixed Chinese–English text is weighted by Chinese character count and English word count (e.g. `请把 this file 打开` is treated as Chinese);
  - Japanese, Korean and other languages show "Offline translation currently supports Chinese and English only".
- When translation finishes, the translation page header shows the direction used; you can copy all, export TXT, or click "Back to original" to return to the recognition result.
- Both recognition and translation run locally — nothing is sent over the network.

### 5. Theme and language

- The moon/sun button on the title bar toggles light / dark theme; the preference is saved.
- The title bar language selector offers 简体中文 / 繁体中文 / English as a UI and recognition language preference (defaults to the system language). The PP-OCRv5 recognition model itself already supports Simplified Chinese, Traditional Chinese, English and Japanese, so switching languages does not reload any model.

### 6. Command line

```text
durian-ocr.exe [image]      # recognize the image directly, or open the main window without arguments
durian-ocr.exe --help
durian-ocr.exe --version
```

## Architecture

```
┌──────────────────────────── Qt Widgets UI ────────────────────────────┐
│  MainWindow / MainWidget / TitleBar / ImageView / ResultTextView      │
│  light/dark QSS themes · text layer on image · translation page ·     │
│  toast / state pages                                                  │
└───────────────┬───────────────────────────────────────┬───────────────┘
                │                                       │
        ┌───────▼────────┐                      ┌───────▼─────────────┐
        │  OCR (ncnn)    │                      │ Translation (CT2)   │
        │ PP-OCRv5 det   │                      │ OPUS-MT zh_en/en_zh │
        │ PP-OCRv5 rec   │                      │ SentencePiece +     │
        │ dict (18383)   │                      │ OpenBLAS            │
        └────────────────┘                      └─────────────────────┘
```

- **OCR**: OpenCV preprocessing + ncnn inference. Detected text boxes are sorted by position and perspective-cropped; the recognition model takes 48 px-high inputs with dynamic width and CTC-decoded output, mapped back to quadrilaterals in the original image.
- **Text layer on image**: `ImageView` receives `OcrTextLine{text, quad}`, draws amber selection highlights and handles clicks, drags, keyboard shortcuts and the context menu; copy feedback is emitted as a signal to the main window toast.
- **Translation**: the `Translator` singleton loads the bidirectional OPUS-MT models; `detectLanguage()` identifies the language from Unicode script statistics and chooses the direction; `translate()` runs CTranslate2 inference with SentencePiece tokenization.

### Models and resources

| Path | Content | Size (approx.) |
|---|---|---|
| `assets/model/PP_OCRv5_mobile_det.ncnn.{param,bin}` | PP-OCRv5 mobile text detection model | 2.4 MB |
| `assets/model/PP_OCRv5_mobile_rec.ncnn.{param,bin}` | PP-OCRv5 mobile multilingual recognition model | 8.2 MB |
| `assets/dict/ppocrv5_dict.txt` | PP-OCRv5 dictionary (18383 entries, embedded via `resource.qrc`) | 74 KB |
| `assets/translate/{zh_en,en_zh}/` | OPUS-MT Chinese–English CTranslate2 int8 models + SentencePiece | about 81 MB each |

> The translation models are large and not committed to git; `scripts/fetch_translate_models.py` downloads them before building/packaging. They are fully bundled in the release packages.

## Building from Source

### Dependencies

- **Common**: CMake ≥ 3.16, a C++17 compiler, OpenMP, OpenBLAS (on Linux use the system package `libopenblas-dev` / `openblas-devel`; on Windows a prebuilt version is downloaded automatically)
- **Windows**: Visual Studio 2022 (MSVC x64), Qt 6.8.3 `msvc2022_64`, Python 3
- **Linux**: Qt 5.15+ (or Qt 6) dev packages, `pkg-config`, OpenGL/X11/xcb dev libraries, and the toolchain required by `build3rdparty.sh`
- **Translation dependencies**: CMake downloads and builds CTranslate2 4.9.5 and SentencePiece 0.2.0 automatically (`cmake/DurianTranslate.cmake`); you can also point `DURIAN_CT2_ROOT` / `DURIAN_OPENBLAS_ROOT` to local builds

### 1. Prepare the translation models

```bash
python scripts/fetch_translate_models.py
# To use a mirror, set the DURIAN_HF_MIRROR environment variable and re-run
```

### 2. Windows (Qt 6 + MSVC)

```bat
set QT_DIR=C:\Qt\6.8.3\msvc2022_64
build_windows.bat
```

The script builds ncnn, opencv-mobile (`opencv_world`), the main application and the unit tests in order, then runs `windeployqt` to deploy Qt runtime libraries into `build_win\bin\`.

Output: `build_win\bin\durian-ocr.exe` (with Qt runtime, OCR/translation models and `assets` alongside).

### 3. Linux (Qt 5.15 / Qt 6)

```bash
bash build3rdparty.sh     # build opencv_world + ncnn into 3rdparty/*/build/install
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
```

Common CMake options:

| Option | Default | Description |
|---|---|---|
| `DURIAN_BUILD_TESTS` | `ON` | Build the cross-platform Qt unit tests (`durian-ocr-tests`) |
| `DURIAN_ENABLE_TRANSLATE` | `ON` | Build the offline translation module (CTranslate2 + SentencePiece) |
| `DURIAN_ENABLE_TRANSLATIONS` | `ON` | Generate Qt UI translations (requires LinguistTools; disabled in CI packaging) |
| `DURIAN_BUILD_3RDPARTY` | `ON` on Linux / `OFF` on Windows | Run `build3rdparty.sh` at configure time |
| `DURIAN_GH_PROXY` | empty | Optional GitHub proxy prefix when downloading third-party sources |

The Linux AppImage (manylinux2014 / glibc 2.17) is built inside a container by `.github/scripts/build_manylinux.sh`:

```bash
docker run --rm --entrypoint /bin/bash \
  -v "$PWD:/src:ro" -v "$PWD/dist:/out" \
  -e HOST_UID="$(id -u)" -e HOST_GID="$(id -g)" \
  quay.io/pypa/manylinux2014_x86_64 /src/.github/scripts/build_manylinux.sh
```

## Tests

The suite lives in `tests/unit/test_durian_ocr.cpp` (Qt Test, cross-platform) with **20** test cases covering:

- PP-OCRv5 detection/recognition model files and embedded dictionary checks, plus model path lookup;
- utility functions (directory / file traversal);
- system language detection;
- structured OCR results (line count, valid quadrilateral coordinates, image bounds, vertex order, keywords);
- consistency between the legacy `getRecogitionResult` API and the new API, and language switching;
- `ImageView` text layer (click to copy a line, cross-line drag, character-level drag, `Ctrl+A/C/Esc`, hover / blank-area cancel, cleanup after zoom and rotation);
- `MainWidget` integration (open image → background OCR → result → copy toast), empty-state layout, theme switching, no-result state;
- translation language detection (Chinese/English/Japanese/Korean/Russian/digits and symbols, mixed Chinese–English text, automatic direction hints) and offline translation (zh→en, en→zh, auto direction, error for unsupported Japanese).

Running the tests:

```powershell
# Windows (add Qt6 bin to PATH)
$env:PATH = "C:\Qt\6.8.3\msvc2022_64\bin;$env:PATH"
$env:QT_QPA_PLATFORM = "offscreen"
ctest --test-dir build_win -C Release --output-on-failure
```

```bash
# Linux
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DDURIAN_BUILD_TESTS=ON
cmake --build build --target durian-ocr-tests -j"$(nproc)"
xvfb-run -a ctest --test-dir build --output-on-failure
```

## CI / CD and Releases

The GitHub Actions workflow [`.github/workflows/ci.yml`](.github/workflows/ci.yml) runs on pushes to `master`, `v*` tags, pull requests and manual dispatch:

| Job | Environment | Purpose | Artifact |
|---|---|---|---|
| `windows` | `windows-2022` + Qt 6.8.3 | Build ncnn/OpenCV/app → run unit tests → package | `durian-ocr-windows-x64.zip` |
| `linux-test` | `ubuntu-22.04` + Qt 5 | Build third-party libs and test target → `xvfb-run ctest` | test gate |
| `linux-appimage` | `manylinux2014_x86_64` container | Build in glibc 2.17 environment, assemble AppImage, verify GLIBC symbols | `durian-ocr-linux-x86_64.AppImage` |
| `release` | `v*` tags only | Collect both artifacts and publish a GitHub Release (set as Latest) | Release assets |

Repository mirroring: pushes to `master` on Gitee `https://gitee.com/liuminghang/durian-ocr` are synced automatically to the GitHub mirror `https://github.com/dependon/durian-ocr`, which triggers CI.

## Project Structure

```
durian-ocr/
├── src/
│   ├── main.cpp / mainwindow.*     # entry point, frameless main window
│   ├── mainwidget.*                # main UI: empty state / workspace, result page, translation page, copy/export
│   ├── titlebar.* / widgets.*      # custom title bar, spinner, dot-grid canvas, drop area, toast
│   ├── theme.* / icons.*           # light/dark theme tokens and QPainter line icons
│   ├── view/imageview.*            # image zoom/pan + interactive OCR text layer
│   ├── resulttextview.*            # result text view
│   ├── paddleocr-ncnn/             # OCR core (PP-OCRv5 det/rec, post-processing, perspective crop)
│   ├── translate/                  # offline translation (CTranslate2 + SentencePiece + language detection)
│   └── service/                    # Linux D-Bus adaptor (not built on Windows)
├── assets/
│   ├── model/                      # PP-OCRv5 ncnn models
│   ├── dict/                       # PP-OCRv5 dictionary
│   ├── translate/                  # offline translation models (downloaded before build, not in git)
│   └── *.svg                       # application and UI icons
├── tests/unit/                     # Qt Test unit tests
├── cmake/DurianTranslate.cmake     # automatic CTranslate2/SentencePiece/OpenBLAS dependencies
├── scripts/fetch_translate_models.py
├── .github/workflows/ci.yml        # CI and release pipeline
├── .github/scripts/build_manylinux.sh
├── doc/
│   ├── AI_CONTEXT.md               # architecture, build and test conventions for AI/developers
│   ├── design/ui-redesign.html     # UI redesign spec (light/dark tokens)
│   └── screenshots/                # README screenshots (latest UI)
├── README.md                       # English README (this file)
├── README_zh.md                    # Chinese README
├── build_windows.bat / build3rdparty.sh / build.sh
├── CMakeLists.txt / resource.qrc / durian-ocr.desktop
└── debian/                         # Debian packaging configuration
```

## Known Limitations

- Offline translation currently supports **Chinese ↔ English** only; Japanese, Korean and other languages report "unsupported" (OCR itself supports Simplified Chinese, Traditional Chinese, English and Japanese).
- Because both translation models are bundled, the installer is about 175–188 MB; there is no lightweight on-demand download edition yet.
- No text-line orientation classifier yet — upside-down or vertical text may need the image rotated first.
- Translation is general-purpose machine translation; terminology and code-heavy text may translate imperfectly.

## Third-party Components and Licenses

| Component | Purpose | License |
|---|---|---|
| Qt | UI and base libraries | LGPLv3 / GPLv3 |
| ncnn 20261020 | OCR inference engine | BSD-3-Clause |
| OpenCV 4.5.4 (opencv-mobile options) | Image processing | Apache-2.0 |
| PaddleOCR PP-OCRv5 models | Text detection and recognition | Apache-2.0 |
| OpenBLAS | Matrix computation | BSD-3-Clause |
| CTranslate2 4.9.5 | Neural translation inference | MIT |
| SentencePiece 0.2.0 | Tokenization | Apache-2.0 |
| OPUS-MT (Helsinki-NLP) Chinese–English models | Offline translation models | CC-BY-4.0 |

This project is ported and refactored from Deepin OCR and is licensed under **GPLv3** — see [LICENSE](LICENSE).

## Documentation

- [README_zh.md](README_zh.md): Chinese README
- [doc/AI_CONTEXT.md](doc/AI_CONTEXT.md): architecture, interfaces, build, unit tests and CI conventions
- [doc/design/ui-redesign.html](doc/design/ui-redesign.html): UI redesign spec
- Mirrors: Gitee `https://gitee.com/liuminghang/durian-ocr` · GitHub `https://github.com/dependon/durian-ocr`
- Feedback: [GitHub Issues](https://github.com/dependon/durian-ocr/issues)
