/*
 * 跨平台单元测试：覆盖 OCR 核心、模型/工具函数、图片文字选择层与主界面集成。
 * 使用 Qt Test，可在 Linux（Qt5/Qt6）与 Windows（Qt6）下运行。
 */
#include <QtTest>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScopedPointer>
#include <QScrollBar>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QToolButton>
#include <QWidget>

#include "mainwidget.h"
#include "resulttextview.h"
#include "view/imageview.h"
#include "paddleocr-ncnn/details.h"
#include "paddleocr-ncnn/paddleocr.h"
#include "paddleocr-ncnn/utility.h"

namespace {

const int kOcrTimeoutMs = 60000;

QString testImagePath()
{
    return QString::fromUtf8(DURIAN_SOURCE_DIR) + QStringLiteral("/tests/testResource/test.png");
}

void sendMouseEvent(QWidget *target, QEvent::Type type, const QPointF &localPos,
                    Qt::MouseButton button, Qt::MouseButtons buttons)
{
    QMouseEvent event(type, localPos, button, buttons, Qt::NoModifier);
    QCoreApplication::sendEvent(target, &event);
    QCoreApplication::processEvents();
}

void clickAt(QWidget *viewport, const QPointF &pos)
{
    sendMouseEvent(viewport, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
    sendMouseEvent(viewport, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
}

void dragMouse(QWidget *viewport, const QPointF &from, const QPointF &to)
{
    sendMouseEvent(viewport, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    const int steps = 8;
    for (int i = 1; i <= steps; ++i) {
        const QPointF p = from + (to - from) * (qreal(i) / steps);
        sendMouseEvent(viewport, QEvent::MouseMove, p, Qt::NoButton, Qt::LeftButton);
    }
    sendMouseEvent(viewport, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
}

OcrTextLine makeLine(const QString &text, qreal x, qreal y, qreal w, qreal h)
{
    OcrTextLine line;
    line.text = text;
    line.quad << QPointF(x, y) << QPointF(x + w, y)
              << QPointF(x + w, y + h) << QPointF(x, y + h);
    return line;
}

QVector<OcrTextLine> syntheticLines()
{
    QVector<OcrTextLine> lines;
    lines << makeLine(QStringLiteral("一二三四"), 10, 10, 200, 30)
          << makeLine(QStringLiteral("五六七八"), 10, 50, 200, 30)
          << makeLine(QStringLiteral("ABC"), 10, 90, 120, 30);
    return lines;
}

QPointF pointInLine(const OcrTextLine &line, qreal ratio, qreal vertical = 0.5)
{
    const QPointF top = line.quad[0] + (line.quad[1] - line.quad[0]) * ratio;
    const QPointF bottom = line.quad[3] + (line.quad[2] - line.quad[3]) * ratio;
    return top + (bottom - top) * vertical;
}

ImageView *createTestView(const QVector<OcrTextLine> &lines, const QSize &imageSize = QSize(300, 180))
{
    QImage image(imageSize, QImage::Format_RGB32);
    image.fill(Qt::white);

    ImageView *view = new ImageView;
    view->resize(360, 260);
    view->openFilterImage(image);
    view->show();
    QCoreApplication::processEvents();
    view->fitWindow();
    QCoreApplication::processEvents();
    view->setOcrLines(lines);
    QTest::qWait(20);
    return view;
}

QString joinLines(const QVector<OcrTextLine> &lines)
{
    QStringList parts;
    for (const OcrTextLine &line : lines) {
        parts << line.text;
    }
    return parts.join(QLatin1Char('\n'));
}

} // namespace

class TestDurianOcr : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();

    void testModelFilesAndPaths();
    void testUtilityListFiles();
    void testSystemLanguageDetection();
    void testOcrStructuredResult();
    void testOcrLegacyApiCompatibility();
    void testLanguageSwitching();

    void testImageViewClickCopiesWholeLine();
    void testImageViewDragSelectsAcrossLines();
    void testImageViewDragSelectsCharacters();
    void testImageViewKeyboardSelectAllCopyAndEscape();
    void testImageViewHoverAndBlankClick();
    void testImageViewZoomPanAndRotate();

    void testEmptyStateLayoutAndLanguageSelector();
    void testThemeSwitching();
    void testMainWidgetIntegration();
    void testMainWidgetNoResultState();
    void testTranslationLanguageDetection();
    void testOfflineTranslation();
};

void TestDurianOcr::initTestCase()
{
    QVERIFY2(QFileInfo::exists(testImagePath()),
             qPrintable(QStringLiteral("missing test image: ") + testImagePath()));
}

void TestDurianOcr::init()
{
    if (QClipboard *clipboard = QGuiApplication::clipboard()) {
        clipboard->clear();
    }
}

void TestDurianOcr::testModelFilesAndPaths()
{
    const QString root = durianModelRootPath();
    QVERIFY(!root.isEmpty());
    QVERIFY(root.endsWith(QLatin1Char('/')));
    const QStringList requiredFiles = {
        QStringLiteral("PP_OCRv5_mobile_det.ncnn.param"), QStringLiteral("PP_OCRv5_mobile_det.ncnn.bin"),
        QStringLiteral("PP_OCRv5_mobile_rec.ncnn.param"), QStringLiteral("PP_OCRv5_mobile_rec.ncnn.bin")
    };
    for (const QString &name : requiredFiles) {
        QVERIFY2(QFileInfo::exists(root + name), qPrintable(QStringLiteral("missing model: ") + root + name));
    }
    QVERIFY2(QFileInfo::exists(QStringLiteral(":/assets/dict/ppocrv5_dict.txt")),
             "missing embedded dictionary ppocrv5_dict.txt");
}

void TestDurianOcr::testUtilityListFiles()
{
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    for (const QString &name : { QStringLiteral("a.txt"), QStringLiteral("b.txt") }) {
        QFile file(tempDir.filePath(name));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("x");
        file.close();
    }

    PaddleOCR::Utility utility;
    std::vector<std::string> files;
    utility.GetAllFiles(tempDir.path().toUtf8().constData(), files);
    QCOMPARE(static_cast<int>(files.size()), 2);
    QStringList names;
    for (const std::string &file : files) {
        names << QFileInfo(QString::fromStdString(file)).fileName();
    }
    names.sort();
    QCOMPARE(names, QStringList({ QStringLiteral("a.txt"), QStringLiteral("b.txt") }));

    // 传入单个文件时应直接返回该文件
    std::vector<std::string> single;
    utility.GetAllFiles(tempDir.filePath(QStringLiteral("a.txt")).toUtf8().constData(), single);
    QCOMPARE(static_cast<int>(single.size()), 1);
    QVERIFY(QString::fromStdString(single[0]).endsWith(QStringLiteral("a.txt")));
}

void TestDurianOcr::testSystemLanguageDetection()
{
    const PaddleOCRApp::Languages lang = PaddleOCRApp::instance()->getSystemLang();
    QVERIFY(lang == PaddleOCRApp::CHI_SIM || lang == PaddleOCRApp::CHI_TRA || lang == PaddleOCRApp::ENG);
}

void TestDurianOcr::testOcrStructuredResult()
{
    PaddleOCRApp *ocr = PaddleOCRApp::instance();
    ocr->setLanguages(PaddleOCRApp::CHI_SIM);

    QImage image(testImagePath());
    QVERIFY(!image.isNull());

    QElapsedTimer timer;
    timer.start();
    const QVector<OcrTextLine> lines = ocr->getRecognitionLines(image);
    qInfo() << "OCR lines:" << lines.size() << "elapsed(ms):" << timer.elapsed();

    QVERIFY2(lines.size() >= 20, qPrintable(QStringLiteral("too few OCR lines: %1").arg(lines.size())));
    QVERIFY(!ocr->isRunning());

    QString allText;
    for (const OcrTextLine &line : lines) {
        QVERIFY(!line.text.isEmpty());
        QCOMPARE(line.quad.size(), 4);
        const QRectF rect = line.quad.boundingRect();
        QVERIFY(rect.width() > 0);
        QVERIFY(rect.height() > 0);
        // 识别框应位于原图范围内（允许少量像素误差）
        QVERIFY2(rect.left() >= -20 && rect.top() >= -20
                     && rect.right() <= image.width() + 20 && rect.bottom() <= image.height() + 20,
                 qPrintable(QStringLiteral("quad out of image bounds: (%1,%2,%3,%4)")
                                .arg(rect.left()).arg(rect.top()).arg(rect.right()).arg(rect.bottom())));
        // 顶点顺序约定：左上、右上、右下、左下
        QVERIFY(line.quad[0].x() < line.quad[1].x());
        QVERIFY(line.quad[0].y() < line.quad[3].y());
        allText += line.text;
        allText += QLatin1Char('\n');
    }
    for (const QString &keyword : { QStringLiteral("是否满足"), QStringLiteral("测试环境"),
                                    QStringLiteral("amd64"), QStringLiteral("PASS") }) {
        QVERIFY2(allText.contains(keyword),
                 qPrintable(QStringLiteral("OCR result missing keyword: ") + keyword + QStringLiteral("\n") + allText));
    }
}

void TestDurianOcr::testOcrLegacyApiCompatibility()
{
    PaddleOCRApp *ocr = PaddleOCRApp::instance();
    ocr->setLanguages(PaddleOCRApp::CHI_SIM);

    QImage image(testImagePath());
    QVERIFY(!image.isNull());

    const QVector<OcrTextLine> lines = ocr->getRecognitionLines(image);
    const QString legacy = ocr->getRecogitionResult(image);

    QString expected;
    for (const OcrTextLine &line : lines) {
        expected += line.text;
        expected += QLatin1Char('\n');
    }
    QCOMPARE(legacy, expected);
    QVERIFY(!legacy.isEmpty());
}

void TestDurianOcr::testLanguageSwitching()
{
    PaddleOCRApp *ocr = PaddleOCRApp::instance();
    const QList<PaddleOCRApp::Languages> languages = {
        PaddleOCRApp::CHI_SIM, PaddleOCRApp::CHI_TRA, PaddleOCRApp::ENG
    };
    for (PaddleOCRApp::Languages lang : languages) {
        ocr->setLanguages(lang);
        QVERIFY(!ocr->isRunning());
    }

    ocr->setLanguages(PaddleOCRApp::CHI_SIM);
    const QVector<OcrTextLine> lines = ocr->getRecognitionLines(QImage(testImagePath()));
    QVERIFY(lines.size() >= 20);
    QString allText;
    for (const OcrTextLine &line : lines) {
        allText += line.text;
    }
    QVERIFY(allText.contains(QStringLiteral("是否满足")));
}

void TestDurianOcr::testImageViewClickCopiesWholeLine()
{
    const QVector<OcrTextLine> lines = syntheticLines();
    QScopedPointer<ImageView> view(createTestView(lines));
    QWidget *vp = view->viewport();

    const QPoint pos = view->mapFromScene(lines[0].quad.boundingRect().center());
    clickAt(vp, pos);

    QCOMPARE(view->selectedText(), lines[0].text);
    QCOMPARE(QGuiApplication::clipboard()->text(), lines[0].text);
}

void TestDurianOcr::testImageViewDragSelectsAcrossLines()
{
    const QVector<OcrTextLine> lines = syntheticLines();
    QScopedPointer<ImageView> view(createTestView(lines));
    QWidget *vp = view->viewport();

    const QPointF start = view->mapFromScene(pointInLine(lines[0], 0.02));
    const QPointF end = view->mapFromScene(pointInLine(lines[1], 0.98));
    dragMouse(vp, start, end);

    const QString expected = lines[0].text + QLatin1Char('\n') + lines[1].text;
    QCOMPARE(view->selectedText(), expected);
    QCOMPARE(QGuiApplication::clipboard()->text(), expected);
}

void TestDurianOcr::testImageViewDragSelectsCharacters()
{
    const QVector<OcrTextLine> lines = syntheticLines();
    QScopedPointer<ImageView> view(createTestView(lines));
    QWidget *vp = view->viewport();

    // 同一行内拖选前一半字符（“一二三四” -> “一二”）
    dragMouse(vp,
              view->mapFromScene(pointInLine(lines[0], 0.02)),
              view->mapFromScene(pointInLine(lines[0], 0.52)));
    QCOMPARE(view->selectedText(), QStringLiteral("一二"));
    QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("一二"));

    // 跨行拖选半个字符范围（“一二三四”后两字 + “五六七八”前两字）
    dragMouse(vp,
              view->mapFromScene(pointInLine(lines[0], 0.52)),
              view->mapFromScene(pointInLine(lines[1], 0.52)));
    const QString expected = QStringLiteral("三四\n五六");
    QCOMPARE(view->selectedText(), expected);
    QCOMPARE(QGuiApplication::clipboard()->text(), expected);
}

void TestDurianOcr::testImageViewKeyboardSelectAllCopyAndEscape()
{
    const QVector<OcrTextLine> lines = syntheticLines();
    QScopedPointer<ImageView> view(createTestView(lines));

    QKeyEvent selectAllEvent(QEvent::KeyPress, Qt::Key_A, Qt::ControlModifier);
    QCoreApplication::sendEvent(view.data(), &selectAllEvent);
    QCoreApplication::processEvents();

    const QString expectedAll = joinLines(lines);
    QCOMPARE(view->selectedText(), expectedAll);

    QKeyEvent copyEvent(QEvent::KeyPress, Qt::Key_C, Qt::ControlModifier);
    QCoreApplication::sendEvent(view.data(), &copyEvent);
    QCoreApplication::processEvents();

    QCOMPARE(QGuiApplication::clipboard()->text(), expectedAll);

    QKeyEvent escapeEvent(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QCoreApplication::sendEvent(view.data(), &escapeEvent);
    QCoreApplication::processEvents();
    QVERIFY(view->selectedText().isEmpty());
}

void TestDurianOcr::testImageViewHoverAndBlankClick()
{
    const QVector<OcrTextLine> lines = syntheticLines();
    QScopedPointer<ImageView> view(createTestView(lines));
    QWidget *vp = view->viewport();

    // 悬停在文字行上应显示文本光标
    const QPointF linePos = view->mapFromScene(lines[0].quad.boundingRect().center());
    sendMouseEvent(vp, QEvent::MouseMove, linePos, Qt::NoButton, Qt::NoButton);
    QCOMPARE(vp->cursor().shape(), Qt::IBeamCursor);

    // 悬停在空白处应恢复手型光标
    const QPointF blankScene(280, 160);
    const QPointF blankPos = view->mapFromScene(blankScene);
    sendMouseEvent(vp, QEvent::MouseMove, blankPos, Qt::NoButton, Qt::NoButton);
    QCOMPARE(vp->cursor().shape(), Qt::OpenHandCursor);

    // 先选中一行，再点击空白处应取消选区
    clickAt(vp, view->mapFromScene(lines[1].quad.boundingRect().center()));
    QCOMPARE(view->selectedText(), lines[1].text);
    clickAt(vp, blankPos);
    QVERIFY(view->selectedText().isEmpty());

    // 点击非文字区域不应改变图片内容或崩溃
    QVERIFY(!view->image().isNull());
}

void TestDurianOcr::testImageViewZoomPanAndRotate()
{
    QImage image(640, 480, QImage::Format_RGB32);
    image.fill(Qt::white);

    ImageView view;
    view.resize(300, 200);
    view.openFilterImage(image);
    view.show();
    QCoreApplication::processEvents();
    view.fitImage();
    QCoreApplication::processEvents();

    // 空白处拖动平移
    const int beforeH = view.horizontalScrollBar()->value();
    const int beforeV = view.verticalScrollBar()->value();
    QWidget *vp = view.viewport();
    dragMouse(vp, QPointF(200, 120), QPointF(80, 60));
    QVERIFY(view.horizontalScrollBar()->value() != beforeH
            || view.verticalScrollBar()->value() != beforeV);

    // 缩放
    const qreal beforeScale = view.imageRelativeScale();
    view.setScaleValue(1.25);
    QVERIFY(view.imageRelativeScale() > beforeScale);
    view.scaleAtPoint(QPoint(150, 100), 0.8);

    // 旋转后旧文字层坐标失效，应被清空，同时图片尺寸互换
    view.openFilterImage(image);
    view.setOcrLines(syntheticLines());
    QVERIFY(!view.ocrLines().isEmpty());
    const QSize originalSize = view.image().size();
    view.RotateImage(90);
    QVERIFY(view.ocrLines().isEmpty());
    QCOMPARE(view.image().size(), QSize(originalSize.height(), originalSize.width()));
}

void TestDurianOcr::testMainWidgetIntegration()
{
    MainWidget widget;

    int resultCount = 0;
    QObject::connect(&widget, &MainWidget::sigResult, &widget,
                     [&resultCount](const QString &, const QVector<OcrTextLine> &) {
                         ++resultCount;
                     });

    QVERIFY(widget.openImage(testImagePath()));
    QTRY_VERIFY_WITH_TIMEOUT(resultCount >= 1, kOcrTimeoutMs);
    QTest::qWait(200);

    ImageView *imageView = widget.findChild<ImageView *>();
    QVERIFY(imageView != nullptr);

    ResultTextView *resultView = widget.findChild<ResultTextView *>(QStringLiteral("plainTextEdit"));
    QVERIFY(resultView != nullptr);

    QComboBox *languageBox = widget.findChild<QComboBox *>();
    QVERIFY(languageBox != nullptr);
    QCOMPARE(languageBox->count(), 3);
    QVERIFY(languageBox->findText(QStringLiteral("简体中文")) >= 0);

    // 确保使用简体中文模型（系统 UI 为英文时切换会触发重新识别）
    if (languageBox->currentText() != QStringLiteral("简体中文")) {
        const int index = languageBox->findText(QStringLiteral("简体中文"));
        languageBox->setCurrentIndex(index);
        QTRY_VERIFY_WITH_TIMEOUT(resultCount >= 2, kOcrTimeoutMs);
    }

    QTRY_VERIFY_WITH_TIMEOUT(resultView->toPlainText().contains(QStringLiteral("根因分析")), kOcrTimeoutMs);
    QTRY_VERIFY_WITH_TIMEOUT(imageView->ocrLines().size() >= 20, kOcrTimeoutMs);

    // 右侧结果区复制按钮应复制全部识别文字
    QPushButton *copyButton = widget.findChild<QPushButton *>(QStringLiteral("copyButton"));
    QVERIFY(copyButton != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(copyButton->isEnabled(), kOcrTimeoutMs);

    if (QClipboard *clipboard = QGuiApplication::clipboard()) {
        clipboard->clear();
    }
    copyButton->click();
    QTRY_VERIFY_WITH_TIMEOUT(QGuiApplication::clipboard()->text().contains(QStringLiteral("根因分析")), 5000);

    // 复制后应出现全局提示
    QFrame *toast = widget.findChild<QFrame *>(QStringLiteral("toastFrame"));
    QVERIFY(toast != nullptr);
    QVERIFY(!toast->isHidden());
}

void TestDurianOcr::testEmptyStateLayoutAndLanguageSelector()
{
    MainWidget widget;
    QVERIFY(!widget.isWorkspaceVisible());

    QWidget *dropZone = widget.findChild<QWidget *>(QStringLiteral("dropZone"));
    QVERIFY(dropZone != nullptr);
    QVERIFY(!dropZone->isHidden());

    QPushButton *emptyOpen = widget.findChild<QPushButton *>(QStringLiteral("emptyOpenButton"));
    QVERIFY(emptyOpen != nullptr);
    QPushButton *emptyPaste = widget.findChild<QPushButton *>(QStringLiteral("emptyPasteButton"));
    QVERIFY(emptyPaste != nullptr);

    QComboBox *languageBox = widget.findChild<QComboBox *>(QStringLiteral("languageComboBox"));
    QVERIFY(languageBox != nullptr);
    QCOMPARE(languageBox->count(), 3);
    QVERIFY(languageBox->findText(QStringLiteral("简体中文")) >= 0);
    QVERIFY(languageBox->findText(QStringLiteral("繁体中文")) >= 0);
    QVERIFY(languageBox->findText(QStringLiteral("English")) >= 0);

    // 空状态顶部标题栏不显示文件名，也不显示重复的打开按钮
    QWidget *openInTitleBar = widget.findChild<QPushButton *>(QStringLiteral("openImageButton"));
    QVERIFY(openInTitleBar != nullptr);
    QVERIFY(openInTitleBar->isHidden());

    // 无法加载的图片应保持空状态
    QVERIFY(!widget.openImage(QStringLiteral("Z:/not/exist/image.png")));
    QVERIFY(!widget.isWorkspaceVisible());
}

void TestDurianOcr::testThemeSwitching()
{
    MainWidget widget;
    widget.setThemeMode(ThemeMode::Light, false);
    QCOMPARE(widget.themeMode(), ThemeMode::Light);
    QVERIFY(widget.styleSheet().contains(QStringLiteral("#F4F1EA")));
    QVERIFY(widget.styleSheet().contains(QStringLiteral("#E8A419")));

    QToolButton *themeButton = widget.findChild<QToolButton *>(QStringLiteral("themeButton"));
    QVERIFY(themeButton != nullptr);
    ImageView *imageView = widget.findChild<ImageView *>();
    QVERIFY(imageView != nullptr);
    QVERIFY(!imageView->darkMode());

    themeButton->click();
    QCOMPARE(widget.themeMode(), ThemeMode::Dark);
    QVERIFY(widget.styleSheet().contains(QStringLiteral("#151411")));
    QVERIFY(widget.styleSheet().contains(QStringLiteral("#F2B63C")));
    // 深色主题下原图视图启用调暗遮罩，避免白底图片刺眼
    QVERIFY(imageView->darkMode());

    themeButton->click();
    QCOMPARE(widget.themeMode(), ThemeMode::Light);
    QVERIFY(widget.styleSheet().contains(QStringLiteral("#F4F1EA")));
    QVERIFY(!imageView->darkMode());

    // 深色模式下结果文本与卡片颜色应随主题变化
    widget.setThemeMode(ThemeMode::Dark, false);
    QVERIFY(widget.styleSheet().contains(QStringLiteral("#1D1B17")));
    QVERIFY(widget.styleSheet().contains(QStringLiteral("#F3EFE6")));
    widget.setThemeMode(ThemeMode::Light, false);
}

void TestDurianOcr::testMainWidgetNoResultState()
{
    MainWidget widget;

    int resultCount = 0;
    QObject::connect(&widget, &MainWidget::sigResult, &widget,
                     [&resultCount](const QString &, const QVector<OcrTextLine> &) {
                         ++resultCount;
                     });

    QImage blank(200, 120, QImage::Format_RGB32);
    blank.fill(Qt::white);
    widget.openImage(blank, QStringLiteral("blank.png"));
    QVERIFY(widget.isWorkspaceVisible());

    QTRY_VERIFY_WITH_TIMEOUT(resultCount >= 1, kOcrTimeoutMs);
    QTest::qWait(100);

    QStackedWidget *resultStack = widget.findChild<QStackedWidget *>(QStringLiteral("resultStack"));
    QVERIFY(resultStack != nullptr);
    QWidget *noResultPage = widget.findChild<QWidget *>(QStringLiteral("noResultPage"));
    QVERIFY(noResultPage != nullptr);
    QCOMPARE(resultStack->currentWidget(), noResultPage);

    QPushButton *copyButton = widget.findChild<QPushButton *>(QStringLiteral("copyButton"));
    QVERIFY(copyButton != nullptr);
    QVERIFY(!copyButton->isEnabled());

    QLabel *countChip = widget.findChild<QLabel *>(QStringLiteral("countChip"));
    QVERIFY(countChip != nullptr);
    QCOMPARE(countChip->text(), QStringLiteral("0 行"));
}

void TestDurianOcr::testTranslationLanguageDetection()
{
    using Lang = Translator::Language;
    using Dir = Translator::Direction;

    QVERIFY(Translator::detectLanguage(QStringLiteral("你好世界")) == Lang::Chinese);
    QVERIFY(Translator::detectLanguage(QStringLiteral("Hello world")) == Lang::English);
    // 混合文本按“汉字数 vs 英文词数”加权判断，避免少量英文单词压过中文
    QVERIFY(Translator::detectLanguage(QStringLiteral("请把 this file 打开")) == Lang::Chinese);
    QVERIFY(Translator::detectLanguage(QStringLiteral("This is a 中文 test")) == Lang::English);
    QVERIFY(Translator::detectLanguage(QStringLiteral("こんにちは世界")) == Lang::Japanese);
    QVERIFY(Translator::detectLanguage(QStringLiteral("안녕하세요")) == Lang::Korean);
    QVERIFY(Translator::detectLanguage(QStringLiteral("Привет мир")) == Lang::Other);
    QVERIFY(Translator::detectLanguage(QStringLiteral("12345 !!!")) == Lang::Unknown);

    QVERIFY(Translator::detectDirection(QStringLiteral("你好世界")) == Dir::ZhToEn);
    QVERIFY(Translator::detectDirection(QStringLiteral("Hello world")) == Dir::EnToZh);
    QVERIFY(Translator::detectDirection(QStringLiteral("请把 this file 打开")) == Dir::ZhToEn);
    // 显式指定方向时优先于自动检测
    QVERIFY(Translator::detectDirection(QStringLiteral("你好"), Dir::EnToZh) == Dir::EnToZh);

    QVERIFY(Translator::translateHint(QStringLiteral("你好世界")).contains(QStringLiteral("English")));
    QVERIFY(Translator::translateHint(QStringLiteral("Hello world")).contains(QStringLiteral("简体中文")));
    QVERIFY(Translator::translateHint(QStringLiteral("こんにちは")).contains(QStringLiteral("日文")));
}

void TestDurianOcr::testOfflineTranslation()
{
    Translator *translator = Translator::instance();
    translator->initialize();
    if (!translator->hasAnyModel()) {
        QSKIP("Offline translation models are not bundled in this build");
    }

    QString output;
    QString error;
    if (translator->isLoaded(Translator::Direction::ZhToEn)) {
        QVERIFY2(translator->translate(QStringLiteral("你好世界"), Translator::Direction::ZhToEn, &output, &error), qPrintable(error));
        QVERIFY2(output.contains("world", Qt::CaseInsensitive), qPrintable(output));
    }
    if (translator->isLoaded(Translator::Direction::EnToZh)) {
        QVERIFY2(translator->translate(QStringLiteral("Hello world"), Translator::Direction::EnToZh, &output, &error), qPrintable(error));
        QVERIFY2(output.contains(QStringLiteral("你好")) || output.contains(QStringLiteral("世界")), qPrintable(output));
    }

    // 自动方向：根据文本语言自动选择中→英 / 英→中
    if (translator->hasAnyModel()) {
        QVERIFY2(translator->translate(QStringLiteral("你好世界"), Translator::Direction::Auto, &output, &error), qPrintable(error));
        QVERIFY2(output.contains("world", Qt::CaseInsensitive), qPrintable(output));

        QVERIFY2(translator->translate(QStringLiteral("Hello world"), Translator::Direction::Auto, &output, &error), qPrintable(error));
        QVERIFY2(output.contains(QStringLiteral("你好")) || output.contains(QStringLiteral("世界")), qPrintable(output));

        // 不支持的语言应明确报错，而不是用错误模型硬翻
        QVERIFY(!translator->translate(QStringLiteral("こんにちは"), Translator::Direction::Auto, &output, &error));
        QVERIFY2(error.contains(QStringLiteral("日文")), qPrintable(error));
    }
}

QTEST_MAIN(TestDurianOcr)
#include "test_durian_ocr.moc"
