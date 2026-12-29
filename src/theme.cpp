#include "theme.h"

#include <QApplication>
#include <QFontDatabase>
#include <QSettings>
#include <QVector>

ThemeTokens themeTokens(ThemeMode mode)
{
    ThemeTokens t;
    t.mode = mode;
    if (mode == ThemeMode::Dark) {
        t.dark = true;
        t.bg = QStringLiteral("#151411");
        t.panel = QStringLiteral("#1D1B17");
        t.panel2 = QStringLiteral("#24211C");
        t.border = QStringLiteral("#322E27");
        t.borderStrong = QStringLiteral("#443D33");
        t.ink = QStringLiteral("#F3EFE6");
        t.ink2 = QStringLiteral("#AFA696");
        t.ink3 = QStringLiteral("#81796B");
        t.accent = QStringLiteral("#F2B63C");
        t.accentHover = QStringLiteral("#FFC552");
        t.accentSoft = QStringLiteral("#3B2E14");
        t.accentInk = QStringLiteral("#F5C466");
        t.onAccent = QStringLiteral("#251905");
        t.success = QStringLiteral("#58C592");
        t.successSoft = QStringLiteral("#1C3227");
        t.danger = QStringLiteral("#E0625A");
        t.dangerSoft = QStringLiteral("#3B1F1D");
        t.hover = QStringLiteral("#26231D");
        t.gridDot = QStringLiteral("#2B2822");
        t.dimCss = QStringLiteral("rgba(21, 20, 17, 145)");
    } else {
        t.bg = QStringLiteral("#F4F1EA");
        t.panel = QStringLiteral("#FFFFFF");
        t.panel2 = QStringLiteral("#FAF8F3");
        t.border = QStringLiteral("#E7E1D5");
        t.borderStrong = QStringLiteral("#D6CEBF");
        t.ink = QStringLiteral("#221F1A");
        t.ink2 = QStringLiteral("#6E675D");
        t.ink3 = QStringLiteral("#9A9286");
        t.accent = QStringLiteral("#E8A419");
        t.accentHover = QStringLiteral("#D9950E");
        t.accentSoft = QStringLiteral("#FBF1DA");
        t.accentInk = QStringLiteral("#7A4B12");
        t.onAccent = QStringLiteral("#281B05");
        t.success = QStringLiteral("#2F9264");
        t.successSoft = QStringLiteral("#E5F3EC");
        t.danger = QStringLiteral("#C94A42");
        t.dangerSoft = QStringLiteral("#F5DCDA");
        t.hover = QStringLiteral("#F3EFE6");
        t.gridDot = QStringLiteral("#E3DDD0");
        t.dimCss = QStringLiteral("rgba(250, 248, 243, 150)");
    }
    return t;
}

ThemeMode loadThemePreference()
{
    QSettings settings;
    const QString value = settings.value(QStringLiteral("ui/theme"), QStringLiteral("light")).toString();
    return value == QLatin1String("dark") ? ThemeMode::Dark : ThemeMode::Light;
}

void saveThemePreference(ThemeMode mode)
{
    QSettings settings;
    settings.setValue(QStringLiteral("ui/theme"), mode == ThemeMode::Dark ? QStringLiteral("dark")
                                                                           : QStringLiteral("light"));
}

QString uiFontFamily()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QStringList families = QFontDatabase::families();
#else
    const QFontDatabase db;
    const QStringList families = db.families();
#endif
    const QStringList preferred = {
        QStringLiteral("Microsoft YaHei UI"),
        QStringLiteral("Microsoft YaHei"),
        QStringLiteral("Noto Sans CJK SC"),
        QStringLiteral("Source Han Sans SC"),
        QStringLiteral("PingFang SC"),
        QStringLiteral("WenQuanYi Micro Hei"),
        QStringLiteral("Segoe UI")
    };
    for (const QString &name : preferred) {
        if (families.contains(name)) {
            return name;
        }
    }
    return QApplication::font().family();
}

QFont uiFont(int pixelSize, bool bold)
{
    QFont font(uiFontFamily());
    font.setPixelSize(pixelSize);
    font.setBold(bold);
    font.setStyleStrategy(QFont::PreferAntialias);
    return font;
}

static QString applyTokens(QString qss, const ThemeTokens &t)
{
    // 先替换长名字，避免 @border 命中 @borderStrong 的前缀
    const QVector<QPair<QString, QString>> pairs = {
        { QStringLiteral("@borderStrong"), t.borderStrong },
        { QStringLiteral("@accentHover"), t.accentHover },
        { QStringLiteral("@accentSoft"), t.accentSoft },
        { QStringLiteral("@accentInk"), t.accentInk },
        { QStringLiteral("@successSoft"), t.successSoft },
        { QStringLiteral("@dangerSoft"), t.dangerSoft },
        { QStringLiteral("@onAccent"), t.onAccent },
        { QStringLiteral("@panel2"), t.panel2 },
        { QStringLiteral("@gridDot"), t.gridDot },
        { QStringLiteral("@accent"), t.accent },
        { QStringLiteral("@success"), t.success },
        { QStringLiteral("@danger"), t.danger },
        { QStringLiteral("@border"), t.border },
        { QStringLiteral("@hover"), t.hover },
        { QStringLiteral("@ink2"), t.ink2 },
        { QStringLiteral("@ink3"), t.ink3 },
        { QStringLiteral("@panel"), t.panel },
        { QStringLiteral("@ink"), t.ink },
        { QStringLiteral("@bg"), t.bg },
        { QStringLiteral("@dim"), t.dimCss }
    };
    for (const auto &pair : pairs) {
        qss.replace(pair.first, pair.second);
    }
    return qss;
}

QString buildAppStyleSheet(const ThemeTokens &t)
{
    static const char *raw = R"QSS(
QWidget#mainWidget {
    background: @bg;
    border-radius: 14px;
}
QWidget#mainWidget[maximized="true"] {
    border-radius: 0px;
}

QWidget#titleBar {
    background: @panel;
    border-bottom: 1px solid @border;
    border-top-left-radius: 14px;
    border-top-right-radius: 14px;
}
QWidget#titleBar[maximized="true"] {
    border-top-left-radius: 0px;
    border-top-right-radius: 0px;
}
QFrame#titleDivider {
    background: @border;
    border: none;
}
QLabel#brandName {
    font-size: 14px;
    font-weight: bold;
    color: @ink;
}
QLabel#fileNameLabel {
    font-size: 12px;
    color: @ink2;
}
QLabel#fileMetaLabel {
    font-size: 11px;
    color: @ink3;
}
QLabel#fileDotLabel {
    background: @ink3;
    border-radius: 1px;
}
QToolButton#winMinButton, QToolButton#winMaxButton, QToolButton#winCloseButton {
    background: transparent;
    border: none;
    border-radius: 8px;
    padding: 0px;
}
QToolButton#winMinButton:hover, QToolButton#winMaxButton:hover {
    background: @hover;
}
QToolButton#winCloseButton:hover {
    background: @dangerSoft;
}
QPushButton#openImageButton {
    background: @panel;
    border: 1px solid @border;
    border-radius: 9px;
    padding: 0px 11px;
    color: @ink;
    font-size: 12px;
}
QPushButton#openImageButton:hover {
    border-color: @borderStrong;
    background: @hover;
}
QPushButton#openImageButton:pressed {
    background: @border;
}
QToolButton#themeButton {
    background: transparent;
    border: 1px solid transparent;
    border-radius: 15px;
    padding: 0px;
}
QToolButton#themeButton:hover {
    background: @hover;
    border-color: @border;
}
QComboBox#languageComboBox {
    background: @panel;
    border: 1px solid @border;
    border-radius: 15px;
    color: @ink;
    font-size: 12px;
    padding-left: 28px;
    padding-right: 22px;
}
QComboBox#languageComboBox:hover {
    border-color: @borderStrong;
}
QComboBox#languageComboBox::drop-down {
    border: none;
    width: 22px;
}
QComboBox#languageComboBox::down-arrow {
    image: none;
    width: 0px;
    height: 0px;
}

QFrame#canvasCard, QFrame#resultCard {
    background: @panel;
    border: 1px solid @border;
    border-radius: 16px;
}
QWidget#canvasHeader, QWidget#resultHeader {
    background: transparent;
}
QLabel#canvasTitle, QLabel#resultTitle {
    font-weight: bold;
    color: @ink;
}
QLabel#canvasTitle {
    font-size: 13px;
}
QLabel#resultTitle {
    font-size: 15px;
}
QLabel#canvasMeta {
    font-size: 11px;
    color: @ink3;
}
QLabel#canvasDot {
    background: @accent;
    border-radius: 3px;
}
QFrame#zoomGroup {
    background: @panel;
    border: 1px solid @border;
    border-radius: 9px;
}
QToolButton#zoomOutButton, QToolButton#zoomInButton, QToolButton#fitButton {
    background: transparent;
    border: none;
    color: @ink2;
    padding: 0px;
}
QToolButton#zoomOutButton:hover, QToolButton#zoomInButton:hover, QToolButton#fitButton:hover {
    background: @hover;
    color: @ink;
}
QToolButton#fitButton {
    font-size: 11px;
    padding: 0px 7px;
}
QLabel#zoomLabel {
    font-size: 12px;
    color: @ink2;
}
QFrame#zoomSep {
    background: @border;
}
QFrame#canvasChip {
    background: @panel;
    border: 1px solid @border;
    border-radius: 14px;
}
QLabel#canvasChipText {
    font-size: 11px;
    color: @ink2;
}
QWidget#canvasOverlay {
    background: @dim;
    border-bottom-left-radius: 15px;
    border-bottom-right-radius: 15px;
}
QFrame#loadingPill {
    background: @panel;
    border: 1px solid @border;
    border-radius: 20px;
}
QLabel#loadingPillText {
    font-size: 12px;
    color: @ink;
}

QLabel#countChip {
    background: @bg;
    border: 1px solid @border;
    border-radius: 11px;
    padding: 2px 8px;
    font-size: 11px;
    color: @ink2;
}
QPushButton#copyButton {
    background: @accent;
    color: @onAccent;
    border: 1px solid transparent;
    border-radius: 9px;
    padding: 0px 11px;
    font-size: 12px;
    font-weight: bold;
}
QPushButton#copyButton:hover {
    background: @accentHover;
}
QPushButton#copyButton:pressed {
    background: @accentHover;
}
QPushButton#copyButton:disabled {
    background: @hover;
    color: @ink3;
    border: 1px solid @border;
}
QToolButton#exportButton {
    background: @panel;
    border: 1px solid @border;
    border-radius: 9px;
    padding: 0px;
}
QToolButton#exportButton:hover {
    background: @hover;
}
QToolButton#exportButton:disabled {
    background: @panel;
    border-color: @border;
}
QPlainTextEdit#plainTextEdit {
    background: @panel;
    border: none;
    color: @ink;
    font-size: 14px;
    padding: 14px 10px 10px 20px;
    selection-background-color: @accentSoft;
    selection-color: @ink;
}
QScrollBar:vertical {
    background: transparent;
    width: 10px;
    margin: 8px 2px 8px 0px;
}
QScrollBar::handle:vertical {
    background: @borderStrong;
    border-radius: 3px;
    min-height: 36px;
}
QScrollBar::handle:vertical:hover {
    background: @ink3;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0px;
    background: transparent;
}
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    background: transparent;
}
QScrollBar:horizontal {
    height: 0px;
}
QWidget#loadingResultPage, QWidget#noResultPage {
    background: @panel;
}
QLabel#loadingResultLabel {
    font-size: 12px;
    color: @ink2;
}
QFrame#stateIconBox {
    background: @bg;
    border: 1px solid @border;
    border-radius: 18px;
}
QLabel#noResultTitle {
    font-size: 14px;
    font-weight: bold;
    color: @ink;
}
QLabel#noResultSub {
    font-size: 12px;
    color: @ink2;
}
QPushButton#reselectButton {
    background: @panel;
    border: 1px solid @border;
    border-radius: 9px;
    padding: 0px 12px;
    color: @ink;
    font-size: 12px;
}
QPushButton#reselectButton:hover {
    background: @hover;
    border-color: @borderStrong;
}
QPushButton#secondaryButton {
    background: @panel;
    border: 1px solid @border;
    border-radius: 9px;
    padding: 0px 11px;
    color: @ink;
    font-size: 12px;
}
QPushButton#secondaryButton:hover {
    background: @hover;
    border-color: @borderStrong;
}
QToolButton#translateButton {
    background: @panel;
    border: 1px solid @border;
    border-radius: 9px;
    padding: 0px;
}
QToolButton#translateButton:hover {
    background: @hover;
    border-color: @borderStrong;
}
QToolButton#translateButton:disabled {
    background: @panel;
    border-color: @border;
}
QFrame#resultFooter {
    border-top: 1px solid @border;
    background: transparent;
}
QLabel#statusLabel {
    font-size: 11px;
    color: @ink2;
}
QLabel#modelLabel {
    font-size: 11px;
    color: @ink3;
}
QLabel#statusDot {
    border-radius: 3px;
    background: @ink3;
}
QLabel#statusDot[state="ok"] {
    background: @success;
}
QLabel#statusDot[state="loading"] {
    background: @accent;
}
QLabel#statusDot[state="muted"] {
    background: @ink3;
}

QPushButton#emptyOpenButton {
    background: @accent;
    color: @onAccent;
    border: 1px solid transparent;
    border-radius: 11px;
    padding: 0px 18px;
    font-size: 13px;
    font-weight: bold;
}
QPushButton#emptyOpenButton:hover {
    background: @accentHover;
}
QPushButton#emptyPasteButton {
    background: @panel;
    border: 1px solid @border;
    border-radius: 11px;
    padding: 0px 18px;
    color: @ink;
    font-size: 13px;
}
QPushButton#emptyPasteButton:hover {
    background: @hover;
    border-color: @borderStrong;
}
QLabel#emptyTitle {
    font-size: 22px;
    font-weight: bold;
    color: @ink;
}
QLabel#emptySubtitle {
    font-size: 13px;
    color: @ink2;
}
QLabel#emptyPrivacy {
    font-size: 11px;
    color: @ink3;
}

QFrame#toastFrame {
    background: #26221B;
    border: 1px solid #3A342B;
    border-radius: 19px;
}
QLabel#toastText {
    color: #F6F2E9;
    font-size: 12px;
}
QLabel#toastTickBox {
    background: @accent;
    border-radius: 9px;
}

QMenu {
    background: @panel;
    border: 1px solid @border;
    padding: 4px;
}
QMenu::item {
    padding: 6px 18px 6px 12px;
    border-radius: 6px;
    color: @ink;
}
QMenu::item:selected {
    background: @accentSoft;
    color: @accentInk;
}
QMenu::item:disabled {
    color: @ink3;
}
QMenu::separator {
    height: 1px;
    background: @border;
    margin: 4px 2px;
}
)QSS";
    return applyTokens(QString::fromUtf8(raw), t);
}
