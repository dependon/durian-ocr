#ifndef DURIAN_ICONS_H
#define DURIAN_ICONS_H

#include <QColor>
#include <QIcon>
#include <QRectF>

class QPainter;

enum class UiIcon {
    AppMark,
    Image,
    ImagePlus,
    Globe,
    ChevronDown,
    Copy,
    Download,
    Minus,
    Plus,
    Fit,
    WinMin,
    WinMax,
    WinRestore,
    WinClose,
    Sun,
    Moon,
    Sparkle,
    Lock,
    Paste,
    Folder,
    TextOff,
    Check
};

// 用 QPainter 绘制单色线性图标，避免依赖 SVG 图片插件
QIcon uiIcon(UiIcon id, const QColor &color, int px = 18);
QPixmap appMarkPixmap(int px = 26);
// 直接在 painter 的 rect 区域里绘制图标（20x20 坐标系自适应）
void paintUiIcon(QPainter *painter, UiIcon id, const QColor &color, const QRectF &rect);

#endif // DURIAN_ICONS_H
