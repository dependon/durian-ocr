#ifndef WIDGET_H
#define WIDGET_H

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QVector>
#include <QWidget>

#include <atomic>

#include "theme.h"
#include "paddleocr-ncnn/paddleocr.h"
#include "translate/translator.h"

class QComboBox;
class QFrame;
class QLabel;
class QPushButton;
class QShortcut;
class QSplitter;
class QStackedWidget;
class QThread;
class QTimer;
class QToolButton;
class CanvasPanel;
class DropZoneWidget;
class ImageView;
class ResultTextView;
class SkeletonWidget;
class Spinner;
class TitleBar;

class MainWidget : public QWidget
{
    Q_OBJECT
public:
    explicit MainWidget(QWidget *parent = nullptr);
    ~MainWidget() override;

    bool openImage(const QString &path);
    void openImage(const QImage &img, const QString &name = QString());

    void loadHtml(const QString &html);
    void loadString(const QString &string);
    void resultEmpty();

    ThemeMode themeMode() const { return m_theme; }
    void setThemeMode(ThemeMode mode, bool save = true);
    void toggleTheme();

    void pasteFromClipboard();
    void showCopyToast(const QString &text = QString());
    void setMaximized(bool maximized);
    bool isWorkspaceVisible() const;

signals:
    void sigResult(const QString &, const QVector<OcrTextLine> &lines);
    void sigInternalResult(quint64 id, const QString &text, const QVector<OcrTextLine> &lines, int elapsedMs);
    void minimizeRequested();
    void maximizeToggleRequested();
    void closeRequested();
    void themeChanged(ThemeMode mode);

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void handleInternalResult(quint64 id, const QString &text, const QVector<OcrTextLine> &lines, int elapsedMs);
    void slotCopy();
    void slotExport();
    void slotTranslate();
    void onCurrentTextChanged(const QString &text);
    void chooseImageFile();

private:
    void setupUi();
    void setupConnections();
    void applyTheme(ThemeMode mode);
    void refreshIcons();
    void showEmptyPage();
    void setResultLoadingState();
    void setResultEmptyState();
    void setResultTextState(const QString &text, const QVector<OcrTextLine> &lines, int elapsedMs);
    void startWorker(const QImage &image, quint64 requestId);
    void updateStatus(const QString &state, const QString &statusText, const QString &modelText);
    void updateToastPosition();
    void updateLanguageLabel();
    void updateCanvasChip();
    void showSourceResult();
    ResultTextView *activeTextView() const;
    void fitImageToView();
    QString languageDisplayName(PaddleOCRApp::Languages lang) const;
    int cursorForEdges(int edges) const;
    void stopLoadingAnimations();

    TitleBar *m_titleBar{nullptr};
    QStackedWidget *m_pages{nullptr};
    QWidget *m_emptyPage{nullptr};
    QWidget *m_workspacePage{nullptr};
    DropZoneWidget *m_dropZone{nullptr};

    QSplitter *m_splitter{nullptr};
    QFrame *m_canvasCard{nullptr};
    QFrame *m_resultCard{nullptr};

    CanvasPanel *m_canvasPanel{nullptr};
    ImageView *m_imageview{nullptr};
    QLabel *m_canvasMeta{nullptr};
    QLabel *m_zoomLabel{nullptr};
    QToolButton *m_zoomOutBtn{nullptr};
    QToolButton *m_zoomInBtn{nullptr};
    QToolButton *m_fitButton{nullptr};

    QLabel *m_countChip{nullptr};
    QPushButton *m_copyBtn{nullptr};
    QToolButton *m_exportBtn{nullptr};
    QToolButton *m_translateBtn{nullptr};
    QLabel *m_resultTitle{nullptr};
    QStackedWidget *m_resultStack{nullptr};
    QWidget *m_loadingPage{nullptr};
    QWidget *m_noResultPage{nullptr};
    QWidget *m_translatedPage{nullptr};
    QLabel *m_translationDirLabel{nullptr};
    ResultTextView *m_plainTextEdit{nullptr};
    ResultTextView *m_translatedTextEdit{nullptr};
    QString m_sourceText;
    QString m_translationText;
    bool m_showingTranslation = false;
    Spinner *m_resultSpinner{nullptr};
    SkeletonWidget *m_skeleton{nullptr};
    QLabel *m_statusDot{nullptr};
    QLabel *m_statusLabel{nullptr};
    QLabel *m_modelLabel{nullptr};
    QPushButton *m_reselectBtn{nullptr};

    QFrame *m_toast{nullptr};
    QLabel *m_toastTick{nullptr};
    QLabel *m_toastText{nullptr};
    QTimer *m_toastTimer{nullptr};

    QThread *m_loadImagethread{nullptr};
    std::atomic<int> m_isEndThread{1};
    quint64 m_requestId = 0;
    bool m_ocrRunning = false;
    bool m_hasPending = false;
    QImage m_pendingImage;
    QString m_pendingName;
    quint64 m_pendingId = 0;

    QImage m_sourceImage;
    QString m_imgName;
    bool m_hasImage = false;
    bool m_isLoading = false;
    bool m_splitterInitialized = false;
    int m_chipLineCount = -1;

    ThemeMode m_theme = ThemeMode::Light;

    QShortcut *m_scAddView = nullptr;
    QShortcut *m_scReduceView = nullptr;

    // 无边框窗口边缘缩放
    bool m_resizing = false;
    int m_resizeEdges = 0;
    QRect m_resizeStartGeo;
    QPoint m_resizeStartGlobal;
    bool m_cursorOnEdge = false;
};

#endif // WIDGET_H
