#ifndef DURIAN_THEME_H
#define DURIAN_THEME_H

#include <QColor>
#include <QFont>
#include <QString>

enum class ThemeMode {
    Light,
    Dark
};

struct ThemeTokens {
    ThemeMode mode = ThemeMode::Light;
    bool dark = false;

    QString bg;
    QString panel;
    QString panel2;
    QString border;
    QString borderStrong;
    QString ink;
    QString ink2;
    QString ink3;
    QString accent;
    QString accentHover;
    QString accentSoft;
    QString accentInk;
    QString onAccent;
    QString success;
    QString successSoft;
    QString danger;
    QString dangerSoft;
    QString hover;
    QString gridDot;
    QString dimCss;

    QColor inkColor() const { return QColor(ink); }
    QColor ink2Color() const { return QColor(ink2); }
    QColor ink3Color() const { return QColor(ink3); }
    QColor accentColor() const { return QColor(accent); }
    QColor onAccentColor() const { return QColor(onAccent); }
    QColor panelColor() const { return QColor(panel); }
    QColor panel2Color() const { return QColor(panel2); }
    QColor borderColor() const { return QColor(border); }
    QColor borderStrongColor() const { return QColor(borderStrong); }
    QColor successColor() const { return QColor(success); }
    QColor dangerColor() const { return QColor(danger); }
    QColor hoverColor() const { return QColor(hover); }
    QColor gridDotColor() const { return QColor(gridDot); }
    QColor accentSoftColor() const { return QColor(accentSoft); }
    QColor accentInkColor() const { return QColor(accentInk); }
};

ThemeTokens themeTokens(ThemeMode mode);
ThemeMode loadThemePreference();
void saveThemePreference(ThemeMode mode);

QString uiFontFamily();
QFont uiFont(int pixelSize, bool bold = false);

// 全局 QSS（不含平台相关样式），通过 @token 模板替换生成
QString buildAppStyleSheet(const ThemeTokens &t);

#endif // DURIAN_THEME_H
