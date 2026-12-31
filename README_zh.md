# 榴莲 OCR（durian-ocr）

[English](README.md) | **简体中文**

一款基于 **Qt + ncnn + PP-OCRv5 + CTranslate2** 的本地离线文字识别与翻译软件，支持 **Windows** 与 **Linux**。
所有识别、翻译与图片处理都在本机完成，不需要联网、不上传图片或文字。

[![CI](https://github.com/dependon/durian-ocr/actions/workflows/ci.yml/badge.svg)](https://github.com/dependon/durian-ocr/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/dependon/durian-ocr?label=release)](https://github.com/dependon/durian-ocr/releases/latest)
[![License](https://img.shields.io/badge/license-GPLv3-blue.svg)](LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%20%7C%20Linux-lightgrey)

## 功能亮点

- **本地离线 OCR**：基于 PP-OCRv5 mobile 检测/识别模型（ncnn 20261020 推理），单套识别模型同时支持简体中文、繁体中文、英文与日文，无需联网。
- **在图片上直接选字复制**：识别结果会叠加回原图，单击某行复制整行，拖选任意字符/跨行范围复制，支持 `Ctrl+C`、`Ctrl+A`、`Esc` 和右键菜单，复制后显示轻提示。
- **结果面板**：显示识别全文、行数与字数统计，一键复制全文、导出 TXT。
- **离线翻译（中 ↔ 英）**：内置 OPUS-MT 中英双向模型（CTranslate2 int8 + SentencePiece + OpenBLAS），在结果卡点击翻译按钮即可整篇翻译，并可在译文页返回原文对照。
- **自动语言识别**：翻译方向按识别文本自动判断（中文 → 英文 / 英文 → 中文），混合中英文文本按汉字数与英文词数加权判断；检测到日文、韩文等其他语言时会明确提示暂不支持，而不是用错模型硬翻。
- **双主题界面**：暖纸色浅色主题与深色主题一键切换，主题偏好自动保存；无边框圆角窗口 + 自绘标题栏。深色模式下会对原图叠加柔和暗色遮罩，避免白底图片在深色界面中刺眼（仅影响显示，不影响识别与导出）。
- **便捷的图片输入**：支持 PNG / JPG / JPEG / BMP / WEBP / GIF，支持拖拽图片、选择文件以及 `Ctrl+V` 直接粘贴剪贴板截图。
- **图片查看操作**：适应窗口、滚轮缩放、`Ctrl+=` / `Ctrl+-` 缩放、空白处拖动平移。
- **完整状态页**：空状态 / 识别中加载态 / 识别结果 / 无结果（未识别到文字）状态齐全。

## 界面预览

| 识别结果 · 浅色 | 识别结果 · 深色 |
|---|---|
| ![识别结果 浅色](doc/screenshots/01-ocr-light.png) | ![识别结果 深色](doc/screenshots/02-ocr-dark.png) |

| 在图片上选中并复制文字 | 无结果状态 |
|---|---|
| ![图片选字复制](doc/screenshots/03-select-copy.png) | ![无结果](doc/screenshots/09-no-result.png) |

| 离线翻译（中 → 英）· 浅色 | 离线翻译（中 → 英）· 深色 |
|---|---|
| ![翻译 浅色](doc/screenshots/04-translate-light.png) | ![翻译 深色](doc/screenshots/05-translate-dark.png) |

| 自动识别英文并翻译（英 → 中） | 空状态 · 浅色 |
|---|---|
| ![英译中](doc/screenshots/06-translate-en-zh.png) | ![空状态 浅色](doc/screenshots/07-empty-light.png) |

![空状态 深色](doc/screenshots/08-empty-dark.png)

## 下载与安装

前往 [Releases](https://github.com/dependon/durian-ocr/releases/latest) 下载最新版本（当前为 **v1.4.3**）：

| 平台 | 文件 | 说明 |
|---|---|---|
| Windows 10/11 x64 | `durian-ocr-windows-x64.zip`（约 175 MB） | 免安装绿色包，解压后运行 `durian-ocr.exe` |
| Linux x86_64 | `durian-ocr-linux-x86_64.AppImage`（约 188 MB） | glibc ≥ 2.17（manylinux2014 环境构建），`chmod +x` 后直接运行 |

> 发布包体积主要来自内置的离线翻译模型（中英双向各约 81 MB）；OCR 模型约 11 MB。
> 请保持 `assets/` 目录与可执行文件在同一级目录（压缩包、AppImage 内已按正确结构打包）。

### Windows

1. 解压 `durian-ocr-windows-x64.zip` 到任意目录。
2. 双击 `durian-ocr.exe` 打开主界面；也可以把图片拖到窗口、`Ctrl+V` 粘贴截图，或命令行执行 `durian-ocr.exe 图片路径` 直接识别。

### Linux

```bash
chmod +x durian-ocr-linux-x86_64.AppImage
./durian-ocr-linux-x86_64.AppImage            # 打开主界面
./durian-ocr-linux-x86_64.AppImage image.png  # 直接识别指定图片
```

## 使用说明

### 1. 打开图片与识别

- 点击「打开图片」，或把图片拖进窗口，或复制截图后按 `Ctrl+V`。
- 支持 PNG、JPG、JPEG、BMP、WEBP、GIF。
- 打开后自动在后台识别，右侧显示识别文本与行数/字数；左侧图片上会叠加可选择文字层。

### 2. 在图片上选中并复制文字

识别完成后，鼠标移到图片中的文字上会出现文本光标：

- **单击某一行**：复制整行文字；
- **按住拖动**：按字符范围或跨行选择，高亮显示并自动复制选中内容；
- `Ctrl+C` 复制选区，`Ctrl+A` 全选文字，`Esc` 取消选区；
- **右键菜单**：复制该行 / 复制选中文字 / 全选 / 复制全部文字；
- 底部 toast 会提示「已复制到剪贴板」；点击图片空白区域取消选区，空白处拖动仍为平移图片。

### 3. 结果面板操作

- 结果卡顶部显示行数与字数；点击「复制全文」复制全部结果，点击下载按钮导出为 TXT 文件。
- 点击地球图标「翻译」按钮进入离线翻译页。

### 4. 离线翻译与自动语言识别

- 点击结果卡顶部的翻译按钮，软件会**自动识别文本语言并选择翻译方向**：
  - 中文文本 → `简体中文 → English`；
  - 英文文本 → `English → 简体中文`；
  - 中英混合文本按汉字数与英文词数加权判断（例如 `请把 this file 打开` 判定为中文）；
  - 日文、韩文及其他语言文字会提示「当前离线翻译仅支持中文与英文」。
- 翻译完成后，译文页顶部显示本次翻译方向，可复制全文、导出 TXT，或点击「返回原文」回到识别结果。
- 翻译与识别均在本地完成，不会发送任何数据到网络。

### 5. 主题与语言

- 标题栏左侧月亮/太阳按钮切换浅色 / 深色主题，偏好会持久保存。
- 标题栏语言下拉框提供 简体中文 / 繁体中文 / English，用于界面与识别语言偏好（系统语言自动匹配默认值）；PP-OCRv5 识别模型本身已支持简中、繁中、英文与日文，切换语言无需重新加载模型。

### 6. 命令行参数

```text
durian-ocr.exe [image]      # 带图片路径则直接识别；不带参数打开主界面
durian-ocr.exe --help
durian-ocr.exe --version
```

## 技术架构

```
┌──────────────────────────── Qt Widgets UI ────────────────────────────┐
│  MainWindow / MainWidget / TitleBar / ImageView / ResultTextView      │
│  浅色·深色 QSS 主题 · 图上文字层 · 翻译页 · toast / 状态页             │
└───────────────┬───────────────────────────────────────┬───────────────┘
                │                                       │
        ┌───────▼────────┐                      ┌───────▼─────────────┐
        │  OCR（ncnn）   │                      │ 翻译（CTranslate2） │
        │ PP-OCRv5 det   │                      │ OPUS-MT zh_en/en_zh │
        │ PP-OCRv5 rec   │                      │ SentencePiece +     │
        │ 字典 18383 字  │                      │ OpenBLAS            │
        └────────────────┘                      └─────────────────────┘
```

- **OCR**：OpenCV 预处理 + ncnn 推理。检测输出文本框后按位置排序、透视裁剪，识别模型输入高 48px（动态宽度），CTC 解码输出文本，并映射回原图四边形坐标。
- **图上文字层**：`ImageView` 接收 `OcrTextLine{text, quad}`，自绘琥珀色选区并处理点击、拖选、键盘与右键菜单，复制结果通过信号交给主窗口 toast。
- **翻译**：`Translator` 单例加载中英双向 OPUS-MT 模型；`detectLanguage()` 通过 Unicode 文种统计识别语言并自动选方向；`translate()` 使用 CTranslate2 推理并用 SentencePiece 编解码。

### 模型与资源

| 路径 | 内容 | 体积（约） |
|---|---|---|
| `assets/model/PP_OCRv5_mobile_det.ncnn.{param,bin}` | PP-OCRv5 mobile 文字检测模型 | 2.4 MB |
| `assets/model/PP_OCRv5_mobile_rec.ncnn.{param,bin}` | PP-OCRv5 mobile 多语种识别模型 | 8.2 MB |
| `assets/dict/ppocrv5_dict.txt` | PP-OCRv5 字典（18383 项，通过 `resource.qrc` 内嵌） | 74 KB |
| `assets/translate/{zh_en,en_zh}/` | OPUS-MT 中英双向 CTranslate2 int8 模型 + SentencePiece | 各约 81 MB |

> 翻译模型体积较大，不进入 git 仓库，由 `scripts/fetch_translate_models.py` 在构建/打包前下载；发布包中已全部内置。

## 从源码构建

### 依赖

- **通用**：CMake ≥ 3.16、C++17 编译器、OpenMP、OpenBLAS（Linux 可用系统包 `libopenblas-dev` / `openblas-devel`，Windows 构建时自动下载预编译版）
- **Windows**：Visual Studio 2022（MSVC x64）、Qt 6.8.3 `msvc2022_64`、Python 3
- **Linux**：Qt 5.15+（或 Qt 6）开发包、`pkg-config`、OpenGL/X11/xcb 开发库，以及 `build3rdparty.sh` 所需的编译工具
- **翻译依赖**：CMake 会自动下载并编译 CTranslate2 4.9.5 与 SentencePiece 0.2.0（`cmake/DurianTranslate.cmake`），也可通过 `DURIAN_CT2_ROOT` / `DURIAN_OPENBLAS_ROOT` 指向本地构建

### 1. 准备翻译模型

```bash
python scripts/fetch_translate_models.py
# 如需镜像源：设置环境变量 DURIAN_HF_MIRROR 后重新执行
```

### 2. Windows（Qt 6 + MSVC）

```bat
set QT_DIR=C:\Qt\6.8.3\msvc2022_64
build_windows.bat
```

脚本会依次编译 ncnn、opencv-mobile（`opencv_world`）、主程序与单元测试，并运行 `windeployqt` 部署 Qt 运行库到 `build_win\bin\`。

产物：`build_win\bin\durian-ocr.exe`（同目录包含 Qt 运行库、OCR/翻译模型与 `assets`）。

### 3. Linux（Qt 5.15 / Qt 6）

```bash
bash build3rdparty.sh     # 编译 opencv_world + ncnn 到 3rdparty/*/build/install
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
```

常用 CMake 选项：

| 选项 | 默认 | 说明 |
|---|---|---|
| `DURIAN_BUILD_TESTS` | `ON` | 构建跨平台 Qt 单元测试（`durian-ocr-tests`） |
| `DURIAN_ENABLE_TRANSLATE` | `ON` | 编译离线翻译模块（CTranslate2 + SentencePiece） |
| `DURIAN_ENABLE_TRANSLATIONS` | `ON` | 生成 Qt 界面翻译（需要 LinguistTools，CI 打包时关闭） |
| `DURIAN_BUILD_3RDPARTY` | Linux `ON` / Windows `OFF` | 配置阶段调用 `build3rdparty.sh` |
| `DURIAN_GH_PROXY` | 空 | 下载第三方源码时可选的 GitHub 代理前缀 |

Linux AppImage（manylinux2014 / glibc 2.17）由 `.github/scripts/build_manylinux.sh` 在容器内构建：

```bash
docker run --rm --entrypoint /bin/bash \
  -v "$PWD:/src:ro" -v "$PWD/dist:/out" \
  -e HOST_UID="$(id -u)" -e HOST_GID="$(id -g)" \
  quay.io/pypa/manylinux2014_x86_64 /src/.github/scripts/build_manylinux.sh
```

## 测试

测试套件位于 `tests/unit/test_durian_ocr.cpp`（Qt Test，跨平台），当前共 **20 项**用例，覆盖：

- PP-OCRv5 检测/识别模型文件与内嵌字典检查、模型路径查找；
- 工具函数（目录/单文件遍历）；
- 系统语言检测；
- OCR 结构化结果（行数、四边形坐标合法性、图片范围、顶点顺序、关键字）；
- 旧接口 `getRecogitionResult` 与新接口一致性、语言切换；
- `ImageView` 文字层（点击复制整行、跨行拖选、字符级拖选、`Ctrl+A/C/Esc`、悬停/空白取消、缩放旋转后清理）；
- `MainWidget` 集成（打开图片 → 后台识别 → 结果 → 复制 toast）、空状态布局、主题切换、无结果状态；
- 翻译语言识别（中/英/日/韩/俄/数字符号、中英混合文本、自动方向提示）与离线翻译（中→英、英→中、自动方向、日文不支持报错）。

运行测试：

```powershell
# Windows（需把 Qt6 bin 加入 PATH）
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

## CI / CD 与发布

GitHub Actions 工作流 [`.github/workflows/ci.yml`](.github/workflows/ci.yml) 在 `master` 推送、`v*` 标签、PR 和手动触发时运行：

| Job | 环境 | 作用 | 产物 |
|---|---|---|---|
| `windows` | `windows-2022` + Qt 6.8.3 | 构建 ncnn/OpenCV/主程序 → 运行单元测试 → 打包 | `durian-ocr-windows-x64.zip` |
| `linux-test` | `ubuntu-22.04` + Qt 5 | 编译第三方库与测试目标 → `xvfb-run ctest` | 测试门禁 |
| `linux-appimage` | `manylinux2014_x86_64` 容器 | glibc 2.17 环境下编译并组装 AppImage，校验 GLIBC 符号 | `durian-ocr-linux-x86_64.AppImage` |
| `release` | 仅 `v*` 标签 | 收集两个产物并发布 GitHub Release（设为 Latest） | Release assets |

仓库同步：日常向 Gitee 仓库 `https://gitee.com/liuminghang/durian-ocr` 推送 `master` 后会自动同步到 GitHub 镜像 `https://github.com/dependon/durian-ocr` 并触发 CI。

## 项目结构

```
durian-ocr/
├── src/
│   ├── main.cpp / mainwindow.*     # 入口、无边框主窗口
│   ├── mainwidget.*                # 主界面：空状态/工作区、结果页、翻译页、复制导出
│   ├── titlebar.* / widgets.*      # 自绘标题栏、加载动画、点阵画布、拖放区、toast
│   ├── theme.* / icons.*           # 浅色/深色主题 token 与 QPainter 线性图标
│   ├── view/imageview.*            # 图片缩放平移 + 可交互 OCR 文字层
│   ├── resulttextview.*            # 结果文本视图
│   ├── paddleocr-ncnn/             # OCR 核心（PP-OCRv5 det/rec、后处理、透视裁剪）
│   ├── translate/                  # 离线翻译（CTranslate2 + SentencePiece + 自动语言识别）
│   └── service/                    # Linux D-Bus 适配（Windows 不编译）
├── assets/
│   ├── model/                      # PP-OCRv5 ncnn 模型
│   ├── dict/                       # PP-OCRv5 字典
│   ├── translate/                  # 离线翻译模型（构建前下载，不入库）
│   └── *.svg                       # 应用图标与界面图标
├── tests/unit/                     # Qt Test 单元测试
├── cmake/DurianTranslate.cmake     # CTranslate2/SentencePiece/OpenBLAS 自动依赖
├── scripts/fetch_translate_models.py
├── .github/workflows/ci.yml        # CI 与发布流水线
├── .github/scripts/build_manylinux.sh
├── doc/
│   ├── AI_CONTEXT.md               # 面向 AI / 开发者的架构、构建、测试约定
│   ├── design/ui-redesign.html     # 界面重做设计稿（浅色/深色 token）
│   └── screenshots/                # README 截图（最新版界面）
├── build_windows.bat / build3rdparty.sh / build.sh
├── CMakeLists.txt / resource.qrc / durian-ocr.desktop
└── debian/                         # Debian 打包配置
```

## 已知限制

- 离线翻译目前仅支持 **中文 ↔ 英文**；日文、韩文等其他语言会提示暂不支持（OCR 识别本身支持简中、繁中、英文、日文）。
- 由于内置中英双向翻译模型，安装包体积约 175~188 MB；暂未提供按需下载精简版。
- 尚未接入文本行方向分类模型，倒置或竖排文字可能需要先旋转图片再识别。
- 翻译为通用机器翻译，专业术语或代码类文本的译文质量有限。

## 第三方组件与许可证

| 组件 | 用途 | 许可证 |
|---|---|---|
| Qt | 界面与基础库 | LGPLv3 / GPLv3 |
| ncnn 20261020 | OCR 推理引擎 | BSD-3-Clause |
| OpenCV 4.5.4（opencv-mobile 选项） | 图像处理 | Apache-2.0 |
| PaddleOCR PP-OCRv5 模型 | 文字检测与识别 | Apache-2.0 |
| OpenBLAS | 矩阵计算 | BSD-3-Clause |
| CTranslate2 4.9.5 | 神经翻译推理 | MIT |
| SentencePiece 0.2.0 | 分词 | Apache-2.0 |
| OPUS-MT（Helsinki-NLP）中英模型 | 离线翻译模型 | CC-BY-4.0 |

本项目基于 Deepin OCR 移植与重构，采用 **GPLv3** 许可证，详见 [LICENSE](LICENSE)。

## 相关文档

- [README.md](README.md)：English README
- [doc/AI_CONTEXT.md](doc/AI_CONTEXT.md)：架构、接口、构建、单元测试与 CI 约定
- [doc/design/ui-redesign.html](doc/design/ui-redesign.html)：界面重做设计稿
- 仓库镜像：Gitee `https://gitee.com/liuminghang/durian-ocr` · GitHub `https://github.com/dependon/durian-ocr`
- 问题反馈：[GitHub Issues](https://github.com/dependon/durian-ocr/issues)
