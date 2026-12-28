#include "titlebar.h"
#include "icons.h"

#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QStyle>

namespace {

QPoint mouseGlobalPos(const QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return event->globalPosition().toPoint();
#else
    return event->globalPos();
#endif
}

} // namespace

// ============================ LanguageComboBox ============================
LanguageComboBox::LanguageComboBox(QWidget *parent)
    : QComboBox(parent)
{
    setObjectName(QStringLiteral("languageComboBox"));
    setFixedHeight(30);
    setMinimumWidth(112);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    m_iconColor = QColor(QStringLiteral("#6E675D"));
}

void LanguageComboBox::setIconColor(const QColor &color)
{
    m_iconColor = color;
    update();
}

void LanguageComboBox::paintEvent(QPaintEvent *event)
{
    QComboBox::paintEvent(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF globeRect(10, (height() - 14) / 2.0, 14, 14);
    paintUiIcon(&p, UiIcon::Globe, m_iconColor, globeRect);
    const QRectF chevronRect(width() - 22, (height() - 12) / 2.0, 12, 12);
    paintUiIcon(&p, UiIcon::ChevronDown, m_iconColor, chevronRect);
}

// ============================ TitleBar ============================
TitleBar::TitleBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("titleBar"));
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedHeight(48);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_tokens = themeTokens(ThemeMode::Light);

    QHBoxLayout *root = new QHBoxLayout(this);
    root->setContentsMargins(16, 0, 8, 0);
    root->setSpacing(0);

    m_brandIcon = new QLabel(this);
    m_brandIcon->setFixedSize(26, 26);
    m_brandIcon->setPixmap(appMarkPixmap(26));
    root->addWidget(m_brandIcon);
    root->addSpacing(9);

    m_brandName = new QLabel(QStringLiteral("榴莲 OCR"), this);
    m_brandName->setObjectName(QStringLiteral("brandName"));
    m_brandName->setTextFormat(Qt::PlainText);
    root->addWidget(m_brandName);
    root->addSpacing(14);

    m_divider = new QFrame(this);
    m_divider->setObjectName(QStringLiteral("titleDivider"));
    m_divider->setFixedSize(1, 18);
    root->addWidget(m_divider);
    root->addSpacing(14);

    m_fileBox = new QWidget(this);
    QHBoxLayout *fileLayout = new QHBoxLayout(m_fileBox);
    fileLayout->setContentsMargins(0, 0, 0, 0);
    fileLayout->setSpacing(7);
    m_fileIcon = new QLabel(m_fileBox);
    m_fileIcon->setFixedSize(14, 14);
    m_fileName = new QLabel(m_fileBox);
    m_fileName->setObjectName(QStringLiteral("fileNameLabel"));
    m_fileName->setTextFormat(Qt::PlainText);
    m_fileName->setMaximumWidth(260);
    m_fileDot = new QLabel(m_fileBox);
    m_fileDot->setObjectName(QStringLiteral("fileDotLabel"));
    m_fileDot->setFixedSize(3, 3);
    m_fileMeta = new QLabel(m_fileBox);
    m_fileMeta->setObjectName(QStringLiteral("fileMetaLabel"));
    fileLayout->addWidget(m_fileIcon);
    fileLayout->addWidget(m_fileName);
    fileLayout->addWidget(m_fileDot);
    fileLayout->addWidget(m_fileMeta);
    root->addWidget(m_fileBox);
    root->addStretch(1);

    m_themeButton = new QToolButton(this);
    m_themeButton->setObjectName(QStringLiteral("themeButton"));
    m_themeButton->setFixedSize(30, 30);
    m_themeButton->setIconSize(QSize(16, 16));
    m_themeButton->setCursor(Qt::PointingHandCursor);
    m_themeButton->setToolTip(tr("切换到深色主题"));
    root->addWidget(m_themeButton);
    root->addSpacing(8);

    m_languageCombo = new LanguageComboBox(this);
    root->addWidget(m_languageCombo);
    root->addSpacing(8);

    m_openButton = new QPushButton(tr("打开图片"), this);
    m_openButton->setObjectName(QStringLiteral("openImageButton"));
    m_openButton->setFixedHeight(30);
    m_openButton->setIconSize(QSize(15, 15));
    m_openButton->setCursor(Qt::PointingHandCursor);
    m_openButton->setToolTip(tr("打开图片"));
    root->addWidget(m_openButton);
    root->addSpacing(10);

    auto makeControl = [this, root](const QString &name, const QString &tip) {
        QToolButton *btn = new QToolButton(this);
        btn->setObjectName(name);
        btn->setFixedSize(32, 32);
        btn->setIconSize(QSize(13, 13));
        btn->setCursor(Qt::PointingHandCursor);
        btn->setToolTip(tip);
        root->addWidget(btn);
        return btn;
    };
    m_minButton = makeControl(QStringLiteral("winMinButton"), tr("最小化"));
    root->addSpacing(2);
    m_maxButton = makeControl(QStringLiteral("winMaxButton"), tr("最大化"));
    root->addSpacing(2);
    m_closeButton = makeControl(QStringLiteral("winCloseButton"), tr("关闭"));
    m_closeButton->installEventFilter(this);

    connect(m_openButton, &QPushButton::clicked, this, &TitleBar::openImageRequested);
    connect(m_themeButton, &QToolButton::clicked, this, &TitleBar::themeToggleRequested);
    connect(m_languageCombo, &QComboBox::currentTextChanged, this, &TitleBar::languageChanged);
    connect(m_minButton, &QToolButton::clicked, this, &TitleBar::minimizeRequested);
    connect(m_maxButton, &QToolButton::clicked, this, &TitleBar::maximizeRequested);
    connect(m_closeButton, &QToolButton::clicked, this, &TitleBar::closeRequested);

    clearFileInfo();
    applyTheme(m_tokens);
}

void TitleBar::applyTheme(const ThemeTokens &t)
{
    m_tokens = t;
    m_divider->setStyleSheet(QStringLiteral("QFrame#titleDivider { background: %1; }").arg(t.border));
    m_fileIcon->setPixmap(uiIcon(UiIcon::Image, t.ink2Color(), 14).pixmap(14, 14));
    m_openButton->setIcon(uiIcon(UiIcon::ImagePlus, t.inkColor(), 15));
    m_themeButton->setIcon(uiIcon(t.dark ? UiIcon::Sun : UiIcon::Moon, t.ink2Color(), 16));
    m_themeButton->setToolTip(t.dark ? tr("切换到浅色主题") : tr("切换到深色主题"));
    m_minButton->setIcon(uiIcon(UiIcon::WinMin, t.ink2Color(), 13));
    m_maxButton->setIcon(uiIcon(m_maximized ? UiIcon::WinRestore : UiIcon::WinMax, t.ink2Color(), 13));
    m_closeButton->setIcon(uiIcon(UiIcon::WinClose, t.ink2Color(), 13));
    m_languageCombo->setIconColor(t.ink2Color());
    updatePopupStyle();
}

void TitleBar::updatePopupStyle()
{
    if (!m_languageCombo) {
        return;
    }
    const ThemeTokens &t = m_tokens;
    const QString popupQss = QStringLiteral(
        "QComboBox QAbstractItemView {"
        " background: %1; color: %2; border: 1px solid %3; border-radius: 8px;"
        " padding: 4px; outline: 0;"
        " selection-background-color: %4; selection-color: %5; }"
        "QComboBox QAbstractItemView::item { min-height: 28px; padding-left: 8px; border-radius: 6px; }")
        .arg(t.panel, t.ink, t.border, t.accentSoft, t.accentInk);
    m_languageCombo->setStyleSheet(popupQss);
}

void TitleBar::setFileInfo(const QString &name, const QSize &imageSize)
{
    m_divider->setVisible(true);
    m_fileBox->setVisible(true);
    m_fileName->setText(name.isEmpty() ? tr("未命名图片") : name);
    m_fileMeta->setText(QStringLiteral("%1 × %2").arg(imageSize.width()).arg(imageSize.height()));
    // 文件名过长时省略
    const int maxWidth = 240;
    QFontMetrics fm(m_fileName->font());
    const QString elided = fm.elidedText(m_fileName->text(), Qt::ElideRight, maxWidth);
    m_fileName->setText(elided);
    m_fileName->setToolTip(name);
}

void TitleBar::clearFileInfo()
{
    m_divider->setVisible(false);
    m_fileBox->setVisible(false);
    m_fileName->clear();
    m_fileMeta->clear();
}

void TitleBar::setWorkspaceMode(bool workspace)
{
    if (m_openButton) {
        m_openButton->setVisible(workspace);
    }
}

void TitleBar::setMaximized(bool maximized)
{
    m_maximized = maximized;
    setProperty("maximized", maximized);
    if (style()) {
        style()->unpolish(this);
        style()->polish(this);
    }
    m_maxButton->setIcon(uiIcon(maximized ? UiIcon::WinRestore : UiIcon::WinMax, m_tokens.ink2Color(), 13));
    m_maxButton->setToolTip(maximized ? tr("还原") : tr("最大化"));
    update();
}

void TitleBar::toggleMaximize()
{
    QWidget *w = window();
    if (!w) {
        return;
    }
    if (w->isMaximized()) {
        w->showNormal();
    } else {
        w->showMaximized();
    }
}

bool TitleBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_closeButton) {
        if (event->type() == QEvent::Enter) {
            m_closeButton->setIcon(uiIcon(UiIcon::WinClose, m_tokens.dangerColor(), 13));
        } else if (event->type() == QEvent::Leave) {
            m_closeButton->setIcon(uiIcon(UiIcon::WinClose, m_tokens.ink2Color(), 13));
        }
    }
    return QWidget::eventFilter(watched, event);
}

void TitleBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragOffset = mouseGlobalPos(event) - window()->frameGeometry().topLeft();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void TitleBar::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging && (event->buttons() & Qt::LeftButton)) {
        if (!(window()->windowState() & Qt::WindowMaximized) && !(window()->windowState() & Qt::WindowFullScreen)) {
            window()->move(mouseGlobalPos(event) - m_dragOffset);
        }
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void TitleBar::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = false;
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void TitleBar::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        toggleMaximize();
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}
