# durian-ocr 项目说明（AI / 开发者上下文）

> 本文档面向前来阅读或修改本仓库的 AI 与开发者，记录仓库地址、同步方式、架构、构建、测试与 CI 打包约定。

## 1. 仓库地址与同步规则

- **Gitee（origin，日常提交目标）**：https://gitee.com/liuminghang/durian-ocr
- **GitHub（镜像 / Actions 打包）**：https://github.com/dependon/durian-ocr

**同步关系**：本地直接向 Gitee 的 `origin` 提交并推送后，Gitee 会自动同步到 GitHub 的 `https://github.com/dependon/durian-ocr`。因此日常不需要单独配置 GitHub remote，也不要漏推 Gitee。

约定：

```bash
git add <files>
git commit -m "feat/fix: ..."
git push origin master
```

- 每次完成功能或缺陷修复后都需要提交并推送，保证 GitHub 侧同步到最新代码，从而让 CI 运行。
- 默认主分支为 `master`。
- 不要提交本地构建产物（`build*/` 已在 `.gitignore` 忽略）、`.workbuddy/` 目录或临时测试文件。

## 2. 项目简介

durian-ocr 是一款基于 **Qt + ncnn + OpenCV** 的本地 OCR 软件（原 Deepin OCR 移植/重构版本），支持 Linux 与 Windows：

- 离线文字识别：PP-OCRv5 mobile 检测/识别模型（单套识别模型同时支持简体中文、繁体中文、英文、日文，ncnn 运行库为 20261020），模型位于 `assets/model/`（`PP_OCRv5_mobile_det.ncnn.param/.bin`、`PP_OCRv5_mobile_rec.ncnn.param/.bin`），字典 `assets/dict/ppocrv5_dict.txt` 通过 `resource.qrc` 内嵌资源加载。
- 图片叠加文字层复制：识别完成后，可直接在左侧图片上点击某行复制整行、拖选任意字符范围复制、`Ctrl+C` / `Ctrl+A`、右键菜单复制等。
- 右侧结果面板：显示纯文本识别结果，支持复制、导出 TXT。
- 语言选择：按系统界面语言默认选择语言，也可在界面下拉框切换（PP-OCRv5 单模型多语种，切换语言不再重新加载模型）。
- 离线翻译：结果卡翻译按钮整篇翻译（中→英 / 英→中），译文页可返回原文、复制/导出，翻译语言自动识别（`Translator::detectLanguage`）。
- 基础图片操作：自适应窗口/图片、滚轮缩放、`Ctrl+=` / `Ctrl+-`、空白处拖动平移、旋转图片。

## 3. 目录结构

```
durian-ocr/
├── CMakeLists.txt              # 顶层 CMake：Qt5/Qt6 探测、第三方库路径、测试开关
├── build3rdparty.sh            # Linux 下编译 ncnn + opencv-mobile 静态库
├── build_windows.bat           # Windows 一键构建：ncnn/opencv + 主程序 + windeployqt
├── src/
│   ├── main.cpp                # 入口：平台差异（Linux DBus / Windows 直接启动）
│   ├── mainwindow.*            # 无边框主窗口（1200×780，圆角/透明背景，窗口控制）
│   ├── mainwidget.*            # 主界面：标题栏 + 空状态/工作区切页、加载/结果/无结果、复制/导出/语言/主题
│   ├── titlebar.*              # 自绘标题栏：品牌/文件信息、主题切换、语言胶囊、打开图片、窗口控制
│   ├── widgets.*               # Spinner、点阵画布、空状态拖放区、DropArt、骨架占位
│   ├── theme.*                 # Light/Dark 设计 token、QSS 模板生成、QSettings(ui/theme) 持久化
│   ├── icons.*                 # QPainter 单色线性图标（不依赖 SVG 图片插件）
│   ├── view/imageview.*        # 图片视图：缩放、平移、旋转 + 可交互 OCR 文字层（琥珀高亮）
│   ├── resulttextview.*        # 结果显示/选择/手势相关
│   ├── paddleocr-ncnn/         # OCR 核心
│   │   ├── paddleocr.*         # PaddleOCRApp 单例：模型/字典加载、语言切换、识别接口
│   │   ├── details.*           # 检测+识别流程，返回文字与检测框
│   │   ├── postprocess_op.*    # 检测框后处理
│   │   └── utility.*           # 透视裁剪、目录遍历等工具
│   ├── translate/              # 离线翻译（CTranslate2 + SentencePiece，OPUS-MT 中英互译）
│   └── service/                # Linux D-Bus 适配（Windows 不编译）
├── tests/
│   ├── unit/                   # 跨平台 Qt Test 单元测试（当前主测试套件）
│   ├── testResource/test.png   # 测试图片
│   └── test_*.cpp              # 旧版 Linux gtest（保留，依赖 DTK/stub）
├── assets/                     # 模型 model/、字典 dict/、图标资源
├── resource.qrc                # 资源（含字典与图标）
├── durian-ocr.desktop          # Linux 桌面入口
├── .github/
│   ├── workflows/ci.yml        # GitHub Actions：测试 + Windows 打包 + Linux AppImage
│   └── scripts/build_manylinux.sh  # manylinux2014(glibc 2.17) 编译并生成 AppImage
├── README.md                   # English README（默认展示）
├── README_zh.md                # 中文 README
├── scripts/fetch_translate_models.py # 下载离线翻译模型（不入库）
└── doc/
    ├── AI_CONTEXT.md           # 本文件
    ├── design/ui-redesign.html # 界面重做设计稿（浅/深色 token）
    └── screenshots/            # README 最新版截图（01-ocr-light … 09-no-result）
```

## 4. 核心数据与接口

- `OcrTextLine`（`src/paddleocr-ncnn/paddleocr.h`）：`QString text` + `QPolygonF quad`（原图坐标系四点：左上、右上、右下、左下）。
- `PaddleOCRApp::getRecognitionLines(const QImage &)`：返回带坐标的识别行（新接口，图片文字层使用）。
- `PaddleOCRApp::getRecogitionResult(const QImage &)`：旧接口，返回拼接后的纯文本，内部复用新接口。
- `Details::runWithBoxes(const cv::Mat &)`：检测 + 识别，输出 `TextLineResult{box, text}`，过滤空识别行；`Details::run()` 保留兼容。
- 模型根目录由 `durianModelRootPath()` 查找，顺序：可执行文件同级 `assets/model` → `model` → 当前目录 `assets/model` → `../assets/model` → 安装目录 `../share/durian-ocr/model` → Linux `/usr/share/durian-ocr/model`。
- `Translator`（`src/translate/translator.*`）：完全离线的神经翻译（OPUS-MT zh↔en，CTranslate2 int8 + SentencePiece），方向按文本自动检测（Auto / ZhToEn / EnToZh；`Translator::detectLanguage` 用 Unicode 文种统计+中英混合词权重识别中/英/日/韩/其他，自动选中→英或英→中，日/韩/其他语言明确报错；`max_decoding_length` 随输入 token 数增长，上限 512），UI 入口在结果卡「翻译」按钮，译文页支持「返回原文」与复制/导出；模型从 `assets/translate/{zh_en,en_zh}` 加载，由 `scripts/fetch_translate_models.py` 在构建/打包时下载（不进 git）。注意：Marian/OPUS-MT 源输入必须以 `</s>` 结尾，否则输出会退化成重复词。
- 默认语言由 `PaddleOCRApp::getSystemLang()` 判断：优先 `QLocale::system().uiLanguages()`（不受 `LANG/LC_ALL` 干扰），`zh-Hans/zh-CN/zh-SG` → 简体，`zh-Hant/zh-TW/zh-HK/zh-MO` → 繁体，其余 → 英文。

## 5. 构建

### 5.1 Windows（MSVC + Qt6）

环境：Visual Studio 2022、Qt 6（如 `C:\Qt\6.8.3\msvc2022_64`）、CMake。

```bat
set QT_DIR=C:\Qt\6.8.3\msvc2022_64
build_windows.bat
```

脚本步骤：
1. 用 MSVC 静态编译 `3rdparty/ncnn`（`-DNCNN_VULKAN=OFF` 等）到 `3rdparty/ncnn/build_win/install`。
2. 用 opencv-mobile 精简选项编译 `opencv_world454.lib` 到 `3rdparty/opencv-4.5.4/build_win/install`。
3. CMake 配置并构建主程序与单元测试，产物在 `build_win/bin/durian-ocr.exe`，模型复制到 `build_win/bin/assets/model`。
4. `windeployqt` 部署 Qt 运行库。

运行：`build_win\bin\durian-ocr.exe`（控制界面）或 `build_win\bin\durian-ocr.exe 图片路径`（直接识别）。

### 5.2 Linux（Qt5，兼容 Qt6）

```bash
bash build3rdparty.sh     # 编译 opencv_world + ncnn 到 3rdparty/*/build/install
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build build -j$(nproc)
```

Linux 下主程序还会编译 `src/service/` 的 D-Bus 适配代码并链接 `Qt::DBus`。

常用 CMake 选项：

| 选项 | 默认 | 说明 |
|---|---|---|
| `DURIAN_BUILD_TESTS` | `ON` | 构建跨平台 Qt 单元测试（`durian-ocr-tests`） |
| `DURIAN_ENABLE_TRANSLATIONS` | `ON` | 生成 Qt 翻译（需要 LinguistTools；CI 打包时可关闭） |
| `DURIAN_BUILD_3RDPARTY` | Linux `ON` / Windows `OFF` | 配置阶段调用 `build3rdparty.sh` |
| `DOTEST` | `OFF` | 旧版 Linux gtest/DTK 测试（非跨平台） |

## 6. 单元测试

测试套件：`tests/unit/test_durian_ocr.cpp`，基于 **Qt Test**，可在 Windows(Qt6) 与 Linux(Qt5/Qt6) 运行，模型来自 `assets/model`（CMake 自动复制到测试工作目录 `tests/unit/assets/model`），测试图片为 `tests/testResource/test.png`。

覆盖内容：

1. 模型文件与路径：PP-OCRv5 det/rec 模型文件与内嵌字典存在。
2. `Utility::GetAllFiles` 目录/单文件遍历。
3. 系统语言检测返回值合法。
4. OCR 结构化结果：行数、四边形坐标合法性、图片范围、顶点顺序、关键字（是否满足/测试环境/amd64/PASS）。
5. 旧 `getRecogitionResult` 接口与新接口一致性。
6. 语言切换：简中/繁中/英文切换不报错，识别结果正常。
7. `ImageView` 文字层：
   - 单击整行复制；
   - 跨行拖选；
   - 单行内按字符拖选、跨行部分字符拖选；
   - `Ctrl+A` / `Ctrl+C` / `Esc`；
   - 悬停文本光标、空白恢复手型、点击空白取消选区；
   - 平移、缩放、旋转后清理文字层。
8. `MainWidget` / 界面：
   - 打开图片 → 后台识别 → 加载态 → 结果文本/图上文字层加载 → 复制全文并显示 toast；
   - 空状态布局（拖放区、打开/粘贴按钮、标题栏语言下拉 3 项、无图时隐藏打开按钮）；
   - 浅色 / 深色主题切换（QSS 颜色 token 校验、结果文本/卡片颜色随主题变化）；
   - 无结果状态（纯白图片 → 无结果页、0 行、复制禁用）。
9. 翻译相关：
   - 语言识别（中/英/日/韩/其他/数字符号、中英混合文本加权、方向自动选择与提示文案）；
   - 离线翻译中→英、英→中、Auto 自动方向、日文不支持时报错。

当前共 20 项测试（`Totals: 20 passed`，含 `testTranslationLanguageDetection` 与 `testOfflineTranslation`）。

运行方式（Windows）：

```powershell
$env:PATH = "C:\Qt\6.8.3\msvc2022_64\bin;$env:PATH"
ctest --test-dir build_win -C Release --output-on-failure
```

运行方式（Linux，带显示环境）：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DDURIAN_BUILD_3RDPARTY=OFF \
      -DDURIAN_ENABLE_TRANSLATIONS=OFF -DDURIAN_BUILD_TESTS=ON
cmake --build build --target durian-ocr-tests -j$(nproc)
xvfb-run -a ctest --test-dir build --output-on-failure
```

## 7. CI 与自动打包（GitHub Actions）

工作流：`.github/workflows/ci.yml`，在 push（master/main、v* 标签）、PR、手动触发时运行。

| Job | 运行环境 | 作用 | 产物 |
|---|---|---|---|
| `windows` | `windows-2022` | 安装 Qt 6.8.3 → `build_windows.bat` 构建（含 3rdparty）→ 运行 `ctest` → 打包 | `durian-ocr-windows-x64.zip`（`build_win/bin` 全量，含 Qt 运行库与模型） |
| `linux-test` | `ubuntu-22.04` | apt 安装 Qt5 → 编译 3rdparty → 构建 `durian-ocr-tests` → `xvfb-run ctest` | 无（仅测试门禁） |
| `linux-appimage` | `ubuntu-22.04` + Docker `quay.io/pypa/manylinux2014_x86_64` | 在 glibc 2.17 容器内编译 Qt 5.15.2 + 3rdparty + 主程序，组装 AppDir 并校验 GLIBC 符号 ≤ 2.17，用自包含 `appimagetool` 生成 AppImage | `durian-ocr-linux-x86_64.AppImage` |
| `release` | tag `v*` 时 | 下载上述两个产物并发布 GitHub Release | release assets |

Linux AppImage 兼容性说明：

- 编译环境是 `manylinux2014`（CentOS 7，glibc 2.17），Qt 使用 5.15.2 官方 `gcc_64` 包（同样兼容 glibc 2.17）。
- `.github/scripts/build_manylinux.sh` 会：
  - 用 yum 安装 X11/xcb/xkbcommon/fontconfig 等 GUI 依赖；
  - 编译 ncnn/opencv/主程序并 `DESTDIR` 安装到 AppDir；
  - 收集 Qt 所需库与插件（xcb/offscreen/svg 等），手动收集非 glibc 动态依赖并打包 devtoolset 的 `libstdc++/libgcc_s/libgomp`；
  - 用 `QT_QPA_PLATFORM=offscreen ... --version` 做冒烟测试；
  - 扫描 AppDir 内所有 ELF 的 `GLIBC_*` 符号版本，若超过 2.17 则构建失败；
  - 下载官方自包含 `appimagetool` 生成单文件 AppImage。由于 linuxdeploy 官方二进制依赖较新的 glibc，本流程不使用 linuxdeploy，而是在旧 glibc 容器中手工组装 AppDir。
- 3rdparty 在 CI 中通过 `actions/cache` 缓存（key 含 ncnn 版本标识 `ncnn20261020`、构建脚本与 opencv 选项/补丁哈希）。

## 8. 开发约定

- 功能/缺陷修复完成后：补充或更新 `tests/unit/test_durian_ocr.cpp` 中对应测试 → 本地跑通测试 → 提交并推送 `origin master`（Gitee），由其同步到 GitHub。
- 跨平台代码要求：Windows 不编译 D-Bus 代码，Linux 需要链接 `Qt::DBus`；路径使用 Qt API / `/` 或 Qt 路径处理，不要硬编码 `/usr/share`。
- 修改 OCR 相关接口时保持旧接口 `getRecogitionResult` 兼容；新功能优先使用 `OcrTextLine` 结构化结果。
- 模型文件、字典、测试图片属于仓库资源，改动需谨慎并同步更新测试。
- 界面设计稿：`doc/design/ui-redesign.html`（现状对照、设计 token、浅色/深色核心界面、空/加载/无结果/复制 toast 状态与 Qt 落地说明）。修改界面前先参照该稿的 token（浅色：暖纸底 `#F4F1EA`、卡片白、描边 `#E7E1D5`、墨色 `#221F1A`、榴莲琥珀 `#E8A419`；深色：背景 `#151411`、卡片 `#1D1B17`、描边 `#322E27`、正文 `#F3EFE6`、琥珀 `#F2B63C`）。
- 界面已按设计稿用 Qt Widgets + QSS 重做：无边框圆角窗口 + 自绘 48px 标题栏；内容区「原图卡片（缩放组/点阵画布/图上选字提示）+ 380px 结果卡片（标题、行数字数 chip、复制全文、导出、正文、状态脚）」；状态包含空状态拖放页、识别中（图片遮罩 + 结果骨架）、无结果页、窗口级复制 toast；浅色/深色共用同一结构，主题由 `theme.cpp` 的 token 生成 QSS，标题栏右侧主题按钮切换并用 `QSettings("ui/theme")` 持久化。`ImageView` 的文字层高亮为琥珀色，复制反馈通过 `ImageView::copyFeedback` 交给主窗口 toast；深色主题下 `CanvasPanel::applyTheme` 会调用 `ImageView::setDarkMode(true)`，在 `drawForeground` 中给原图叠一层黑色 55/255 暗色遮罩（仅显示效果，不影响识别/保存），避免白底图片刺眼。
- 修改 CI 打包脚本后，建议在本地用 Docker 运行 `build_manylinux.sh` 或在 PR 上观察 `linux-appimage` job 验证（需要可访问 Docker Hub / GitHub / PyPI）。
