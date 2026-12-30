#include "widgets.h"
#include "icons.h"
#include "view/imageview.h"

#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImage>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <cmath>

namespace {

const char *kImageSuffixes[] = { "png", "jpg", "jpeg", "bmp", "webp", "gif" };

bool isImageFile(const QString &path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    for (const char *s : kImageSuffixes) {
        if (suffix == QLatin1String(s)) {
            return true;
        }
    }
    return false;
}

bool mimeHasImage(const QMimeData *mime)
{
    if (!mime) {
        return false;
    }
    if (mime->hasImage()) {
        return true;
    }
    if (mime->hasUrls()) {
        for (const QUrl &url : mime->urls()) {
            if (url.isLocalFile() && isImageFile(url.toLocalFile())) {
                return true;
            }
        }
    }
    return false;
}

bool extractImage(const QMimeData *mime, QImage *image, QString *name)
{
    if (!mime) {
        return false;
    }
    if (mime->hasUrls()) {
        for (const QUrl &url : mime->urls()) {
            if (!url.isLocalFile()) {
                continue;
            }
            const QString path = url.toLocalFile();
            if (!isImageFile(path)) {
                continue;
            }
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
                *name = QStringLiteral("剪贴板截图.png");
            }
            return true;
        }
    }
    return false;
}

} // namespace

// ============================ Spinner ============================
Spinner::Spinner(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFixedSize(15, 15);
    m_color = QColor(QStringLiteral("#E8A419"));
    m_timer = new QTimer(this);
    m_timer->setInterval(28);
    connect(m_timer, &QTimer::timeout, this, [this]() {
        m_angle = std::fmod(m_angle + 24.0, 360.0);
        update();
    });
}

void Spinner::setColor(const QColor &color)
{
    m_color = color;
    update();
}

void Spinner::start()
{
    if (!m_running) {
        m_running = true;
        m_timer->start();
    }
}

void Spinner::stop()
{
    if (m_running) {
        m_running = false;
        m_timer->stop();
    }
}

void Spinner::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    start();
}

void Spinner::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    stop();
}

void Spinner::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = QRectF(rect()).adjusted(2.0, 2.0, -2.0, -2.0);
    QColor base = m_color;
    base.setAlpha(50);
    p.setPen(QPen(base, 2.0, Qt::SolidLine, Qt::RoundCap));
    p.drawEllipse(r);
    p.setPen(QPen(m_color, 2.0, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(r, int((90.0 - m_angle) * 16.0), int(250.0 * 16.0));
}

// ============================ CanvasPanel ============================
CanvasPanel::CanvasPanel(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("canvasPanel"));
    m_tokens = themeTokens(ThemeMode::Light);

    m_view = new ImageView(this);
    m_view->setObjectName(QStringLiteral("imageView"));
    m_view->setFrameShape(QFrame::NoFrame);
    m_view->setStyleSheet(QStringLiteral("QGraphicsView#imageView { background: transparent; border: none; }"));
    m_view->setBackgroundBrush(Qt::NoBrush);
    m_view->viewport()->setAutoFillBackground(false);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 46);
    layout->setSpacing(0);
    layout->addWidget(m_view);

    // 底部「已识别 N 行 · 可选中复制」浮层
    m_chip = new QFrame(this);
    m_chip->setObjectName(QStringLiteral("canvasChip"));
    m_chip->setAttribute(Qt::WA_StyledBackground, true);
    m_chip->setFixedHeight(28);
    QHBoxLayout *chipLayout = new QHBoxLayout(m_chip);
    chipLayout->setContentsMargins(11, 0, 11, 0);
    chipLayout->setSpacing(6);
    m_chipIcon = new QLabel(m_chip);
    m_chipIcon->setFixedSize(13, 13);
    m_chipText = new QLabel(m_chip);
    m_chipText->setObjectName(QStringLiteral("canvasChipText"));
    m_chipText->setTextFormat(Qt::RichText);
    chipLayout->addWidget(m_chipIcon);
    chipLayout->addWidget(m_chipText);
    m_chip->hide();

    // 识别中遮罩
    m_overlay = new QWidget(this);
    m_overlay->setObjectName(QStringLiteral("canvasOverlay"));
    m_overlay->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout *overlayLayout = new QVBoxLayout(m_overlay);
    overlayLayout->setContentsMargins(0, 0, 0, 0);
    QFrame *pill = new QFrame(m_overlay);
    pill->setObjectName(QStringLiteral("loadingPill"));
    pill->setAttribute(Qt::WA_StyledBackground, true);
    pill->setFixedHeight(40);
    QHBoxLayout *pillLayout = new QHBoxLayout(pill);
    pillLayout->setContentsMargins(16, 0, 16, 0);
    pillLayout->setSpacing(9);
    m_spinner = new Spinner(pill);
    QLabel *pillText = new QLabel(tr("正在识别文字…"), pill);
    pillText->setObjectName(QStringLiteral("loadingPillText"));
    pillLayout->addWidget(m_spinner);
    pillLayout->addWidget(pillText);
    overlayLayout->addWidget(pill, 0, Qt::AlignCenter);
    m_overlay->hide();

    applyTheme(m_tokens);
}

void CanvasPanel::applyTheme(const ThemeTokens &t)
{
    m_tokens = t;
    m_spinner->setColor(t.accentColor());
    m_chipIcon->setPixmap(uiIcon(UiIcon::Sparkle, t.accentColor(), 13).pixmap(13, 13));
    if (m_view) {
        m_view->setDarkMode(t.dark);
    }
    update();
}

void CanvasPanel::setChipText(const QString &html)
{
    m_chipText->setText(html);
    repositionChip();
}

void CanvasPanel::setChipVisible(bool visible)
{
    m_chipVisible = visible;
    m_chip->setVisible(visible && !m_loading);
    if (m_chip->isVisible()) {
        repositionChip();
        m_chip->raise();
    }
}

void CanvasPanel::setLoading(bool loading)
{
    m_loading = loading;
    if (loading) {
        m_overlay->setGeometry(rect());
        m_overlay->show();
        m_overlay->raise();
        m_spinner->start();
        m_chip->hide();
    } else {
        m_overlay->hide();
        m_spinner->stop();
        if (m_chipVisible) {
            m_chip->show();
            repositionChip();
            m_chip->raise();
        }
    }
}

void CanvasPanel::repositionChip()
{
    if (!m_chip) {
        return;
    }
    m_chip->adjustSize();
    const int x = (width() - m_chip->width()) / 2;
    const int y = qMax(0, height() - m_chip->height() - 14);
    m_chip->move(x, y);
}

void CanvasPanel::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_overlay) {
        m_overlay->setGeometry(rect());
    }
    repositionChip();
}

void CanvasPanel::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    QPainterPath clip;
    clip.addRoundedRect(QRectF(rect()), 15, 15);
    clip.addRect(QRectF(0, 0, width(), 24));
    clip.setFillRule(Qt::WindingFill);
    p.setClipPath(clip);
    p.fillPath(clip, m_tokens.panel2Color());

    // 固定点阵背景（平移/缩放图片时保持不动）
    QColor dot = m_tokens.gridDotColor();
    p.setPen(Qt::NoPen);
    p.setBrush(dot);
    const int step = 18;
    for (int y = 9; y < height() + step; y += step) {
        for (int x = 9; x < width() + step; x += step) {
            p.drawEllipse(QPointF(x, y), 1.05, 1.05);
        }
    }
}

// ============================ DropArt ============================
DropArt::DropArt(QWidget *parent)
    : QWidget(parent)
{
    setFixedSize(108, 108);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_tokens = themeTokens(ThemeMode::Light);
}

void DropArt::applyTheme(const ThemeTokens &t)
{
    m_tokens = t;
    update();
}

void DropArt::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF artRect(6, 6, 96, 96);
    // 柔和投影
    for (int i = 3; i >= 1; --i) {
        QColor shadow(128, 84, 10, 18 - i * 4);
        p.setPen(Qt::NoPen);
        p.setBrush(shadow);
        p.drawRoundedRect(artRect.adjusted(-i, -i + 3, i, i + 3), 27 + i, 27 + i);
    }
    QLinearGradient g(artRect.topLeft(), artRect.bottomRight());
    g.setColorAt(0.0, QColor(QStringLiteral("#F4BC42")));
    g.setColorAt(1.0, QColor(QStringLiteral("#E39A10")));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawRoundedRect(artRect, 27, 27);
    // 顶部高光
    QColor highlight(255, 255, 255, 42);
    p.setPen(QPen(highlight, 1.2));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(artRect.adjusted(0.8, 0.8, -0.8, -0.8), 26.5, 26.5);

    paintUiIcon(&p, UiIcon::ImagePlus, QColor(QStringLiteral("#2A1C06")),
                QRectF(artRect.center().x() - 20, artRect.center().y() - 20, 40, 40));

    // 右上角星标
    const QRectF sparkRect(80, 3, 28, 28);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(33, 30, 26, 36));
    p.drawRoundedRect(sparkRect.translated(0, 2), 9, 9);
    p.setBrush(m_tokens.panelColor());
    p.drawRoundedRect(sparkRect, 9, 9);
    p.setPen(QPen(m_tokens.borderColor(), 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(sparkRect.adjusted(0.5, 0.5, -0.5, -0.5), 8.5, 8.5);
    paintUiIcon(&p, UiIcon::Sparkle, m_tokens.accentInkColor(),
                QRectF(sparkRect.center().x() - 7, sparkRect.center().y() - 7, 14, 14));
}

// ============================ DropZoneWidget ============================
DropZoneWidget::DropZoneWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("dropZone"));
    setAcceptDrops(true);
    setMinimumHeight(320);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_tokens = themeTokens(ThemeMode::Light);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 22, 28, 22);
    layout->setSpacing(0);
    layout->addStretch(1);

    m_art = new DropArt(this);
    layout->addWidget(m_art, 0, Qt::AlignHCenter);
    layout->addSpacing(6);

    QLabel *title = new QLabel(tr("拖入图片，开始识别文字"), this);
    title->setObjectName(QStringLiteral("emptyTitle"));
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);
    layout->addSpacing(8);

    QLabel *subtitle = new QLabel(tr("支持 PNG / JPG / BMP / WEBP · 也可以直接粘贴截图（Ctrl + V）"), this);
    subtitle->setObjectName(QStringLiteral("emptySubtitle"));
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);
    layout->addSpacing(22);

    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->setSpacing(10);
    buttons->setContentsMargins(0, 0, 0, 0);
    m_openButton = new QPushButton(tr("打开图片"), this);
    m_openButton->setObjectName(QStringLiteral("emptyOpenButton"));
    m_openButton->setFixedHeight(40);
    m_openButton->setIconSize(QSize(15, 15));
    m_openButton->setCursor(Qt::PointingHandCursor);
    m_openButton->setFocusPolicy(Qt::StrongFocus);

    m_pasteButton = new QPushButton(tr("粘贴截图"), this);
    m_pasteButton->setObjectName(QStringLiteral("emptyPasteButton"));
    m_pasteButton->setFixedHeight(40);
    m_pasteButton->setIconSize(QSize(15, 15));
    m_pasteButton->setCursor(Qt::PointingHandCursor);
    m_pasteButton->setFocusPolicy(Qt::StrongFocus);

    buttons->addStretch(1);
    buttons->addWidget(m_openButton);
    buttons->addWidget(m_pasteButton);
    buttons->addStretch(1);
    layout->addLayout(buttons);
    layout->addSpacing(22);

    QHBoxLayout *privacy = new QHBoxLayout;
    privacy->setSpacing(6);
    privacy->setContentsMargins(0, 0, 0, 0);
    QLabel *privacyIcon = new QLabel(this);
    privacyIcon->setObjectName(QStringLiteral("privacyIcon"));
    privacyIcon->setFixedSize(13, 13);
    QLabel *privacyText = new QLabel(tr("所有识别均在本地完成，图片不会上传"), this);
    privacyText->setObjectName(QStringLiteral("emptyPrivacy"));
    privacy->addStretch(1);
    privacy->addWidget(privacyIcon);
    privacy->addWidget(privacyText);
    privacy->addStretch(1);
    layout->addLayout(privacy);
    layout->addStretch(1);

    connect(m_openButton, &QPushButton::clicked, this, &DropZoneWidget::openRequested);
    connect(m_pasteButton, &QPushButton::clicked, this, &DropZoneWidget::pasteRequested);

    applyTheme(m_tokens);
}

void DropZoneWidget::applyTheme(const ThemeTokens &t)
{
    m_tokens = t;
    m_art->applyTheme(t);
    m_openButton->setIcon(uiIcon(UiIcon::Folder, t.onAccentColor(), 15));
    m_pasteButton->setIcon(uiIcon(UiIcon::Paste, t.inkColor(), 15));
    if (QLabel *privacyIcon = findChild<QLabel *>(QStringLiteral("privacyIcon"))) {
        privacyIcon->setPixmap(uiIcon(UiIcon::Lock, t.ink3Color(), 13).pixmap(13, 13));
    }
    update();
}

void DropZoneWidget::setDragOver(bool over)
{
    if (m_dragOver == over) {
        return;
    }
    m_dragOver = over;
    update();
}

void DropZoneWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF r = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
    QPainterPath path;
    path.addRoundedRect(r, 18, 18);
    p.fillPath(path, m_tokens.panelColor());

    // 顶部琥珀柔光
    QColor glow = m_tokens.accentSoftColor();
    glow.setAlpha(m_dragOver ? 255 : 205);
    QColor clear = m_tokens.panelColor();
    clear.setAlpha(0);
    QRadialGradient grad(QPointF(width() / 2.0, height() * 0.30), qMax(width(), height()) * 0.62);
    grad.setColorAt(0.0, glow);
    grad.setColorAt(0.65, QColor(glow.red(), glow.green(), glow.blue(), m_dragOver ? 120 : 70));
    grad.setColorAt(1.0, clear);
    p.fillPath(path, grad);

    // 虚线边框
    QColor borderColor = m_dragOver ? m_tokens.accentColor() : m_tokens.borderStrongColor();
    QPen borderPen(borderColor, m_dragOver ? 1.8 : 1.4, Qt::DashLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(borderPen);
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(r, 18, 18);

    // 四角取景标记
    p.setPen(QPen(m_tokens.borderStrongColor(), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const qreal inset = 22.0;
    const qreal len = 26.0;
    QPainterPath corners;
    corners.moveTo(inset, inset + len);
    corners.lineTo(inset, inset + 6);
    corners.quadTo(inset, inset, inset + 6, inset);
    corners.lineTo(inset + len, inset);

    corners.moveTo(width() - inset - len, inset);
    corners.lineTo(width() - inset - 6, inset);
    corners.quadTo(width() - inset, inset, width() - inset, inset + 6);
    corners.lineTo(width() - inset, inset + len);

    corners.moveTo(width() - inset, height() - inset - len);
    corners.lineTo(width() - inset, height() - inset - 6);
    corners.quadTo(width() - inset, height() - inset, width() - inset - 6, height() - inset);
    corners.lineTo(width() - inset - len, height() - inset);

    corners.moveTo(inset + len, height() - inset);
    corners.lineTo(inset + 6, height() - inset);
    corners.quadTo(inset, height() - inset, inset, height() - inset - 6);
    corners.lineTo(inset, height() - inset - len);
    p.drawPath(corners);
}

void DropZoneWidget::dragEnterEvent(QDragEnterEvent *event)
{
    if (mimeHasImage(event->mimeData())) {
        event->acceptProposedAction();
        setDragOver(true);
    } else {
        event->ignore();
    }
}

void DropZoneWidget::dragMoveEvent(QDragMoveEvent *event)
{
    if (mimeHasImage(event->mimeData())) {
        event->acceptProposedAction();
        setDragOver(true);
    } else {
        event->ignore();
    }
}

void DropZoneWidget::dragLeaveEvent(QDragLeaveEvent *event)
{
    Q_UNUSED(event);
    setDragOver(false);
}

void DropZoneWidget::dropEvent(QDropEvent *event)
{
    setDragOver(false);
    QImage image;
    QString name;
    if (extractImage(event->mimeData(), &image, &name)) {
        event->acceptProposedAction();
        emit imageDropped(image, name);
    } else {
        event->ignore();
    }
}

void DropZoneWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        emit openRequested();
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

// ============================ SkeletonWidget ============================
SkeletonWidget::SkeletonWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setMinimumHeight(220);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_tokens = themeTokens(ThemeMode::Light);
    m_timer = new QTimer(this);
    m_timer->setInterval(45);
    connect(m_timer, &QTimer::timeout, this, [this]() {
        m_phase = std::fmod(m_phase + 0.045, 1.35);
        update();
    });
}

void SkeletonWidget::applyTheme(const ThemeTokens &t)
{
    m_tokens = t;
    update();
}

void SkeletonWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    m_timer->start();
}

void SkeletonWidget::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    m_timer->stop();
}

void SkeletonWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    struct Bar { qreal frac; int gapAfter; };
    static const Bar bars[] = {
        { 1.0, 12 }, { 0.86, 12 }, { 0.92, 13 },
        { 0.74, 12 }, { 0.92, 12 }, { 0.64, 13 },
        { 0.86, 12 }, { 0.48, 0 }
    };
    const int barH = 12;
    int y = 2;
    for (const Bar &b : bars) {
        const qreal w = qMax<qreal>(24.0, (width() - 4) * b.frac);
        const QRectF r(2, y, w, barH);
        const QColor base = m_tokens.hoverColor();
        QColor hi = base.lightness() > 128 ? base.lighter(106) : base.lighter(128);
        QLinearGradient grad(0, 0, width(), 0);
        const qreal pos = m_phase - 0.35;
        grad.setColorAt(qBound<qreal>(0.0, pos, 1.0), base);
        grad.setColorAt(qBound<qreal>(0.0, pos + 0.28, 1.0), hi);
        grad.setColorAt(qBound<qreal>(0.0, pos + 0.56, 1.0), base);
        grad.setColorAt(1.0, base);
        p.setPen(Qt::NoPen);
        p.setBrush(grad);
        p.drawRoundedRect(r, barH / 2.0, barH / 2.0);
        y += barH + b.gapAfter;
    }
}
