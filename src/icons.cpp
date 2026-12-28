#include "icons.h"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QtMath>

static void drawGlyph(QPainter *p, UiIcon id, const QColor &color);

void paintUiIcon(QPainter *painter, UiIcon id, const QColor &color, const QRectF &rect)
{
    if (!painter) {
        return;
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    const qreal side = qMin(rect.width(), rect.height());
    painter->translate(rect.center());
    painter->scale(side / 20.0, side / 20.0);
    painter->translate(-10.0, -10.0);
    drawGlyph(painter, id, color);
    painter->restore();
}

static void drawGlyph(QPainter *p, UiIcon id, const QColor &color)
{
    QPen pen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p->setPen(pen);
    p->setBrush(Qt::NoBrush);

    switch (id) {
    case UiIcon::Image: {
        QPainterPath rect;
        rect.addRoundedRect(QRectF(3, 4, 14, 12), 2.2, 2.2);
        p->drawPath(rect);
        p->drawEllipse(QPointF(7.4, 8.4), 1.25, 1.25);
        QPainterPath hill;
        hill.moveTo(3.6, 13.8);
        hill.lineTo(7.4, 10.0);
        hill.lineTo(10.2, 12.8);
        hill.lineTo(12.6, 10.4);
        hill.lineTo(16.2, 13.8);
        p->drawPath(hill);
        break;
    }
    case UiIcon::ImagePlus: {
        QPainterPath frame;
        frame.moveTo(11.0, 4.0);
        frame.lineTo(5.2, 4.0);
        frame.quadTo(3.0, 4.0, 3.0, 6.2);
        frame.lineTo(3.0, 13.8);
        frame.quadTo(3.0, 16.0, 5.2, 16.0);
        frame.lineTo(12.8, 16.0);
        frame.quadTo(15.0, 16.0, 15.0, 13.8);
        frame.lineTo(15.0, 10.0);
        p->drawPath(frame);
        p->drawLine(QPointF(3.6, 13.6), QPointF(7.0, 10.2));
        p->drawLine(QPointF(7.0, 10.2), QPointF(9.7, 12.9));
        p->drawLine(QPointF(9.7, 12.9), QPointF(11.5, 11.1));
        p->drawLine(QPointF(15.5, 3.0), QPointF(15.5, 8.0));
        p->drawLine(QPointF(13.0, 5.5), QPointF(18.0, 5.5));
        break;
    }
    case UiIcon::Globe: {
        p->drawEllipse(QPointF(10, 10), 6.8, 6.8);
        p->drawLine(QPointF(3.4, 10), QPointF(16.6, 10));
        QPainterPath meridian;
        meridian.moveTo(10, 3.2);
        meridian.cubicTo(12.0, 5.1, 13.0, 7.4, 13.0, 10.0);
        meridian.cubicTo(13.0, 12.6, 12.0, 14.9, 10, 16.8);
        meridian.cubicTo(8.0, 14.9, 7.0, 12.6, 7.0, 10.0);
        meridian.cubicTo(7.0, 7.4, 8.0, 5.1, 10, 3.2);
        p->drawPath(meridian);
        break;
    }
    case UiIcon::ChevronDown: {
        p->drawLine(QPointF(5.5, 8.0), QPointF(10.0, 12.5));
        p->drawLine(QPointF(10.0, 12.5), QPointF(14.5, 8.0));
        break;
    }
    case UiIcon::Copy: {
        QPainterPath r;
        r.addRoundedRect(QRectF(7, 7, 9, 9), 2, 2);
        p->drawPath(r);
        QPainterPath back;
        back.moveTo(4.0, 12.5);
        back.lineTo(4.0, 6.0);
        back.quadTo(4.0, 4.0, 6.0, 4.0);
        back.lineTo(12.5, 4.0);
        p->drawPath(back);
        break;
    }
    case UiIcon::Download: {
        p->drawLine(QPointF(10, 3.5), QPointF(10, 12.7));
        p->drawLine(QPointF(6.4, 9.1), QPointF(10, 12.7));
        p->drawLine(QPointF(13.6, 9.1), QPointF(10, 12.7));
        p->drawLine(QPointF(4, 16), QPointF(16, 16));
        break;
    }
    case UiIcon::Minus:
        p->drawLine(QPointF(5, 10), QPointF(15, 10));
        break;
    case UiIcon::Plus:
        p->drawLine(QPointF(10, 5), QPointF(10, 15));
        p->drawLine(QPointF(5, 10), QPointF(15, 10));
        break;
    case UiIcon::Fit: {
        QPainterPath path;
        path.moveTo(4.0, 7.5);
        path.lineTo(4.0, 5.2);
        path.quadTo(4.0, 4.0, 5.2, 4.0);
        path.lineTo(7.5, 4.0);
        path.moveTo(12.5, 4.0);
        path.lineTo(14.8, 4.0);
        path.quadTo(16.0, 4.0, 16.0, 5.2);
        path.lineTo(16.0, 7.5);
        path.moveTo(16.0, 12.5);
        path.lineTo(16.0, 14.8);
        path.quadTo(16.0, 16.0, 14.8, 16.0);
        path.lineTo(12.5, 16.0);
        path.moveTo(7.5, 16.0);
        path.lineTo(5.2, 16.0);
        path.quadTo(4.0, 16.0, 4.0, 14.8);
        path.lineTo(4.0, 12.5);
        p->drawPath(path);
        break;
    }
    case UiIcon::WinMin:
        p->drawLine(QPointF(5.5, 10), QPointF(14.5, 10));
        break;
    case UiIcon::WinMax: {
        QPainterPath r;
        r.addRoundedRect(QRectF(5.5, 5.5, 9, 9), 1.2, 1.2);
        p->drawPath(r);
        break;
    }
    case UiIcon::WinRestore: {
        QPainterPath front;
        front.addRoundedRect(QRectF(4.5, 7.5, 8, 8), 1.2, 1.2);
        p->drawPath(front);
        QPainterPath back;
        back.moveTo(7.5, 7.5);
        back.lineTo(7.5, 5.7);
        back.quadTo(7.5, 4.5, 8.7, 4.5);
        back.lineTo(14.3, 4.5);
        back.quadTo(15.5, 4.5, 15.5, 5.7);
        back.lineTo(15.5, 11.3);
        back.quadTo(15.5, 12.5, 14.3, 12.5);
        back.lineTo(12.5, 12.5);
        p->drawPath(back);
        break;
    }
    case UiIcon::WinClose:
        p->drawLine(QPointF(5.5, 5.5), QPointF(14.5, 14.5));
        p->drawLine(QPointF(14.5, 5.5), QPointF(5.5, 14.5));
        break;
    case UiIcon::Sun: {
        p->drawEllipse(QPointF(10, 10), 3.0, 3.0);
        for (int i = 0; i < 8; ++i) {
            const qreal a = i * 3.14159265358979323846 / 4.0;
            const QPointF dir(qCos(a), qSin(a));
            p->drawLine(QPointF(10, 10) + dir * 5.0, QPointF(10, 10) + dir * 6.8);
        }
        break;
    }
    case UiIcon::Moon: {
        QPainterPath path;
        path.moveTo(14.6, 12.8);
        path.cubicTo(13.6, 13.3, 12.5, 13.6, 11.3, 13.6);
        path.cubicTo(8.2, 13.6, 5.8, 11.2, 5.8, 8.1);
        path.cubicTo(5.8, 6.9, 6.1, 5.8, 6.6, 4.8);
        path.cubicTo(4.1, 5.9, 2.4, 8.4, 2.4, 11.3);
        path.cubicTo(2.4, 14.9, 5.3, 17.8, 8.9, 17.8);
        path.cubicTo(11.7, 17.8, 14.1, 16.0, 14.6, 12.8);
        path.closeSubpath();
        p->drawPath(path);
        break;
    }
    case UiIcon::Sparkle: {
        QPainterPath path;
        path.moveTo(10, 2.6);
        path.lineTo(11.6, 7.6);
        path.lineTo(16.6, 9.2);
        path.lineTo(11.6, 10.8);
        path.lineTo(10, 15.8);
        path.lineTo(8.4, 10.8);
        path.lineTo(3.4, 9.2);
        path.lineTo(8.4, 7.6);
        path.closeSubpath();
        p->drawPath(path);
        break;
    }
    case UiIcon::Lock: {
        QPainterPath body;
        body.addRoundedRect(QRectF(4.5, 9.0, 11, 8.0), 2.0, 2.0);
        p->drawPath(body);
        QPainterPath shackle;
        shackle.moveTo(7.0, 9.0);
        shackle.lineTo(7.0, 6.6);
        shackle.cubicTo(7.0, 4.9, 8.3, 3.6, 10.0, 3.6);
        shackle.cubicTo(11.7, 3.6, 13.0, 4.9, 13.0, 6.6);
        shackle.lineTo(13.0, 9.0);
        p->drawPath(shackle);
        break;
    }
    case UiIcon::Paste: {
        QPainterPath r;
        r.addRoundedRect(QRectF(5, 4.5, 10, 12.5), 2, 2);
        p->drawPath(r);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(7.5, 2.8, 5, 3.2), 1.2, 1.2);
        p->drawPath(clip);
        p->drawLine(QPointF(8, 9.5), QPointF(12, 9.5));
        p->drawLine(QPointF(8, 12.3), QPointF(10.6, 12.3));
        break;
    }
    case UiIcon::Folder: {
        QPainterPath path;
        path.moveTo(3.0, 6.2);
        path.quadTo(3.0, 4.5, 4.7, 4.5);
        path.lineTo(7.9, 4.5);
        path.lineTo(9.5, 6.3);
        path.lineTo(15.3, 6.3);
        path.quadTo(17.0, 6.3, 17.0, 8.0);
        path.lineTo(17.0, 13.8);
        path.quadTo(17.0, 15.5, 15.3, 15.5);
        path.lineTo(4.7, 15.5);
        path.quadTo(3.0, 15.5, 3.0, 13.8);
        path.closeSubpath();
        p->drawPath(path);
        break;
    }
    case UiIcon::TextOff: {
        p->drawLine(QPointF(4.5, 5.5), QPointF(15.5, 5.5));
        p->drawLine(QPointF(10, 5.5), QPointF(10, 9.5));
        p->drawLine(QPointF(6.5, 15.5), QPointF(13.5, 15.5));
        p->drawLine(QPointF(8.0, 11.5), QPointF(12.0, 11.5));
        p->drawLine(QPointF(4.0, 4.0), QPointF(16.0, 16.0));
        break;
    }
    case UiIcon::Check: {
        p->drawLine(QPointF(4.8, 10.4), QPointF(8.1, 13.7));
        p->drawLine(QPointF(8.1, 13.7), QPointF(15.1, 6.7));
        break;
    }
    case UiIcon::AppMark:
        break;
    }
}

QPixmap appMarkPixmap(int px)
{
    const qreal dpr = 2.0;
    QPixmap pm(int(px * dpr), int(px * dpr));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(px / 32.0, px / 32.0);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(QStringLiteral("#E8A419")));
    p.drawRoundedRect(QRectF(0, 0, 32, 32), 9, 9);

    QPen stem(QColor(QStringLiteral("#2A1C06")), 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(stem);
    p.setBrush(Qt::NoBrush);
    p.drawLine(QPointF(16.4, 8.9), QPointF(18.35, 6.55));

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(QStringLiteral("#2A1C06")));
    p.drawEllipse(QRectF(8.2, 8.2, 15.6, 15.5));

    QPen textPen(QColor(QStringLiteral("#F6C453")), 1.45, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(textPen);
    p.drawLine(QPointF(11.6, 13.9), QPointF(20.4, 13.9));
    p.drawLine(QPointF(11.6, 16.1), QPointF(20.4, 16.1));
    p.drawLine(QPointF(13.8, 18.5), QPointF(18.2, 18.5));
    p.end();
    return pm;
}

QIcon uiIcon(UiIcon id, const QColor &color, int px)
{
    if (id == UiIcon::AppMark) {
        QIcon icon;
        icon.addPixmap(appMarkPixmap(px));
        return icon;
    }

    auto render = [id, color, px](const QColor &drawColor) {
        const qreal dpr = 2.0;
        QPixmap pm(int(px * dpr), int(px * dpr));
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        // 带 devicePixelRatio 的 QPixmap 其 QPainter 坐标已是逻辑像素
        p.scale(px / 20.0, px / 20.0);
        drawGlyph(&p, id, drawColor);
        p.end();
        return pm;
    };

    QIcon icon;
    icon.addPixmap(render(color), QIcon::Normal);
    icon.addPixmap(render(color), QIcon::Active);
    QColor disabledColor = color;
    disabledColor.setAlpha(110);
    icon.addPixmap(render(disabledColor), QIcon::Disabled);
    return icon;
}
