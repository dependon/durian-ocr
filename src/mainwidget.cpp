#include "mainwidget.h"
#include "titlebar.h"
#include "widgets.h"
#include "icons.h"
#include "theme.h"
#include "view/imageview.h"
#include "resulttextview.h"

#include <QAbstractButton>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontMetrics>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMimeData>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QShortcut>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStyle>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextStream>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QtMath>

namespace {

const int kResizeMargin = 6;

enum ResizeEdge {
    EdgeNone = 0,
    EdgeLeft = 1,
    EdgeRight = 2,
    EdgeTop = 4,
    EdgeBottom = 8
};

QPoint mouseEventGlobalPos(const QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return event->globalPosition().toPoint();
#else
    return event->globalPos();
#endif
}

bool isImageFilePath(const QString &path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    return suffix == QLatin1String("png") || suffix == QLatin1String("jpg")
            || suffix == QLatin1String("jpeg") || suffix == QLatin1String("bmp")
            || suffix == QLatin1String("webp") || suffix == QLatin1String("gif");
}

bool mimeContainsImage(const QMimeData *mime)
{
    if (!mime) {
        return false;
    }
    if (mime->hasImage()) {
        return true;
    }
    if (mime->hasUrls()) {
        for (const QUrl &url : mime->urls()) {
            if (url.isLocalFile() && isImageFilePath(url.toLocalFile())) {
                return true;
            }
        }
    }
    return false;
}

bool imageFromMime(const QMimeData *mime, QImage *image, QString *name)
{
    if (!mime) {
        return false;
    }
    if (mime->hasUrls()) {
        for (const QUrl &url : mime->urls()) {
            if (!url.isLocalFile() || !isImageFilePath(url.toLocalFile())) {
                continue;
            }
            const QString path = url.toLocalFile();
            QImage img(path);
            if (!img.isNull()) {
                *image = img;
                if (name) {
                    *name = QFileInfo(path).fileName();
                }
                return true;
            }
        }
    }
    if (mime->hasImage()) {
        const QImage img = qvariant_cast<QImage>(mime->imageData());
        if (!img.isNull()) {
            *image = img;
            if (name) {
                *name = QObject::tr("剪贴板截图.png");
            }
            return true;
        }
    }
    return false;
}

} // namespace

MainWidget::MainWidget(QWidget *parent)
    : QWidget(parent)
{
    qRegisterMetaType<OcrTextLine>("OcrTextLine");
    qRegisterMetaType<QVector<OcrTextLine>>("QVector<OcrTextLine>");

    setObjectName(QStringLiteral("mainWidget"));
    setAttribute(Qt::WA_StyledBackground, true);
    setAcceptDrops(true);
    setMouseTracking(true);
    setWindowTitle(QStringLiteral("榴莲 OCR"));
    setFont(uiFont(13));

    setupUi();
    setupConnections();
    Translator::instance()->initialize();

    m_theme = loadThemePreference();
    applyTheme(m_theme);
    showEmptyPage();

    if (qApp) {
        qApp->installEventFilter(this);
    }
}

MainWidget::~MainWidget()
{
    m_isEndThread.store(0);
    if (qApp) {
        qApp->removeEventFilter(this);
    }
    m_hasPending = false;
    if (m_loadImagethread) {
        m_loadImagethread->disconnect(this);
        m_loadImagethread->wait(15000);
    }
}

void MainWidget::setupUi()
{
    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_titleBar = new TitleBar(this);
    root->addWidget(m_titleBar);

    // 语言下拉项在连接信号之前完成初始化
    QComboBox *langBox = m_titleBar->languageCombo();
    langBox->addItem(QStringLiteral("English"));
    langBox->addItem(QStringLiteral("简体中文"));
    langBox->addItem(QStringLiteral("繁体中文"));
    const PaddleOCRApp::Languages sysLang = PaddleOCRApp::instance()->getSystemLang();
    if (sysLang == PaddleOCRApp::CHI_SIM) {
        langBox->setCurrentText(QStringLiteral("简体中文"));
    } else if (sysLang == PaddleOCRApp::CHI_TRA) {
        langBox->setCurrentText(QStringLiteral("繁体中文"));
    } else {
        langBox->setCurrentText(QStringLiteral("English"));
    }

    m_pages = new QStackedWidget(this);
    m_pages->setObjectName(QStringLiteral("pageStack"));
    m_pages->setFocusPolicy(Qt::NoFocus);
    root->addWidget(m_pages, 1);

    // ---------------- 空状态页 ----------------
    m_emptyPage = new QWidget(m_pages);
    m_emptyPage->setObjectName(QStringLiteral("emptyPage"));
    QVBoxLayout *emptyLayout = new QVBoxLayout(m_emptyPage);
    emptyLayout->setContentsMargins(16, 16, 16, 16);
    emptyLayout->setSpacing(0);
    m_dropZone = new DropZoneWidget(m_emptyPage);
    emptyLayout->addWidget(m_dropZone);
    m_pages->addWidget(m_emptyPage);

    // ---------------- 工作区页 ----------------
    m_workspacePage = new QWidget(m_pages);
    m_workspacePage->setObjectName(QStringLiteral("workspacePage"));
    QVBoxLayout *wsLayout = new QVBoxLayout(m_workspacePage);
    wsLayout->setContentsMargins(16, 0, 16, 16);
    wsLayout->setSpacing(0);
    m_workspacePage->setAutoFillBackground(false);

    m_splitter = new QSplitter(Qt::Horizontal, m_workspacePage);
    m_splitter->setObjectName(QStringLiteral("mainSplitter"));
    m_splitter->setHandleWidth(14);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setStyleSheet(QStringLiteral(
        "QSplitter#mainSplitter::handle { background: transparent; }"
        "QSplitter#mainSplitter::handle:hover { background: rgba(154, 146, 134, 90); border-radius: 2px; }"));
    m_splitter->setFocusPolicy(Qt::NoFocus);

    // ===== 原图卡片 =====
    m_canvasCard = new QFrame(m_splitter);
    m_canvasCard->setObjectName(QStringLiteral("canvasCard"));
    m_canvasCard->setAttribute(Qt::WA_StyledBackground, true);
    m_canvasCard->setMinimumWidth(420);
    QVBoxLayout *canvasLayout = new QVBoxLayout(m_canvasCard);
    canvasLayout->setContentsMargins(0, 0, 0, 0);
    canvasLayout->setSpacing(0);

    QWidget *canvasHeader = new QWidget(m_canvasCard);
    canvasHeader->setObjectName(QStringLiteral("canvasHeader"));
    canvasHeader->setFixedHeight(50);
    QHBoxLayout *chLayout = new QHBoxLayout(canvasHeader);
    chLayout->setContentsMargins(18, 0, 14, 0);
    chLayout->setSpacing(8);

    QLabel *canvasDot = new QLabel(canvasHeader);
    canvasDot->setObjectName(QStringLiteral("canvasDot"));
    canvasDot->setFixedSize(7, 7);
    QLabel *canvasTitle = new QLabel(tr("原图"), canvasHeader);
    canvasTitle->setObjectName(QStringLiteral("canvasTitle"));
    m_canvasMeta = new QLabel(canvasHeader);
    m_canvasMeta->setObjectName(QStringLiteral("canvasMeta"));
    m_canvasMeta->setTextFormat(Qt::PlainText);

    QFrame *zoomGroup = new QFrame(canvasHeader);
    zoomGroup->setObjectName(QStringLiteral("zoomGroup"));
    zoomGroup->setAttribute(Qt::WA_StyledBackground, true);
    zoomGroup->setFixedHeight(32);
    QHBoxLayout *zoomLayout = new QHBoxLayout(zoomGroup);
    zoomLayout->setContentsMargins(0, 0, 0, 0);
    zoomLayout->setSpacing(0);

    m_zoomOutBtn = new QToolButton(zoomGroup);
    m_zoomOutBtn->setObjectName(QStringLiteral("zoomOutButton"));
    m_zoomOutBtn->setFixedSize(30, 32);
    m_zoomOutBtn->setIconSize(QSize(14, 14));
    m_zoomOutBtn->setCursor(Qt::PointingHandCursor);
    m_zoomOutBtn->setToolTip(tr("缩小 (Ctrl+-)"));
    m_zoomLabel = new QLabel(QStringLiteral("100%"), zoomGroup);
    m_zoomLabel->setObjectName(QStringLiteral("zoomLabel"));
    m_zoomLabel->setFixedWidth(44);
    m_zoomLabel->setAlignment(Qt::AlignCenter);
    m_zoomInBtn = new QToolButton(zoomGroup);
    m_zoomInBtn->setObjectName(QStringLiteral("zoomInButton"));
    m_zoomInBtn->setFixedSize(30, 32);
    m_zoomInBtn->setIconSize(QSize(14, 14));
    m_zoomInBtn->setCursor(Qt::PointingHandCursor);
    m_zoomInBtn->setToolTip(tr("放大 (Ctrl+=)"));
    QFrame *zoomSep = new QFrame(zoomGroup);
    zoomSep->setObjectName(QStringLiteral("zoomSep"));
    zoomSep->setFixedSize(1, 16);
    m_fitButton = new QToolButton(zoomGroup);
    m_fitButton->setObjectName(QStringLiteral("fitButton"));
    m_fitButton->setFixedHeight(32);
    m_fitButton->setIconSize(QSize(13, 13));
    m_fitButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_fitButton->setText(tr("适应"));
    m_fitButton->setCursor(Qt::PointingHandCursor);
    m_fitButton->setToolTip(tr("适应窗口"));

    zoomLayout->addWidget(m_zoomOutBtn);
    zoomLayout->addWidget(m_zoomLabel);
    zoomLayout->addWidget(m_zoomInBtn);
    zoomLayout->addWidget(zoomSep);
    zoomLayout->addWidget(m_fitButton);

    chLayout->addWidget(canvasDot);
    chLayout->addWidget(canvasTitle);
    chLayout->addWidget(m_canvasMeta);
    chLayout->addStretch(1);
    chLayout->addWidget(zoomGroup);
    canvasLayout->addWidget(canvasHeader);

    m_canvasPanel = new CanvasPanel(m_canvasCard);
    m_imageview = m_canvasPanel->imageView();
    canvasLayout->addWidget(m_canvasPanel, 1);

    // ===== 结果卡片 =====
    m_resultCard = new QFrame(m_splitter);
    m_resultCard->setObjectName(QStringLiteral("resultCard"));
    m_resultCard->setAttribute(Qt::WA_StyledBackground, true);
    m_resultCard->setMinimumWidth(320);
    m_resultCard->setMaximumWidth(560);
    QVBoxLayout *resultLayout = new QVBoxLayout(m_resultCard);
    resultLayout->setContentsMargins(0, 0, 0, 0);
    resultLayout->setSpacing(0);

    QWidget *resultHeader = new QWidget(m_resultCard);
    resultHeader->setObjectName(QStringLiteral("resultHeader"));
    QHBoxLayout *rhLayout = new QHBoxLayout(resultHeader);
    rhLayout->setContentsMargins(18, 12, 14, 12);
    rhLayout->setSpacing(8);
    m_resultTitle = new QLabel(tr("识别结果"), resultHeader);
    m_resultTitle->setObjectName(QStringLiteral("resultTitle"));
    m_countChip = new QLabel(tr("等待识别"), resultHeader);
    m_countChip->setObjectName(QStringLiteral("countChip"));
    m_countChip->setFixedHeight(22);
    m_countChip->setAlignment(Qt::AlignCenter);
    m_translateBtn = new QToolButton(resultHeader);
    m_translateBtn->setObjectName(QStringLiteral("translateButton"));
    m_translateBtn->setFixedSize(32, 32);
    m_translateBtn->setIconSize(QSize(15, 15));
    m_translateBtn->setCursor(Qt::PointingHandCursor);
    m_translateBtn->setToolTip(tr("离线翻译识别结果"));
    m_copyBtn = new QPushButton(tr("复制全文"), resultHeader);
    m_copyBtn->setObjectName(QStringLiteral("copyButton"));
    m_copyBtn->setFixedHeight(32);
    m_copyBtn->setIconSize(QSize(14, 14));
    m_copyBtn->setCursor(Qt::PointingHandCursor);
    m_copyBtn->setToolTip(tr("复制全部识别文字"));
    m_exportBtn = new QToolButton(resultHeader);
    m_exportBtn->setObjectName(QStringLiteral("exportButton"));
    m_exportBtn->setFixedSize(32, 32);
    m_exportBtn->setIconSize(QSize(15, 15));
    m_exportBtn->setCursor(Qt::PointingHandCursor);
    m_exportBtn->setToolTip(tr("导出为 TXT"));
    rhLayout->addWidget(m_resultTitle);
    rhLayout->addWidget(m_countChip);
    rhLayout->addStretch(1);
    rhLayout->addWidget(m_translateBtn);
    rhLayout->addWidget(m_copyBtn);
    rhLayout->addWidget(m_exportBtn);
    resultLayout->addWidget(resultHeader);

    m_resultStack = new QStackedWidget(m_resultCard);
    m_resultStack->setObjectName(QStringLiteral("resultStack"));
    m_resultStack->setFocusPolicy(Qt::NoFocus);

    // 文本结果页
    m_plainTextEdit = new ResultTextView(m_resultStack);
    m_plainTextEdit->setObjectName(QStringLiteral("plainTextEdit"));
    m_plainTextEdit->setLineWidth(0);
    m_plainTextEdit->setFrameShape(QFrame::NoFrame);
    m_plainTextEdit->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_plainTextEdit->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    m_plainTextEdit->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    m_plainTextEdit->setFont(uiFont(14));
    m_plainTextEdit->setAcceptDrops(false);
    m_resultStack->addWidget(m_plainTextEdit);

    // 识别中页
    m_loadingPage = new QWidget(m_resultStack);
    m_loadingPage->setObjectName(QStringLiteral("loadingResultPage"));
    m_loadingPage->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout *loadingLayout = new QVBoxLayout(m_loadingPage);
    loadingLayout->setContentsMargins(20, 16, 20, 12);
    loadingLayout->setSpacing(12);
    QHBoxLayout *loadingRow = new QHBoxLayout;
    loadingRow->setContentsMargins(0, 0, 0, 0);
    loadingRow->setSpacing(8);
    m_resultSpinner = new Spinner(m_loadingPage);
    QLabel *loadingLabel = new QLabel(tr("正在读取图片中的文字"), m_loadingPage);
    loadingLabel->setObjectName(QStringLiteral("loadingResultLabel"));
    loadingRow->addWidget(m_resultSpinner);
    loadingRow->addWidget(loadingLabel);
    loadingRow->addStretch(1);
    loadingLayout->addLayout(loadingRow);
    m_skeleton = new SkeletonWidget(m_loadingPage);
    loadingLayout->addWidget(m_skeleton, 1);
    m_resultStack->addWidget(m_loadingPage);

    // 无结果页
    m_noResultPage = new QWidget(m_resultStack);
    m_noResultPage->setObjectName(QStringLiteral("noResultPage"));
    m_noResultPage->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout *noResultLayout = new QVBoxLayout(m_noResultPage);
    noResultLayout->setContentsMargins(24, 24, 24, 30);
    noResultLayout->setSpacing(0);
    noResultLayout->addStretch(1);
    QFrame *stateIconBox = new QFrame(m_noResultPage);
    stateIconBox->setObjectName(QStringLiteral("stateIconBox"));
    stateIconBox->setAttribute(Qt::WA_StyledBackground, true);
    stateIconBox->setFixedSize(56, 56);
    QVBoxLayout *iconLayout = new QVBoxLayout(stateIconBox);
    iconLayout->setContentsMargins(0, 0, 0, 0);
    QLabel *noResultIcon = new QLabel(stateIconBox);
    noResultIcon->setObjectName(QStringLiteral("noResultIcon"));
    noResultIcon->setAlignment(Qt::AlignCenter);
    iconLayout->addWidget(noResultIcon);
    noResultLayout->addWidget(stateIconBox, 0, Qt::AlignHCenter);
    noResultLayout->addSpacing(14);
    QLabel *noTitle = new QLabel(tr("未识别到文字"), m_noResultPage);
    noTitle->setObjectName(QStringLiteral("noResultTitle"));
    noTitle->setAlignment(Qt::AlignCenter);
    noResultLayout->addWidget(noTitle);
    noResultLayout->addSpacing(5);
    QLabel *noSub = new QLabel(tr("试试放大文字、提高对比度，\n或换一张更清晰的图片"), m_noResultPage);
    noSub->setObjectName(QStringLiteral("noResultSub"));
    noSub->setAlignment(Qt::AlignCenter);
    noResultLayout->addWidget(noSub);
    noResultLayout->addSpacing(16);
    m_reselectBtn = new QPushButton(tr("重新选择图片"), m_noResultPage);
    m_reselectBtn->setObjectName(QStringLiteral("reselectButton"));
    m_reselectBtn->setFixedHeight(30);
    m_reselectBtn->setIconSize(QSize(14, 14));
    m_reselectBtn->setCursor(Qt::PointingHandCursor);
    noResultLayout->addWidget(m_reselectBtn, 0, Qt::AlignHCenter);
    noResultLayout->addStretch(1);
    m_resultStack->addWidget(m_noResultPage);

    // 离线翻译结果页
    m_translatedPage = new QWidget(m_resultStack);
    m_translatedPage->setObjectName(QStringLiteral("translatedPage"));
    m_translatedPage->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout *translatedLayout = new QVBoxLayout(m_translatedPage);
    translatedLayout->setContentsMargins(0, 0, 0, 0);
    translatedLayout->setSpacing(0);
    QWidget *translatedHeader = new QWidget(m_translatedPage);
    translatedHeader->setObjectName(QStringLiteral("resultHeader"));
    QHBoxLayout *thLayout = new QHBoxLayout(translatedHeader);
    thLayout->setContentsMargins(18, 10, 14, 10);
    thLayout->setSpacing(8);
    m_translationDirLabel = new QLabel(translatedHeader);
    m_translationDirLabel->setObjectName(QStringLiteral("countChip"));
    m_translationDirLabel->setFixedHeight(22);
    m_translationDirLabel->setAlignment(Qt::AlignCenter);
    QPushButton *backBtn = new QPushButton(tr("返回原文"), translatedHeader);
    backBtn->setObjectName(QStringLiteral("secondaryButton"));
    backBtn->setFixedHeight(28);
    backBtn->setCursor(Qt::PointingHandCursor);
    thLayout->addWidget(m_translationDirLabel);
    thLayout->addStretch(1);
    thLayout->addWidget(backBtn);
    translatedLayout->addWidget(translatedHeader);
    m_translatedTextEdit = new ResultTextView(m_translatedPage);
    m_translatedTextEdit->setObjectName(QStringLiteral("plainTextEdit"));
    m_translatedTextEdit->setLineWidth(0);
    m_translatedTextEdit->setFrameShape(QFrame::NoFrame);
    m_translatedTextEdit->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_translatedTextEdit->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    m_translatedTextEdit->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    m_translatedTextEdit->setFont(uiFont(14));
    m_translatedTextEdit->setAcceptDrops(false);
    translatedLayout->addWidget(m_translatedTextEdit, 1);
    connect(backBtn, &QPushButton::clicked, this, &MainWidget::showSourceResult);
    m_resultStack->addWidget(m_translatedPage);

    resultLayout->addWidget(m_resultStack, 1);

    // 结果底部状态栏
    QFrame *footer = new QFrame(m_resultCard);
    footer->setObjectName(QStringLiteral("resultFooter"));
    footer->setFixedHeight(44);
    footer->setAttribute(Qt::WA_StyledBackground, true);
    QHBoxLayout *footLayout = new QHBoxLayout(footer);
    footLayout->setContentsMargins(18, 0, 18, 0);
    footLayout->setSpacing(7);
    m_statusDot = new QLabel(footer);
    m_statusDot->setObjectName(QStringLiteral("statusDot"));
    m_statusDot->setFixedSize(6, 6);
    m_statusDot->setProperty("state", QStringLiteral("muted"));
    m_statusLabel = new QLabel(tr("准备就绪"), footer);
    m_statusLabel->setObjectName(QStringLiteral("statusLabel"));
    m_modelLabel = new QLabel(footer);
    m_modelLabel->setObjectName(QStringLiteral("modelLabel"));
    footLayout->addWidget(m_statusDot);
    footLayout->addWidget(m_statusLabel);
    footLayout->addStretch(1);
    footLayout->addWidget(m_modelLabel);
    resultLayout->addWidget(footer);

    m_splitter->addWidget(m_canvasCard);
    m_splitter->addWidget(m_resultCard);
    m_splitter->setStretchFactor(0, 1);
    m_splitter->setStretchFactor(1, 0);
    m_splitter->setSizes(QList<int>{ 740, 380 });
    wsLayout->addWidget(m_splitter);
    m_pages->addWidget(m_workspacePage);

    // 全局复制反馈 toast（浮在窗口底部居中）
    m_toast = new QFrame(this);
    m_toast->setObjectName(QStringLiteral("toastFrame"));
    m_toast->setAttribute(Qt::WA_StyledBackground, true);
    m_toast->setFixedHeight(38);
    m_toast->setAttribute(Qt::WA_TransparentForMouseEvents);
    QHBoxLayout *toastLayout = new QHBoxLayout(m_toast);
    toastLayout->setContentsMargins(11, 0, 15, 0);
    toastLayout->setSpacing(8);
    m_toastTick = new QLabel(m_toast);
    m_toastTick->setObjectName(QStringLiteral("toastTickBox"));
    m_toastTick->setFixedSize(18, 18);
    m_toastTick->setAlignment(Qt::AlignCenter);
    m_toastText = new QLabel(tr("已复制到剪贴板"), m_toast);
    m_toastText->setObjectName(QStringLiteral("toastText"));
    toastLayout->addWidget(m_toastTick);
    toastLayout->addWidget(m_toastText);
    m_toast->hide();
    m_toastTimer = new QTimer(this);
    m_toastTimer->setSingleShot(true);
    m_toastTimer->setInterval(1800);
    connect(m_toastTimer, &QTimer::timeout, m_toast, &QWidget::hide);

    // 快捷键
    m_scAddView = new QShortcut(QKeySequence(QStringLiteral("Ctrl+=")), this);
    m_scAddView->setContext(Qt::WindowShortcut);
    m_scReduceView = new QShortcut(QKeySequence(QStringLiteral("Ctrl+-")), this);
    m_scReduceView->setContext(Qt::WindowShortcut);

    m_pages->setCurrentWidget(m_emptyPage);
}

void MainWidget::setupConnections()
{
    connect(m_titleBar, &TitleBar::openImageRequested, this, &MainWidget::chooseImageFile);
    connect(m_titleBar, &TitleBar::themeToggleRequested, this, &MainWidget::toggleTheme);
    connect(m_titleBar, &TitleBar::languageChanged, this, &MainWidget::onCurrentTextChanged);
    connect(m_titleBar, &TitleBar::minimizeRequested, this, &MainWidget::minimizeRequested);
    connect(m_titleBar, &TitleBar::maximizeRequested, this, &MainWidget::maximizeToggleRequested);
    connect(m_titleBar, &TitleBar::closeRequested, this, &MainWidget::closeRequested);

    connect(m_dropZone, &DropZoneWidget::openRequested, this, &MainWidget::chooseImageFile);
    connect(m_dropZone, &DropZoneWidget::pasteRequested, this, &MainWidget::pasteFromClipboard);
    connect(m_dropZone, &DropZoneWidget::imageDropped, this, [this](const QImage &image, const QString &name) {
        openImage(image, name);
    });

    connect(m_imageview, &ImageView::scaled, this, [this](qreal percent) {
        if (m_zoomLabel) {
            m_zoomLabel->setText(QStringLiteral("%1%").arg(qRound(percent)));
        }
    });
    connect(m_imageview, &ImageView::copyFeedback, this, [this]() {
        showCopyToast(tr("已复制到剪贴板"));
    });

    connect(m_zoomOutBtn, &QToolButton::clicked, this, [this]() {
        if (m_imageview) {
            m_imageview->setScaleValue(1.0 / 1.2);
        }
    });
    connect(m_zoomInBtn, &QToolButton::clicked, this, [this]() {
        if (m_imageview) {
            m_imageview->setScaleValue(1.2);
        }
    });
    connect(m_fitButton, &QToolButton::clicked, this, [this]() {
        if (m_imageview) {
            m_imageview->fitWindow();
        }
    });
    connect(m_scAddView, &QShortcut::activated, this, [this]() {
        if (m_imageview) {
            m_imageview->setScaleValue(1.1);
        }
    });
    connect(m_scReduceView, &QShortcut::activated, this, [this]() {
        if (m_imageview) {
            m_imageview->setScaleValue(0.9);
        }
    });

    connect(m_copyBtn, &QPushButton::clicked, this, &MainWidget::slotCopy);
    connect(m_exportBtn, &QToolButton::clicked, this, &MainWidget::slotExport);
    connect(m_translateBtn, &QToolButton::clicked, this, &MainWidget::slotTranslate);
    connect(m_reselectBtn, &QPushButton::clicked, this, &MainWidget::chooseImageFile);
    connect(this, &MainWidget::sigInternalResult, this, &MainWidget::handleInternalResult);
}

void MainWidget::applyTheme(ThemeMode mode)
{
    m_theme = mode;
    const ThemeTokens t = themeTokens(mode);
    setStyleSheet(buildAppStyleSheet(t));

    if (m_titleBar) {
        m_titleBar->applyTheme(t);
    }
    if (m_canvasPanel) {
        m_canvasPanel->applyTheme(t);
    }
    if (m_dropZone) {
        m_dropZone->applyTheme(t);
    }
    if (m_skeleton) {
        m_skeleton->applyTheme(t);
    }
    if (m_resultSpinner) {
        m_resultSpinner->setColor(t.accentColor());
    }
    updateCanvasChip();
    refreshIcons();
    emit themeChanged(mode);
}

void MainWidget::updateCanvasChip()
{
    if (!m_canvasPanel) {
        return;
    }
    if (m_chipLineCount >= 0) {
        const ThemeTokens t = themeTokens(m_theme);
        m_canvasPanel->setChipText(
            QStringLiteral("已识别 <span style=\"color:%1; font-weight:600\">%2 行</span>文字 · 可在图片上直接选中复制")
                .arg(t.ink, QString::number(m_chipLineCount)));
    } else {
        m_canvasPanel->setChipText(tr("这张图片看起来不包含文字"));
    }
}

void MainWidget::refreshIcons()
{
    const ThemeTokens t = themeTokens(m_theme);
    if (m_copyBtn) {
        m_copyBtn->setIcon(uiIcon(UiIcon::Copy, t.onAccentColor(), 14));
    }
    if (m_exportBtn) {
        m_exportBtn->setIcon(uiIcon(UiIcon::Download, t.ink2Color(), 15));
    }
    if (m_translateBtn) {
        m_translateBtn->setIcon(uiIcon(UiIcon::Globe, t.ink2Color(), 15));
    }
    if (m_zoomOutBtn) {
        m_zoomOutBtn->setIcon(uiIcon(UiIcon::Minus, t.ink2Color(), 14));
    }
    if (m_zoomInBtn) {
        m_zoomInBtn->setIcon(uiIcon(UiIcon::Plus, t.ink2Color(), 14));
    }
    if (m_fitButton) {
        m_fitButton->setIcon(uiIcon(UiIcon::Fit, t.ink2Color(), 13));
    }
    if (m_reselectBtn) {
        m_reselectBtn->setIcon(uiIcon(UiIcon::ImagePlus, t.inkColor(), 14));
    }
    if (m_toastTick) {
        m_toastTick->setPixmap(uiIcon(UiIcon::Check, t.onAccentColor(), 11).pixmap(11, 11));
    }
    if (QLabel *icon = findChild<QLabel *>(QStringLiteral("noResultIcon"))) {
        icon->setPixmap(uiIcon(UiIcon::TextOff, t.ink3Color(), 24).pixmap(24, 24));
    }
}

void MainWidget::setThemeMode(ThemeMode mode, bool save)
{
    applyTheme(mode);
    if (save) {
        saveThemePreference(mode);
    }
}

void MainWidget::toggleTheme()
{
    setThemeMode(m_theme == ThemeMode::Dark ? ThemeMode::Light : ThemeMode::Dark, true);
}

void MainWidget::setMaximized(bool maximized)
{
    setProperty("maximized", maximized);
    if (style()) {
        style()->unpolish(this);
        style()->polish(this);
    }
    if (m_titleBar) {
        m_titleBar->setMaximized(maximized);
    }
    update();
}

void MainWidget::showEmptyPage()
{
    if (m_titleBar) {
        m_titleBar->clearFileInfo();
        m_titleBar->setWorkspaceMode(false);
    }
    if (m_canvasPanel) {
        m_canvasPanel->setLoading(false);
        m_canvasPanel->setChipVisible(false);
    }
    if (m_imageview) {
        m_imageview->clearOcrLines();
    }
    m_hasImage = false;
    m_sourceImage = QImage();
    m_imgName.clear();
    m_isLoading = false;
    m_sourceText.clear();
    m_translationText.clear();
    m_showingTranslation = false;
    if (m_resultTitle) {
        m_resultTitle->setText(tr("识别结果"));
    }
    if (m_translateBtn) {
        m_translateBtn->setEnabled(false);
    }
    m_pages->setCurrentWidget(m_emptyPage);
}

void MainWidget::setResultLoadingState()
{
    m_isLoading = true;
    m_canvasPanel->setLoading(true);
    m_canvasPanel->setChipVisible(false);
    m_resultStack->setCurrentWidget(m_loadingPage);
    m_countChip->setText(tr("识别中"));
    m_resultTitle->setText(tr("识别结果"));
    m_copyBtn->setEnabled(false);
    m_exportBtn->setEnabled(false);
    m_translateBtn->setEnabled(false);
    if (m_resultSpinner) {
        m_resultSpinner->start();
    }
    updateLanguageLabel();
    updateStatus(QStringLiteral("loading"), tr("正在识别 · 请稍候"), m_modelLabel->text());
}

void MainWidget::setResultEmptyState()
{
    m_isLoading = false;
    m_canvasPanel->setLoading(false);
    m_chipLineCount = -1;
    updateCanvasChip();
    m_canvasPanel->setChipVisible(true);
    m_resultStack->setCurrentWidget(m_noResultPage);
    m_countChip->setText(tr("0 行"));
    m_resultTitle->setText(tr("识别结果"));
    m_copyBtn->setEnabled(false);
    m_exportBtn->setEnabled(false);
    m_translateBtn->setEnabled(false);
    m_plainTextEdit->clear();
    m_translatedTextEdit->clear();
    m_sourceText.clear();
    m_translationText.clear();
    m_showingTranslation = false;
    updateLanguageLabel();
    updateStatus(QStringLiteral("muted"), tr("识别完成 · 未发现文字"), m_modelLabel->text());
    if (m_imageview) {
        m_imageview->setOcrLines(QVector<OcrTextLine>());
    }
}

void MainWidget::setResultTextState(const QString &text, const QVector<OcrTextLine> &lines, int elapsedMs)
{
    m_isLoading = false;
    m_canvasPanel->setLoading(false);
    m_chipLineCount = lines.size();
    updateCanvasChip();
    m_canvasPanel->setChipVisible(true);

    int charCount = 0;
    for (const OcrTextLine &line : lines) {
        charCount += line.text.size();
    }
    m_countChip->setText(QStringLiteral("%1 行 · %2 字").arg(lines.size()).arg(charCount));
    m_resultTitle->setText(tr("识别结果"));
    m_sourceText = text;
    m_translationText.clear();
    m_showingTranslation = false;

    QString display = text;
    if (display.endsWith(QLatin1Char('\n'))) {
        display.chop(1);
    }
    m_plainTextEdit->setPlainText(display);
    QTextBlockFormat blockFormat;
    blockFormat.setLineHeight(152, QTextBlockFormat::ProportionalHeight);
    QTextCursor formatCursor(m_plainTextEdit->document());
    formatCursor.select(QTextCursor::Document);
    formatCursor.mergeBlockFormat(blockFormat);
    formatCursor.clearSelection();
    m_plainTextEdit->setTextCursor(formatCursor);
    m_plainTextEdit->moveCursor(QTextCursor::Start);
    m_resultStack->setCurrentWidget(m_plainTextEdit);
    m_copyBtn->setEnabled(true);
    m_exportBtn->setEnabled(true);
    m_translateBtn->setEnabled(Translator::instance()->hasAnyModel());

    updateLanguageLabel();
    const QString elapsedText = QString::number(elapsedMs / 1000.0, 'f', 2) + QStringLiteral("s");
    updateStatus(QStringLiteral("ok"), tr("识别完成 · %1").arg(elapsedText), m_modelLabel->text());
    if (m_imageview) {
        m_imageview->setOcrLines(lines);
    }
}

void MainWidget::updateStatus(const QString &state, const QString &statusText, const QString &modelText)
{
    if (m_statusDot) {
        m_statusDot->setProperty("state", state);
        if (m_statusDot->style()) {
            m_statusDot->style()->unpolish(m_statusDot);
            m_statusDot->style()->polish(m_statusDot);
        }
        m_statusDot->update();
    }
    if (m_statusLabel) {
        m_statusLabel->setText(statusText);
    }
    if (m_modelLabel && !modelText.isEmpty()) {
        m_modelLabel->setText(modelText);
    }
}

void MainWidget::updateLanguageLabel()
{
    if (!m_modelLabel || !m_titleBar) {
        return;
    }
    m_modelLabel->setText(QStringLiteral("%1 · 本地模型").arg(m_titleBar->languageCombo()->currentText()));
}

bool MainWidget::isWorkspaceVisible() const
{
    return m_pages && m_pages->currentWidget() == m_workspacePage;
}

bool MainWidget::openImage(const QString &path)
{
    if (path.isEmpty()) {
        return false;
    }
    const QImage img(path);
    if (img.isNull()) {
        return false;
    }
    openImage(img, path);
    return true;
}

void MainWidget::openImage(const QImage &img, const QString &name)
{
    if (img.isNull() || img.width() < 1 || img.height() < 1) {
        return;
    }

    m_sourceImage = img;
    m_hasImage = true;
    m_imgName = name.isEmpty() ? tr("未命名图片.png") : name;
    const QString displayName = QFileInfo(m_imgName).fileName().isEmpty()
            ? m_imgName
            : QFileInfo(m_imgName).fileName();

    m_titleBar->setWorkspaceMode(true);
    m_titleBar->setFileInfo(displayName, img.size());
    m_canvasMeta->setText(QStringLiteral("%1 · %2 × %3").arg(displayName).arg(img.width()).arg(img.height()));
    m_pages->setCurrentWidget(m_workspacePage);

    if (m_imageview) {
        m_imageview->openFilterImage(img);
    }
    setResultLoadingState();

    ++m_requestId;
    if (m_ocrRunning) {
        m_pendingImage = img;
        m_pendingName = m_imgName;
        m_pendingId = m_requestId;
        m_hasPending = true;
    } else {
        startWorker(img, m_requestId);
    }

    // 等布局完成后再按真实视口尺寸适应窗口，并设置初始双栏比例
    QTimer::singleShot(0, this, [this]() {
        fitImageToView();
        if (m_splitter && !m_splitterInitialized && m_splitter->width() > 420) {
            m_splitterInitialized = true;
            const int total = m_splitter->width() - m_splitter->handleWidth();
            const int resultWidth = qBound(320, qRound(total * 380.0 / 1154.0), 560);
            m_splitter->setSizes(QList<int>{ total - resultWidth, resultWidth });
        }
    });
}

void MainWidget::fitImageToView()
{
    if (!m_imageview || m_sourceImage.isNull()) {
        return;
    }
    QSize viewSize = m_imageview->viewport() ? m_imageview->viewport()->size() : m_imageview->size();
    if (viewSize.width() <= 0 || viewSize.height() <= 0) {
        viewSize = m_imageview->size();
    }
    if (m_sourceImage.width() > viewSize.width() || m_sourceImage.height() > viewSize.height()) {
        m_imageview->fitWindow();
    } else {
        m_imageview->fitImage();
    }
}

void MainWidget::startWorker(const QImage &image, quint64 requestId)
{
    m_ocrRunning = true;
    QThread *worker = QThread::create([this, image, requestId]() {
        QElapsedTimer timer;
        timer.start();
        const QVector<OcrTextLine> lines = PaddleOCRApp::instance()->getRecognitionLines(image);
        QString text;
        for (const OcrTextLine &line : lines) {
            text += line.text;
            text += QLatin1Char('\n');
        }
        const int elapsed = int(timer.elapsed());
        if (m_isEndThread.load() == 1) {
            emit sigInternalResult(requestId, text, lines, elapsed);
        }
    });
    worker->setParent(this);
    connect(worker, &QThread::finished, this, [this, worker]() {
        if (m_loadImagethread == worker) {
            m_loadImagethread = nullptr;
        }
        worker->deleteLater();
        m_ocrRunning = false;
        if (m_hasPending) {
            const QImage pendingImage = m_pendingImage;
            const quint64 pendingId = m_pendingId;
            m_pendingImage = QImage();
            m_pendingName.clear();
            m_hasPending = false;
            startWorker(pendingImage, pendingId);
        }
    });
    m_loadImagethread = worker;
    worker->start();
}

void MainWidget::handleInternalResult(quint64 id, const QString &text,
                                      const QVector<OcrTextLine> &lines, int elapsedMs)
{
    if (id != m_requestId || m_hasPending) {
        return;
    }
    if (lines.isEmpty()) {
        setResultEmptyState();
    } else {
        setResultTextState(text, lines, elapsedMs);
    }
    emit sigResult(text, lines);
}

void MainWidget::loadHtml(const QString &html)
{
    if (html.isEmpty()) {
        resultEmpty();
        return;
    }
    m_resultStack->setCurrentWidget(m_plainTextEdit);
    m_plainTextEdit->clear();
    m_plainTextEdit->appendHtml(html);
    m_copyBtn->setEnabled(true);
    m_exportBtn->setEnabled(true);
}

void MainWidget::loadString(const QString &string)
{
    if (string.isEmpty()) {
        resultEmpty();
        return;
    }
    m_resultStack->setCurrentWidget(m_plainTextEdit);
    m_plainTextEdit->setPlainText(string);
    m_plainTextEdit->moveCursor(QTextCursor::Start);
    m_copyBtn->setEnabled(true);
    m_exportBtn->setEnabled(true);
}

void MainWidget::resultEmpty()
{
    setResultEmptyState();
}

ResultTextView *MainWidget::activeTextView() const
{
    return m_showingTranslation ? m_translatedTextEdit : m_plainTextEdit;
}

void MainWidget::showSourceResult()
{
    m_showingTranslation = false;
    if (m_resultStack) {
        m_resultStack->setCurrentWidget(m_plainTextEdit);
    }
    if (m_resultTitle) {
        m_resultTitle->setText(tr("识别结果"));
    }
}

void MainWidget::slotTranslate()
{
    if (m_showingTranslation) {
        showSourceResult();
        return;
    }
    if (m_sourceText.trimmed().isEmpty() || m_isLoading) {
        return;
    }
    if (!Translator::instance()->hasAnyModel()) {
        showCopyToast(tr("离线翻译模型不可用"));
        return;
    }

    m_translateBtn->setEnabled(false);
    m_translationDirLabel->setText(tr("正在本地翻译…"));
    m_resultTitle->setText(tr("离线翻译"));
    m_resultStack->setCurrentWidget(m_translatedPage);

    const QString input = m_sourceText;
    const Translator::Direction preferred = Translator::Direction::Auto;
    const QString dirLabel = Translator::directionLabel(Translator::detectDirection(input, preferred));
    QThread *worker = QThread::create([this, input, preferred, dirLabel]() {
        QString out, error;
        const bool ok = Translator::instance()->translate(input, preferred, &out, &error);
        QMetaObject::invokeMethod(this, [this, ok, out, error, dirLabel]() {
            m_translateBtn->setEnabled(true);
            if (!ok) {
                showSourceResult();
                showCopyToast(error.isEmpty() ? tr("翻译失败") : error);
                return;
            }
            m_translationText = out;
            m_showingTranslation = true;
            m_translationDirLabel->setText(dirLabel);
            m_translatedTextEdit->setPlainText(out);
            QTextBlockFormat blockFormat;
            blockFormat.setLineHeight(152, QTextBlockFormat::ProportionalHeight);
            QTextCursor formatCursor(m_translatedTextEdit->document());
            formatCursor.select(QTextCursor::Document);
            formatCursor.mergeBlockFormat(blockFormat);
            formatCursor.clearSelection();
            m_translatedTextEdit->moveCursor(QTextCursor::Start);
            m_resultStack->setCurrentWidget(m_translatedPage);
            showCopyToast(tr("离线翻译完成"));
        }, Qt::QueuedConnection);
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

void MainWidget::slotCopy()
{
    ResultTextView *view = activeTextView();
    if (!view) {
        return;
    }
    const QString text = view->toPlainText();
    if (text.isEmpty()) {
        return;
    }
    if (!view->textCursor().selectedText().isEmpty()) {
        view->copy();
    } else {
        QClipboard *clipboard = QGuiApplication::clipboard();
        if (clipboard) {
            clipboard->setText(text);
        }
    }
    showCopyToast(tr("已复制到剪贴板"));
}

void MainWidget::slotExport()
{
    ResultTextView *view = activeTextView();
    if (!view) {
        return;
    }
    const QString text = view->toPlainText();
    if (text.isEmpty()) {
        return;
    }
    QString download = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (download.isEmpty()) {
        download = QStandardPaths::writableLocation(QStandardPaths::HomeLocation) + QStringLiteral("/Downloads");
    }
    QString baseName = QFileInfo(m_imgName).completeBaseName();
    if (baseName.isEmpty()) {
        baseName = QStringLiteral("Results");
    }
    const QString filePath = QFileDialog::getSaveFileName(this, tr("导出为 TXT"),
                                                         download + QLatin1Char('/') + baseName + QStringLiteral(".txt"),
                                                         tr("文本文件 (*.txt)"));
    if (filePath.isEmpty()) {
        return;
    }
    QFile file(filePath);
    if (file.open(QFile::WriteOnly | QFile::Text)) {
        QTextStream out(&file);
        out << text;
        file.close();
        showCopyToast(tr("已导出 TXT"));
    }
}

void MainWidget::onCurrentTextChanged(const QString &text)
{
    if (text == QStringLiteral("简体中文")) {
        PaddleOCRApp::instance()->setLanguages(PaddleOCRApp::CHI_SIM);
    } else if (text == QStringLiteral("繁体中文")) {
        PaddleOCRApp::instance()->setLanguages(PaddleOCRApp::CHI_TRA);
    } else if (text == QStringLiteral("English")) {
        PaddleOCRApp::instance()->setLanguages(PaddleOCRApp::ENG);
    }
    updateLanguageLabel();
    if (m_hasImage && !m_sourceImage.isNull()) {
        openImage(m_sourceImage, m_imgName);
    }
}

void MainWidget::chooseImageFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("打开图片"),
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
        tr("图片文件 (*.png *.jpg *.jpeg *.bmp *.webp *.gif);;所有文件 (*)"));
    if (!path.isEmpty()) {
        openImage(path);
    }
}

void MainWidget::pasteFromClipboard()
{
    QClipboard *clipboard = QGuiApplication::clipboard();
    if (!clipboard) {
        return;
    }
    const QMimeData *mime = clipboard->mimeData();
    if (!mime || !mime->hasImage()) {
        return;
    }
    const QImage image = qvariant_cast<QImage>(mime->imageData());
    if (image.isNull()) {
        return;
    }
    openImage(image, tr("剪贴板截图.png"));
}

void MainWidget::showCopyToast(const QString &text)
{
    if (!m_toast) {
        return;
    }
    m_toastText->setText(text.isEmpty() ? tr("已复制到剪贴板") : text);
    m_toast->adjustSize();
    updateToastPosition();
    m_toast->show();
    m_toast->raise();
    if (m_toastTimer) {
        m_toastTimer->start();
    }
}

void MainWidget::updateToastPosition()
{
    if (!m_toast) {
        return;
    }
    const int x = (width() - m_toast->width()) / 2;
    const int y = qMax(8, height() - 26 - m_toast->height());
    m_toast->move(x, y);
}

void MainWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateToastPosition();
}

void MainWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->matches(QKeySequence::Paste)) {
        QClipboard *clipboard = QGuiApplication::clipboard();
        if (clipboard && clipboard->mimeData() && clipboard->mimeData()->hasImage()) {
            pasteFromClipboard();
            event->accept();
            return;
        }
    }
    QWidget::keyPressEvent(event);
}

void MainWidget::dragEnterEvent(QDragEnterEvent *event)
{
    if (mimeContainsImage(event->mimeData())) {
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

void MainWidget::dropEvent(QDropEvent *event)
{
    QImage image;
    QString name;
    if (imageFromMime(event->mimeData(), &image, &name)) {
        event->acceptProposedAction();
        openImage(image, name);
    } else {
        event->ignore();
    }
}

int MainWidget::cursorForEdges(int edges) const
{
    const bool left = edges & EdgeLeft;
    const bool right = edges & EdgeRight;
    const bool top = edges & EdgeTop;
    const bool bottom = edges & EdgeBottom;
    if ((left && top) || (right && bottom)) {
        return Qt::SizeFDiagCursor;
    }
    if ((right && top) || (left && bottom)) {
        return Qt::SizeBDiagCursor;
    }
    if (left || right) {
        return Qt::SizeHorCursor;
    }
    if (top || bottom) {
        return Qt::SizeVerCursor;
    }
    return Qt::ArrowCursor;
}

bool MainWidget::eventFilter(QObject *watched, QEvent *event)
{
    const QEvent::Type type = event->type();
    if (type == QEvent::MouseButtonPress || type == QEvent::MouseMove || type == QEvent::MouseButtonRelease) {
        QWidget *target = qobject_cast<QWidget *>(watched);
        if (!target) {
            return QWidget::eventFilter(watched, event);
        }
        QWidget *top = window();
        if (!top || top == this) {
            return QWidget::eventFilter(watched, event);
        }
        if (!(top->windowFlags() & Qt::FramelessWindowHint)) {
            return QWidget::eventFilter(watched, event);
        }
        if (target->window() != top) {
            return QWidget::eventFilter(watched, event);
        }
        QMouseEvent *me = static_cast<QMouseEvent *>(event);
        const QPoint global = mouseEventGlobalPos(me);
        const QPoint local = global - top->geometry().topLeft();

        if (type == QEvent::MouseMove && m_resizing) {
            const int dx = global.x() - m_resizeStartGlobal.x();
            const int dy = global.y() - m_resizeStartGlobal.y();
            QRect geo = m_resizeStartGeo;
            const int minW = top->minimumWidth();
            const int minH = top->minimumHeight();
            int left = geo.left();
            int topY = geo.top();
            int right = geo.right();
            int bottom = geo.bottom();
            if (m_resizeEdges & EdgeLeft) {
                left = qMin(geo.left() + dx, right - minW + 1);
            }
            if (m_resizeEdges & EdgeRight) {
                right = qMax(geo.right() + dx, left + minW - 1);
            }
            if (m_resizeEdges & EdgeTop) {
                topY = qMin(geo.top() + dy, bottom - minH + 1);
            }
            if (m_resizeEdges & EdgeBottom) {
                bottom = qMax(geo.bottom() + dy, topY + minH - 1);
            }
            top->setGeometry(QRect(QPoint(left, topY), QPoint(right, bottom)));
            return true;
        }

        const bool overButton = qobject_cast<QAbstractButton *>(target) != nullptr;
        int edges = EdgeNone;
        if (!overButton && !top->isMaximized()) {
            if (local.x() <= kResizeMargin) {
                edges |= EdgeLeft;
            } else if (local.x() >= top->width() - kResizeMargin) {
                edges |= EdgeRight;
            }
            if (local.y() <= kResizeMargin) {
                edges |= EdgeTop;
            } else if (local.y() >= top->height() - kResizeMargin) {
                edges |= EdgeBottom;
            }
        }

        if (type == QEvent::MouseButtonPress && me->button() == Qt::LeftButton && edges != EdgeNone) {
            m_resizing = true;
            m_resizeEdges = edges;
            m_resizeStartGeo = top->geometry();
            m_resizeStartGlobal = global;
            return true;
        }
        if (type == QEvent::MouseButtonRelease && m_resizing) {
            m_resizing = false;
            return true;
        }
        if (type == QEvent::MouseMove && me->buttons() == Qt::NoButton) {
            if (edges != EdgeNone) {
                top->setCursor(static_cast<Qt::CursorShape>(cursorForEdges(edges)));
                m_cursorOnEdge = true;
            } else if (m_cursorOnEdge) {
                top->unsetCursor();
                m_cursorOnEdge = false;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}
