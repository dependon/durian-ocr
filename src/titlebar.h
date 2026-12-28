#ifndef DURIAN_TITLEBAR_H
#define DURIAN_TITLEBAR_H

#include <QComboBox>
#include <QLabel>
#include <QPoint>
#include <QPushButton>
#include <QToolButton>
#include <QWidget>

class QFrame;

#include "theme.h"

class LanguageComboBox : public QComboBox
{
    Q_OBJECT
public:
    explicit LanguageComboBox(QWidget *parent = nullptr);
    void setIconColor(const QColor &color);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QColor m_iconColor;
};

class TitleBar : public QWidget
{
    Q_OBJECT
public:
    explicit TitleBar(QWidget *parent = nullptr);

    void applyTheme(const ThemeTokens &t);
    void setFileInfo(const QString &name, const QSize &imageSize);
    void clearFileInfo();
    void setWorkspaceMode(bool workspace);
    void setMaximized(bool maximized);

    LanguageComboBox *languageCombo() const { return m_languageCombo; }

signals:
    void openImageRequested();
    void themeToggleRequested();
    void languageChanged(const QString &text);
    void minimizeRequested();
    void maximizeRequested();
    void closeRequested();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void toggleMaximize();
    void updatePopupStyle();

    QLabel *m_brandIcon{nullptr};
    QLabel *m_brandName{nullptr};
    QFrame *m_divider{nullptr};
    QWidget *m_fileBox{nullptr};
    QLabel *m_fileIcon{nullptr};
    QLabel *m_fileName{nullptr};
    QLabel *m_fileDot{nullptr};
    QLabel *m_fileMeta{nullptr};

    QToolButton *m_themeButton{nullptr};
    LanguageComboBox *m_languageCombo{nullptr};
    QPushButton *m_openButton{nullptr};
    QToolButton *m_minButton{nullptr};
    QToolButton *m_maxButton{nullptr};
    QToolButton *m_closeButton{nullptr};

    ThemeTokens m_tokens;
    bool m_maximized = false;
    bool m_dragging = false;
    QPoint m_dragOffset;
};

#endif // DURIAN_TITLEBAR_H
