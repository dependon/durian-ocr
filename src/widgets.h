#ifndef DURIAN_WIDGETS_H
#define DURIAN_WIDGETS_H

#include <QFrame>
#include <QImage>
#include <QLabel>
#include <QWidget>

#include "theme.h"

class QTimer;
class QPushButton;
class ImageView;

// 细线旋转加载指示器
class Spinner : public QWidget
{
    Q_OBJECT
public:
    explicit Spinner(QWidget *parent = nullptr);
    void setColor(const QColor &color);
    void start();
    void stop();

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    QTimer *m_timer{nullptr};
    qreal m_angle = 0.0;
    QColor m_color;
    bool m_running = false;
};

// 原图卡片里的点阵画布：透明 ImageView + 底部提示 chip + 加载遮罩
class CanvasPanel : public QWidget
{
    Q_OBJECT
public:
    explicit CanvasPanel(QWidget *parent = nullptr);

    ImageView *imageView() const { return m_view; }
    void applyTheme(const ThemeTokens &t);
    void setLoading(bool loading);
    void setChipText(const QString &html);
    void setChipVisible(bool visible);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void repositionChip();

    ImageView *m_view{nullptr};
    QWidget *m_overlay{nullptr};
    QFrame *m_chip{nullptr};
    QLabel *m_chipIcon{nullptr};
    QLabel *m_chipText{nullptr};
    Spinner *m_spinner{nullptr};
    ThemeTokens m_tokens;
    bool m_loading = false;
    bool m_chipVisible = false;
};

// 空状态插画：琥珀圆角方块 + 识图图标 + 右上角星标
class DropArt : public QWidget
{
    Q_OBJECT
public:
    explicit DropArt(QWidget *parent = nullptr);
    void applyTheme(const ThemeTokens &t);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    ThemeTokens m_tokens;
};

// 空状态拖放区
class DropZoneWidget : public QWidget
{
    Q_OBJECT
public:
    explicit DropZoneWidget(QWidget *parent = nullptr);
    void applyTheme(const ThemeTokens &t);
    void setDragOver(bool over);

signals:
    void openRequested();
    void pasteRequested();
    void imageDropped(const QImage &image, const QString &name);

protected:
    void paintEvent(QPaintEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    DropArt *m_art{nullptr};
    QPushButton *m_openButton{nullptr};
    QPushButton *m_pasteButton{nullptr};
    ThemeTokens m_tokens;
    bool m_dragOver = false;
};

// 识别中结果区的骨架占位
class SkeletonWidget : public QWidget
{
    Q_OBJECT
public:
    explicit SkeletonWidget(QWidget *parent = nullptr);
    void applyTheme(const ThemeTokens &t);

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    QTimer *m_timer{nullptr};
    ThemeTokens m_tokens;
    qreal m_phase = 0.0;
};

#endif // DURIAN_WIDGETS_H
