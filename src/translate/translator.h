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

    static Translator *instance();
    ~Translator();

    // Locate bundled models under assets/translate relative to the executable.
    void initialize(const QString &modelRoot = QString());

    bool isLoaded(Direction dir) const;
    bool hasAnyModel() const;

    // Synchronous translation; blocks the calling thread (call from a worker thread).
    bool translate(const QString &text, Direction dir, QString *output = nullptr, QString *error = nullptr);

    static Direction detectDirection(const QString &text, Direction preferred = Direction::Auto);
    static QString directionLabel(Direction dir);

private:
    Translator();

    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

#endif // DURIAN_TRANSLATOR_H
