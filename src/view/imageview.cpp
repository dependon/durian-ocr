#include "imageview.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QGuiApplication>
#include <QDebug>
#include <QDragEnterEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineF>
#include <QMenu>
#include <QMimeData>
#include <QFileDialog>
#include <QMessageBox>
#include <QPainter>
#include <QThreadPool>
#include <QTimer>
#include <qmath.h>
#include <QObject>
#include <QGestureEvent>
#include <QPinchGesture>

#include <limits>

const qreal MAX_SCALE_FACTOR = 20.0;
const qreal MIN_SCALE_FACTOR = 0.029;
#define devicePixelRatioF  devicePixelRatio

namespace {

// 估算单个字符在行内的相对宽度，用于把鼠标位置映射为字符下标
qreal characterAdvance(QChar c)
{
    const ushort u = c.unicode();
    if (u >= 0x2E80) { // CJK 汉字、全角标点等
        return 1.0;
    }
    if (c.isSpace()) {
        return 0.5;
    }
    if ((u >= '0' && u <= '9') || (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z')) {
        return 0.56;
    }
    return 0.4; // 半角标点
}

qreal pointToSegmentDistance(const QPointF &p, const QPointF &a, const QPointF &b)
{
    const QPointF ab = b - a;
    const qreal len2 = QPointF::dotProduct(ab, ab);
    if (len2 <= 0.0) {
        return QLineF(p, a).length();
    }
    qreal t = QPointF::dotProduct(p - a, ab) / len2;
    t = qBound<qreal>(0.0, t, 1.0);
    const QPointF proj = a + ab * t;
    return QLineF(p, proj).length();
}

} // namespace

ImageView::ImageView(QWidget *parent):
    QGraphicsView(parent)
{
    setMouseTracking(true);
    if (viewport()) {
        viewport()->setMouseTracking(true);
    }
    setDragMode(ScrollHandDrag);
    setFocusPolicy(Qt::ClickFocus);
    QGraphicsScene *scene = new QGraphicsScene(this);
    setScene(scene);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    this->grabGesture(Qt::PinchGesture);
    setAttribute(Qt::WA_AcceptTouchEvents);
    viewport()->setCursor(Qt::OpenHandCursor);

    // 复制成功后的轻提示
    m_toast = new QLabel(viewport());
    m_toast->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_toast->setStyleSheet(QStringLiteral(
        "QLabel { background-color: rgba(30, 30, 30, 225); color: #ffffff;"
        " border-radius: 6px; padding: 5px 12px; }"));
    m_toast->hide();
    m_toastTimer = new QTimer(this);
    m_toastTimer->setSingleShot(true);
    connect(m_toastTimer, &QTimer::timeout, m_toast, &QWidget::hide);
}

ImageView::~ImageView()
{
    if (m_currentImage) {
        delete m_currentImage;
    }
}

void ImageView::openImage(const QString &path)
{
    if (scene()) {

        if (m_currentImage) {
            delete m_currentImage;
            m_currentImage = nullptr;
        }
        m_currentImage = new QImage(path);

        if (!m_currentImage->isNull()) {
            QPixmap pic = QPixmap::fromImage(*m_currentImage);

            clearOcrLines();
            scene()->clear();
            m_pixmapItem = new QGraphicsPixmapItem(pic);
            m_pixmapItem->setTransformationMode(Qt::SmoothTransformation);
            QRectF rect = m_pixmapItem->boundingRect();
            setSceneRect(rect);
            scene()->addItem(m_pixmapItem);
            fitWindow();
            m_currentPath = path;
        } else {
            //       App->setStackWidget(0);
        }
        m_FilterImage = image();
    }
}

void ImageView::openFilterImage(QImage img)
{
    clearOcrLines();
    if (!img.isNull() && scene()) {
        m_FilterImage = img;
    }
    QPixmap pic = QPixmap::fromImage(img);
    if (!pic.isNull()) {
        scene()->clear();
        m_pixmapItem = new QGraphicsPixmapItem(pic);
        m_pixmapItem->setTransformationMode(Qt::SmoothTransformation);
        QRectF rect = m_pixmapItem->boundingRect();
        setSceneRect(rect);
        scene()->addItem(m_pixmapItem);
        fitWindow();
    }


}
qreal ImageView::windowRelativeScale() const
{
    //替换撑满方案
    QRectF bf = sceneRect();
    if (1.0 * width() / height() > 1.0 * bf.width() / bf.height()) {
        return 1.0 * height() / bf.height();
    } else {
        return 1.0 * width() / bf.width();
    }
}
void ImageView::fitWindow()
{
    qreal wrs = windowRelativeScale();
    m_scal = wrs;
    resetTransform();
    scale(wrs, wrs);

    m_isFitImage = false;
    m_isFitWindow = true;

}

void ImageView::fitImage()
{
    resetTransform();
    m_scal = 1.0;
    scale(1, 1);
    m_isFitImage = true;
    m_isFitWindow = false;
}

void ImageView::RotateImage(const int &index)
{
    if (!m_pixmapItem && scene()) return;
    clearOcrLines();
    QPixmap pixmap = m_pixmapItem->pixmap();
    QTransform rotate;
    rotate.rotate(index);

    pixmap = pixmap.transformed(rotate, Qt::FastTransformation);
    pixmap.setDevicePixelRatio(devicePixelRatioF());
    scene()->clear();
    resetTransform();
    m_pixmapItem = new QGraphicsPixmapItem(pixmap);
    m_pixmapItem->setTransformationMode(Qt::SmoothTransformation);
    // Make sure item show in center of view after reload
    QRectF rect = m_pixmapItem->boundingRect();
    setSceneRect(rect);
    scene()->addItem(m_pixmapItem);

    autoFit();
    m_rotateAngel += index;

    m_FilterImage = image();


}



//void ImageView::openImage(QImage *img)
//{
//    if (!img->isNull() && scene()) {
//        QPixmap pic = QPixmap::fromImage(*img);
//        if (!pic.isNull()) {
//            scene()->clear();
//            m_pixmapItem = new QGraphicsPixmapItem(pic);
//            m_pixmapItem->setTransformationMode(Qt::SmoothTransformation);
//            QRectF rect = m_pixmapItem->boundingRect();
//            setSceneRect(rect);
//            scene()->addItem(m_pixmapItem);
//            fitWindow();
//        }
//    }
//}

qreal ImageView::imageRelativeScale() const
{
    return transform().m11() / devicePixelRatioF();
}
void ImageView::autoFit()
{
    if (image().isNull())
        return;

    QSize image_size = image().size();

    // change some code in graphicsitem.cpp line100.

    if ((image_size.width() >= width() || image_size.height() >= height() - 150) && width() > 0 &&
            height() > 0) {
        fitWindow();
    } else {
        fitImage();
    }

}

void ImageView::setOcrLines(const QVector<OcrTextLine> &lines)
{
    m_ocrLines = lines;
    m_hoverLine = -1;
    m_selecting = false;
    m_dragMoved = false;
    m_hasSelection = false;
    m_pressOnLine = false;
    m_anchorLine = -1;
    m_anchorChar = 0;
    m_focusLine = -1;
    m_focusChar = 0;
    setDragMode(QGraphicsView::ScrollHandDrag);
    applyPanelCursor();
    viewport()->update();
}

void ImageView::clearOcrLines()
{
    m_ocrLines.clear();
    m_hoverLine = -1;
    m_selecting = false;
    m_dragMoved = false;
    m_hasSelection = false;
    m_pressOnLine = false;
    m_anchorLine = -1;
    m_anchorChar = 0;
    m_focusLine = -1;
    m_focusChar = 0;
    setDragMode(QGraphicsView::ScrollHandDrag);
    if (viewport()) {
        viewport()->setCursor(Qt::OpenHandCursor);
        viewport()->update();
    }
}

QString ImageView::allText() const
{
    QStringList parts;
    for (const OcrTextLine &line : m_ocrLines) {
        if (!line.text.isEmpty()) {
            parts << line.text;
        }
    }
    return parts.join('\n');
}

QVector<qreal> ImageView::charBoundaries(const QString &text)
{
    QVector<qreal> boundaries;
    if (text.isEmpty()) {
        boundaries.append(0.0);
        return boundaries;
    }

    QVector<qreal> widths;
    widths.reserve(text.size());
    qreal total = 0.0;
    for (const QChar &c : text) {
        const qreal w = characterAdvance(c);
        widths.append(w);
        total += w;
    }

    boundaries.reserve(text.size() + 1);
    boundaries.append(0.0);
    if (total <= 0.0) {
        for (int i = 1; i <= text.size(); ++i) {
            boundaries.append(qreal(i) / text.size());
        }
        return boundaries;
    }

    qreal acc = 0.0;
    for (const qreal w : widths) {
        acc += w;
        boundaries.append(acc / total);
    }
    boundaries.last() = 1.0;
    return boundaries;
}

int ImageView::lineAtScenePos(const QPointF &scenePos, bool allowNearest) const
{
    if (m_ocrLines.isEmpty()) {
        return -1;
    }

    for (int i = 0; i < m_ocrLines.size(); ++i) {
        const QPolygonF &quad = m_ocrLines[i].quad;
        if (quad.size() >= 4 && quad.containsPoint(scenePos, Qt::OddEvenFill)) {
            return i;
        }
    }
    if (!allowNearest) {
        return -1;
    }

    int bestIndex = -1;
    qreal bestDistance = std::numeric_limits<qreal>::max();
    for (int i = 0; i < m_ocrLines.size(); ++i) {
        const QPolygonF &quad = m_ocrLines[i].quad;
        if (quad.size() < 4) {
            continue;
        }
        qreal minDistance = std::numeric_limits<qreal>::max();
        for (int j = 0; j < quad.size(); ++j) {
            const QPointF &a = quad[j];
            const QPointF &b = quad[(j + 1) % quad.size()];
            minDistance = qMin(minDistance, pointToSegmentDistance(scenePos, a, b));
        }
        if (minDistance < bestDistance) {
            bestDistance = minDistance;
            bestIndex = i;
        }
    }
    return bestIndex;
}

int ImageView::charIndexAt(int lineIndex, const QPointF &scenePos) const
{
    if (lineIndex < 0 || lineIndex >= m_ocrLines.size()) {
        return 0;
    }
    const OcrTextLine &line = m_ocrLines[lineIndex];
    if (line.text.isEmpty() || line.quad.size() < 4) {
        return 0;
    }

    // 把点投影到行的上边（左上 -> 右上方向），得到 0..1 的比例
    const QPointF &p0 = line.quad[0];
    const QPointF &p1 = line.quad[1];
    const QPointF axis = p1 - p0;
    const qreal len2 = QPointF::dotProduct(axis, axis);
    qreal ratio = 0.0;
    if (len2 > 0.0) {
        ratio = QPointF::dotProduct(scenePos - p0, axis) / len2;
    }
    ratio = qBound<qreal>(0.0, ratio, 1.0);

    const QVector<qreal> boundaries = charBoundaries(line.text);
    int best = 0;
    qreal bestDistance = qAbs(boundaries[0] - ratio);
    for (int i = 1; i < boundaries.size(); ++i) {
        const qreal d = qAbs(boundaries[i] - ratio);
        if (d < bestDistance) {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

bool ImageView::selectionRange(int &startLine, int &startChar, int &endLine, int &endChar) const
{
    if (!m_hasSelection || m_anchorLine < 0 || m_focusLine < 0 || m_ocrLines.isEmpty()) {
        return false;
    }

    int sl = qBound(0, m_anchorLine, m_ocrLines.size() - 1);
    int el = qBound(0, m_focusLine, m_ocrLines.size() - 1);
    int sc = qBound(0, m_anchorChar, m_ocrLines[sl].text.size());
    int ec = qBound(0, m_focusChar, m_ocrLines[el].text.size());

    if (sl > el || (sl == el && sc > ec)) {
        qSwap(sl, el);
        qSwap(sc, ec);
    }

    startLine = sl;
    startChar = sc;
    endLine = el;
    endChar = ec;
    return true;
}

QString ImageView::selectedText() const
{
    int startLine = -1;
    int startChar = 0;
    int endLine = -1;
    int endChar = 0;
    if (!selectionRange(startLine, startChar, endLine, endChar)) {
        return QString();
    }

    if (startLine == endLine) {
        return m_ocrLines[startLine].text.mid(startChar, endChar - startChar);
    }

    QStringList parts;
    const QString first = m_ocrLines[startLine].text.mid(startChar);
    if (!first.isEmpty()) {
        parts << first;
    }
    for (int i = startLine + 1; i < endLine; ++i) {
        if (!m_ocrLines[i].text.isEmpty()) {
            parts << m_ocrLines[i].text;
        }
    }
    const QString last = m_ocrLines[endLine].text.left(endChar);
    if (!last.isEmpty()) {
        parts << last;
    }
    return parts.join('\n');
}

void ImageView::selectAllText()
{
    if (m_ocrLines.isEmpty()) {
        return;
    }
    m_anchorLine = 0;
    m_anchorChar = 0;
    m_focusLine = m_ocrLines.size() - 1;
    m_focusChar = m_ocrLines.last().text.size();
    m_hasSelection = true;
    viewport()->update();
}

void ImageView::selectWholeLine(int lineIndex)
{
    if (lineIndex < 0 || lineIndex >= m_ocrLines.size()) {
        return;
    }
    const QString text = m_ocrLines[lineIndex].text;
    if (text.isEmpty()) {
        return;
    }
    m_anchorLine = lineIndex;
    m_anchorChar = 0;
    m_focusLine = lineIndex;
    m_focusChar = text.size();
    m_hasSelection = true;
    m_hoverLine = lineIndex;
    copyText(text);
    viewport()->update();
}

void ImageView::copySelection()
{
    const QString text = selectedText();
    if (!text.isEmpty()) {
        copyText(text);
    }
}

void ImageView::copyText(const QString &text)
{
    if (text.isEmpty()) {
        return;
    }
    QClipboard *clipboard = QGuiApplication::clipboard();
    if (clipboard) {
        clipboard->setText(text);
        showCopyToast();
    }
}

void ImageView::clearTextSelection()
{
    if (!m_hasSelection && m_anchorLine < 0 && m_focusLine < 0) {
        return;
    }
    m_hasSelection = false;
    m_anchorLine = -1;
    m_anchorChar = 0;
    m_focusLine = -1;
    m_focusChar = 0;
    viewport()->update();
}

void ImageView::showCopyToast()
{
    if (!m_toast) {
        return;
    }
    m_toast->setText(tr("已复制"));
    m_toast->adjustSize();
    const int x = qMax(8, (viewport()->width() - m_toast->width()) / 2);
    const int y = qMax(8, viewport()->height() - m_toast->height() - 24);
    m_toast->move(x, y);
    m_toast->show();
    m_toast->raise();
    if (m_toastTimer) {
        m_toastTimer->start(1200);
    }
}

void ImageView::applyPanelCursor()
{
    if (m_selecting || m_hoverLine >= 0) {
        viewport()->setCursor(Qt::IBeamCursor);
    } else {
        viewport()->setCursor(Qt::OpenHandCursor);
    }
}

void ImageView::drawForeground(QPainter *painter, const QRectF &rect)
{
    QGraphicsView::drawForeground(painter, rect);
    if (!painter || m_ocrLines.isEmpty()) {
        return;
    }

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QColor selectionFill(0, 120, 255, 96);
    const QColor hoverFill(0, 120, 255, 26);
    const QColor hoverBorder(0, 120, 255, 180);

    // 鼠标悬停的行给出浅色提示，说明该区域可点击复制
    if (m_hoverLine >= 0 && m_hoverLine < m_ocrLines.size()) {
        const QPolygonF &quad = m_ocrLines[m_hoverLine].quad;
        if (quad.size() >= 4) {
            QPen pen(hoverBorder);
            pen.setCosmetic(true);
            pen.setWidthF(1.5);
            painter->setPen(pen);
            painter->setBrush(hoverFill);
            painter->drawPolygon(quad);
        }
    }

    int startLine = -1;
    int startChar = 0;
    int endLine = -1;
    int endChar = 0;
    if (selectionRange(startLine, startChar, endLine, endChar)) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(selectionFill);
        for (int i = startLine; i <= endLine && i < m_ocrLines.size(); ++i) {
            const OcrTextLine &line = m_ocrLines[i];
            if (line.quad.size() < 4 || line.text.isEmpty()) {
                continue;
            }
            const int from = (i == startLine) ? startChar : 0;
            const int to = (i == endLine) ? endChar : line.text.size();
            if (from >= to) {
                continue;
            }

            const QVector<qreal> boundaries = charBoundaries(line.text);
            const qreal fa = boundaries.at(qBound(0, from, boundaries.size() - 1));
            const qreal fb = boundaries.at(qBound(0, to, boundaries.size() - 1));
            if (fb <= fa) {
                continue;
            }

            const QPointF &p0 = line.quad[0]; // 左上
            const QPointF &p1 = line.quad[1]; // 右上
            const QPointF &p2 = line.quad[2]; // 右下
            const QPointF &p3 = line.quad[3]; // 左下
            const QPointF topStart = p0 + (p1 - p0) * fa;
            const QPointF topEnd = p0 + (p1 - p0) * fb;
            const QPointF bottomEnd = p3 + (p2 - p3) * fb;
            const QPointF bottomStart = p3 + (p2 - p3) * fa;

            QPolygonF highlight;
            highlight << topStart << topEnd << bottomEnd << bottomStart;
            painter->drawPolygon(highlight);
        }
    }

    painter->restore();
}

void ImageView::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton) {
        const QPointF scenePos = mapToScene(e->pos());
        const int lineIndex = lineAtScenePos(scenePos);
        m_pressViewPos = e->pos();

        if (lineIndex >= 0) {
            // 按在文字上：进入文本选区模式，不再平移图片
            setFocus(Qt::MouseFocusReason);
            setDragMode(QGraphicsView::NoDrag);
            m_selecting = true;
            m_dragMoved = false;
            m_pressOnLine = true;
            m_hasSelection = false;
            m_anchorLine = lineIndex;
            m_anchorChar = charIndexAt(lineIndex, scenePos);
            m_focusLine = lineIndex;
            m_focusChar = m_anchorChar;
            m_hoverLine = lineIndex;
            applyPanelCursor();
            viewport()->update();
            e->accept();
            return;
        }
        m_pressOnLine = false;
    }

    QGraphicsView::mousePressEvent(e);
    if (e->button() == Qt::LeftButton) {
        viewport()->setCursor(Qt::ClosedHandCursor);
    }
}

void ImageView::mouseMoveEvent(QMouseEvent *event)
{
    if (m_selecting && (event->buttons() & Qt::LeftButton)) {
        if ((event->pos() - m_pressViewPos).manhattanLength() > 3) {
            m_dragMoved = true;
        }
        if (m_dragMoved) {
            const QPointF scenePos = mapToScene(event->pos());
            const int lineIndex = lineAtScenePos(scenePos, true);
            if (lineIndex >= 0) {
                m_focusLine = lineIndex;
                m_focusChar = charIndexAt(lineIndex, scenePos);
                m_hasSelection = true;
                m_hoverLine = lineIndex;
                viewport()->update();
            }
        }
        event->accept();
        return;
    }

    // 非选区的左键拖动：保持原有拖动平移
    if (event->buttons() & Qt::LeftButton) {
        QGraphicsView::mouseMoveEvent(event);
        viewport()->setCursor(Qt::ClosedHandCursor);
        return;
    }

    // 无按键移动：检测悬停在文字行上，切换为文本光标
    const QPointF scenePos = mapToScene(event->pos());
    const int oldHover = m_hoverLine;
    m_hoverLine = lineAtScenePos(scenePos);
    if (m_hoverLine != oldHover) {
        viewport()->update();
    }
    applyPanelCursor();
}

void ImageView::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_selecting && e->button() == Qt::LeftButton) {
        m_selecting = false;
        m_pressOnLine = false;
        setDragMode(QGraphicsView::ScrollHandDrag);

        if (!m_dragMoved) {
            // 单击一行：选中并复制整行
            selectWholeLine(m_anchorLine);
        } else {
            copySelection();
        }

        m_hoverLine = lineAtScenePos(mapToScene(e->pos()));
        applyPanelCursor();
        viewport()->update();
        e->accept();
        return;
    }

    QGraphicsView::mouseReleaseEvent(e);
    if (e->button() == Qt::LeftButton) {
        const bool isClick = (e->pos() - m_pressViewPos).manhattanLength() <= 3;
        if (isClick && !m_pressOnLine) {
            // 在空白处单击：取消文字选区
            clearTextSelection();
        }
        m_pressOnLine = false;
        m_hoverLine = lineAtScenePos(mapToScene(e->pos()));
        applyPanelCursor();
        viewport()->update();
    }
}

void ImageView::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton) {
        const int lineIndex = lineAtScenePos(mapToScene(e->pos()));
        if (lineIndex >= 0) {
            // 双击同样复制整行；保持按下标记，避免随后的 release 误判为空白单击而清除选区
            m_pressOnLine = true;
            m_pressViewPos = e->pos();
            selectWholeLine(lineIndex);
            e->accept();
            return;
        }
    }
    QGraphicsView::mouseDoubleClickEvent(e);
}

void ImageView::contextMenuEvent(QContextMenuEvent *e)
{
    const QPointF scenePos = mapToScene(e->pos());
    const int lineIndex = lineAtScenePos(scenePos);
    const QString selected = selectedText();

    if (lineIndex < 0 && selected.isEmpty() && m_ocrLines.isEmpty()) {
        QGraphicsView::contextMenuEvent(e);
        return;
    }

    QMenu menu(this);
    QAction *copyLineAction = nullptr;
    QAction *copySelectionAction = nullptr;
    QAction *selectAllAction = nullptr;
    QAction *copyAllAction = nullptr;

    if (lineIndex >= 0) {
        copyLineAction = menu.addAction(tr("复制该行"));
    }
    if (!selected.isEmpty()) {
        copySelectionAction = menu.addAction(tr("复制选中文字"));
    }
    if (copyLineAction || copySelectionAction) {
        menu.addSeparator();
    }
    if (!m_ocrLines.isEmpty()) {
        selectAllAction = menu.addAction(tr("全选"));
        copyAllAction = menu.addAction(tr("复制全部文字"));
    }

    QAction *chosen = menu.exec(e->globalPos());
    if (chosen) {
        if (chosen == copyLineAction) {
            selectWholeLine(lineIndex);
        } else if (chosen == copySelectionAction) {
            copySelection();
        } else if (chosen == selectAllAction) {
            selectAllText();
        } else if (chosen == copyAllAction) {
            selectAllText();
            copyText(allText());
        }
    }
    e->accept();
}

void ImageView::keyPressEvent(QKeyEvent *e)
{
    if (e->matches(QKeySequence::Copy)) {
        copySelection();
        e->accept();
        return;
    }
    if (e->matches(QKeySequence::SelectAll)) {
        selectAllText();
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Escape) {
        clearTextSelection();
        e->accept();
        return;
    }
    QGraphicsView::keyPressEvent(e);
}

void ImageView::leaveEvent(QEvent *e)
{
    if (!m_selecting && m_hoverLine != -1) {
        m_hoverLine = -1;
        viewport()->update();
    }
    if (!m_selecting) {
        viewport()->setCursor(Qt::ArrowCursor);
    }
    QGraphicsView::leaveEvent(e);
}

bool ImageView::event(QEvent *event)
{
    if (event->type() == QEvent::Gesture) {
        return gestureEvent(static_cast<QGestureEvent *>(event));
    }
    return QGraphicsView::event(event);
}

bool ImageView::gestureEvent(QGestureEvent *event)
{
//    if (QGesture *swipe = event->gesture(Qt::SwipeGesture)) //滑动逻辑
//        swipeTriggered(static_cast<QSwipeGesture *>(swipe));
    if (QGesture *pinch = event->gesture(Qt::PinchGesture))//双指捏合
        pinchTriggered(static_cast<QPinchGesture *>(pinch));
    return true;
}


const QImage ImageView::image()
{
    if (m_pixmapItem) {
        return m_pixmapItem->pixmap().toImage();
    } else {
        return QImage();
    }
}

void ImageView::resizeEvent(QResizeEvent *event)
{

    return QGraphicsView::resizeEvent(event);
}

void ImageView::wheelEvent(QWheelEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const int delta = event->angleDelta().y();
    const QPoint pos = event->position().toPoint();
#else
    const int delta = event->delta();
    const QPoint pos = event->pos();
#endif
    qreal factor = qPow(1.2, delta / 240.0);
    scaleAtPoint(pos, factor);

    event->accept();
}

void ImageView::handleGestureEvent(QGestureEvent *gesture)
{
    qDebug() << "------" << __FUNCTION__ << "";
    if (QGesture *pinch = gesture->gesture(Qt::PinchGesture))
        pinchTriggered(static_cast<QPinchGesture *>(pinch));
}

void ImageView::pinchTriggered(QPinchGesture *gesture)
{
    qDebug() << "------" << __FUNCTION__ << "";
    QPinchGesture::ChangeFlags changeFlags = gesture->changeFlags();
    //缩放手势
    if (changeFlags & QPinchGesture::ScaleFactorChanged) {
        QPoint pos = mapFromGlobal(gesture->centerPoint().toPoint());
        if (abs(gesture->scaleFactor() - 1) > 0.006) {
            qDebug() << "scaleFactor" << gesture->scaleFactor();
            scaleAtPoint(pos, gesture->scaleFactor());
        }
    }
}
void ImageView::scaleAtPoint(QPoint pos, qreal factor)
{
    // Remember zoom anchor point.
    const QPointF targetPos = pos;
    const QPointF targetScenePos = mapToScene(targetPos.toPoint());

    // Do the scaling.
    setScaleValue(factor);
    // Restore the zoom anchor point.
    //
    // The Basic idea here is we don't care how the scene is scaled or transformed,
    // we just want to restore the anchor point to the target position we've
    // remembered, in the coordinate of the view/viewport.
    const QPointF curPos = mapFromScene(targetScenePos);
    const QPointF centerPos = QPointF(width() / 2.0, height() / 2.0) + (curPos - targetPos);
    const QPointF centerScenePos = mapToScene(centerPos.toPoint());
    centerOn(static_cast<int>(centerScenePos.x()), static_cast<int>(centerScenePos.y()));
}
void ImageView::setScaleValue(qreal v)
{
    //由于矩阵被旋转，通过矩阵获取缩放因子，计算缩放比例错误，因此记录过程中的缩放因子来判断缩放比例
    m_scal *= v;
    qDebug() << m_scal;
    scale(v, v);
    // Rollback
    if (v < 1 && /*irs <= MIN_SCALE_FACTOR)*/m_scal < 0.03) {
        const qreal minv = MIN_SCALE_FACTOR / m_scal;
        // if (minv < 1.09) return;
        scale(minv, minv);
        m_scal *= minv;
    } else if (v > 1 && /*irs >= MAX_SCALE_FACTOR*/m_scal > 20) {
        const qreal maxv = MAX_SCALE_FACTOR / m_scal;
        scale(maxv, maxv);
        m_scal *= maxv;
    } else {
        m_isFitImage = false;
        m_isFitWindow = false;
    }

    emit scaled(m_scal * 100);
    emit showScaleLabel();

}
