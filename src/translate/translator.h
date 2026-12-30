#ifndef DURIAN_TRANSLATOR_H
#define DURIAN_TRANSLATOR_H

#include <QString>
#include <QVector>
#include <memory>

// Offline neural translator backed by OPUS-MT (ONNX Runtime) + SentencePiece.
// All inference runs locally; no network access or text upload happens at runtime.
class Translator
{
public:
    enum class Direction {
        Auto,
        ZhToEn,
        EnToZh
    };

    // 文本主要语言（用于自动选择翻译方向 / 界面提示）
    enum class Language {
        Unknown,
        Chinese,
        English,
        Japanese,
        Korean,
        Other
    };

    static Translator *instance();
    ~Translator();

    // Locate bundled models under assets/translate relative to the executable.
    void initialize(const QString &modelRoot = QString());

    bool isLoaded(Direction dir) const;
    bool hasAnyModel() const;

    // Synchronous translation; blocks the calling thread (call from a worker thread).
    bool translate(const QString &text, Direction dir, QString *output = nullptr, QString *error = nullptr);

    // 基于 Unicode 文字系统统计识别文本主要语言（无需模型，纯本地）
    static Language detectLanguage(const QString &text);
    static QString languageName(Language lang);
    static Direction detectDirection(const QString &text, Direction preferred = Direction::Auto);
    static QString directionLabel(Direction dir);
    // 供界面展示的翻译方向说明；Auto 时基于语言检测，对暂不支持的语言返回提示文案
    static QString translateHint(const QString &text, Direction preferred = Direction::Auto);

private:
    Translator();

    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

#endif // DURIAN_TRANSLATOR_H
