/*
 *图像显示界面
*/
#ifndef IMAGEVIEW_H
#define IMAGEVIEW_H

#include <QGraphicsView>
#include <QVector>

#include "paddleocr-ncnn/paddleocr.h"

class QGraphicsPixmapItem;
class QGestureEvent;
class QPinchGesture;
class QLabel;
class QTimer;

class ImageView : public QGraphicsView
{
    Q_OBJECT
public:
    ImageView(QWidget *parent = nullptr);
    ~ImageView();
    //通过路径打开图片
    void openImage(const QString &path);

    //用于鼠标滚轮滑动
    qreal windowRelativeScale() const;
    qreal imageRelativeScale() const;
    void scaleAtPoint(QPoint pos, qreal factor);
    void setScaleValue(qreal v);
    //自适应窗口
    void autoFit();

    // OCR 文字层：把识别结果叠加到图片上，支持点选/拖选复制
    void setOcrLines(const QVector<OcrTextLine> &lines);
    void clearOcrLines();
    QVector<OcrTextLine> ocrLines() const { return m_ocrLines; }
    // 当前选中的文字（未选中时返回空串）
    QString selectedText() const;

    //鼠标移动事件
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void leaveEvent(QEvent *e) override;
    bool event(QEvent *event)override;
    bool gestureEvent(QGestureEvent *event);

    //返回当前图片img
    const QImage image();
    void openFilterImage(QImage img);
public slots:
    //适应窗口大小
    void fitWindow();
    //适应图片大小
    void fitImage();
    // 深色主题下对原图做柔化调暗（仅显示效果，不影响识别与保存的图片）
    void setDarkMode(bool dark);
    bool darkMode() const { return m_darkMode; }
    //旋转图片，感觉index角度，-为左，+为右
    void RotateImage(const int &index);
//    //打开该图片
//    void openImage(QImage *img);

    //窗口大小改变事件
    void resizeEvent(QResizeEvent *event) override;
    //鼠标滚轮事件
    void wheelEvent(QWheelEvent *event) override;
protected:
    //二指捏合功能的触屏事件
    void handleGestureEvent(QGestureEvent *gesture);
    void pinchTriggered(QPinchGesture *gesture);
    //在图片上方绘制选中/悬停高亮
    void drawForeground(QPainter *painter, const QRectF &rect) override;
signals:
    void scaled(qreal perc);
    void showScaleLabel();
    void copyFeedback();
private:
    // 命中图片上的某一行文字；allowNearest 为 true 时拖选会吸附到最近一行
    int lineAtScenePos(const QPointF &scenePos, bool allowNearest = false) const;
    // 把场景坐标映射成某一行内的字符边界下标（0..text.length()）
    int charIndexAt(int lineIndex, const QPointF &scenePos) const;
    // 规范化后的选区范围（按阅读顺序 start <= end）
    bool selectionRange(int &startLine, int &startChar, int &endLine, int &endChar) const;
    // 计算整行每个字符边界在行方向上的归一化位置（0..1）
    static QVector<qreal> charBoundaries(const QString &text);
    // 选中整行并复制其文字
    void selectWholeLine(int lineIndex);
    void selectAllText();
    void copySelection();
    void copyText(const QString &text);
    void clearTextSelection();
    void applyPanelCursor();
    QString allText() const;

    QString m_currentPath;//当前图片路径
    QGraphicsPixmapItem *m_pixmapItem{nullptr};//当前图像的item
    bool m_darkMode = false; //深色主题下对原图叠层调暗
    bool m_isFitImage = false;//是否适应图片
    bool m_isFitWindow = false;//是否适应窗口
    qreal m_scal = 1.0;
    int   m_rotateAngel = 0; //旋转角度
    QImage *m_currentImage{nullptr};//当前原始图像
    QImage m_FilterImage{nullptr};//当前处理的图像
    QImage m_lightContrastImage{nullptr};//亮度曝光度图像

    // OCR 文字层与选区状态
    QVector<OcrTextLine> m_ocrLines;
    int m_hoverLine = -1;
    bool m_selecting = false;
    bool m_dragMoved = false;
    bool m_hasSelection = false;
    bool m_pressOnLine = false;
    QPoint m_pressViewPos;
    int m_anchorLine = -1;
    int m_anchorChar = 0;
    int m_focusLine = -1;
    int m_focusChar = 0;

};

#endif // IMAGEVIEW_H
