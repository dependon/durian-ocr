#include "translator.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>

#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <ctranslate2/translator.h>
#include <sentencepiece_processor.h>

namespace {

struct DirectionModel {
    std::unique_ptr<ctranslate2::Translator> translator;
    sentencepiece::SentencePieceProcessor sourceSp;
    sentencepiece::SentencePieceProcessor targetSp;
    bool valid = false;
};

} // namespace

struct Translator::Impl
{
    std::mutex mutex;
    std::unique_ptr<DirectionModel> models[2];
    QString root;

    std::unique_ptr<DirectionModel> load(const QString &dir)
    {
        const QString modelFile = dir + QStringLiteral("/model.bin");
        const QString srcSp = dir + QStringLiteral("/source.spm");
        const QString tgtSp = dir + QStringLiteral("/target.spm");
        const QString vocab = dir + QStringLiteral("/shared_vocabulary.json");
        for (const QString &f : {modelFile, srcSp, tgtSp, vocab}) {
            if (!QFile::exists(f)) {
                return nullptr;
            }
        }
        auto m = std::make_unique<DirectionModel>();
        try {
            ctranslate2::ReplicaPoolConfig config;
            config.num_threads_per_replica = 2;
            m->translator = std::make_unique<ctranslate2::Translator>(
                QDir::toNativeSeparators(dir).toStdString(),
                ctranslate2::Device::CPU,
                ctranslate2::ComputeType::DEFAULT,
                std::vector<int>{0},
                false,
                config);
            if (!m->sourceSp.Load(srcSp.toStdString()).ok() ||
                !m->targetSp.Load(tgtSp.toStdString()).ok()) {
                qWarning("Translator: failed to load SentencePiece in %s", qPrintable(dir));
                return nullptr;
            }
            m->valid = true;
            return m;
        } catch (const std::exception &e) {
            qWarning("Translator: failed to load CTranslate2 model %s: %s", qPrintable(dir), e.what());
            return nullptr;
        }
    }

    DirectionModel *session(Direction dir)
    {
        const int key = dir == Direction::ZhToEn ? 0 : 1;
        return (models[key] && models[key]->valid) ? models[key].get() : nullptr;
    }
};

Translator::Translator() : m_impl(std::make_unique<Impl>())
{
}

Translator::~Translator() = default;

Translator *Translator::instance()
{
    static Translator inst;
    return &inst;
}

void Translator::initialize(const QString &modelRoot)
{
    QString root = modelRoot;
    if (root.isEmpty()) {
        const QString exeDir = QCoreApplication::applicationDirPath();
        const QStringList candidates = {
            exeDir + QStringLiteral("/assets/translate"),
            exeDir + QStringLiteral("/../assets/translate"),
            exeDir + QStringLiteral("/../../assets/translate"),
            exeDir + QStringLiteral("/../share/durian-ocr/translate"),
            exeDir + QStringLiteral("/../share/durian-ocr/model/translate"),
            QDir::currentPath() + QStringLiteral("/assets/translate"),
            QStringLiteral("/usr/share/durian-ocr/translate"),
            QStringLiteral("/usr/share/durian-ocr/model/translate"),
        };
        for (const QString &c : candidates) {
            if (QFileInfo::exists(c)) {
                root = c;
                break;
            }
        }
    }
    if (root.isEmpty()) {
        qWarning("Translator: model root not found (exe dir: %s)", qPrintable(QCoreApplication::applicationDirPath()));
        return;
    }
    qDebug() << "Translator: loading models from" << root;

    std::lock_guard<std::mutex> lock(m_impl->mutex);
    m_impl->root = root;
    if (!m_impl->models[0]) {
        m_impl->models[0] = m_impl->load(root + QStringLiteral("/zh_en"));
    }
    if (!m_impl->models[1]) {
        m_impl->models[1] = m_impl->load(root + QStringLiteral("/en_zh"));
    }
}

bool Translator::isLoaded(Direction dir) const
{
    std::lock_guard<std::mutex> lock(m_impl->mutex);
    if (dir == Direction::Auto) {
        return m_impl->session(Direction::ZhToEn) != nullptr || m_impl->session(Direction::EnToZh) != nullptr;
    }
    if (dir == Direction::ZhToEn || dir == Direction::EnToZh) {
        return m_impl->session(dir) != nullptr;
    }
    return false;
}

bool Translator::hasAnyModel() const
{
    return isLoaded(Direction::Auto);
}

Translator::Direction Translator::detectDirection(const QString &text, Direction preferred)
{
    if (preferred == Direction::ZhToEn || preferred == Direction::EnToZh) {
        return preferred;
    }
    int cjk = 0;
    int latin = 0;
    for (const QChar &ch : text) {
        const ushort u = ch.unicode();
        if ((u >= 0x4E00 && u <= 0x9FFF) || (u >= 0x3400 && u <= 0x4DBF)) {
            ++cjk;
        } else if ((u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z')) {
            ++latin;
        }
    }
    return cjk > latin ? Direction::ZhToEn : Direction::EnToZh;
}

QString Translator::directionLabel(Direction dir)
{
    switch (dir) {
    case Direction::ZhToEn: return QStringLiteral("简体中文 → English");
    case Direction::EnToZh: return QStringLiteral("English → 简体中文");
    default: return QStringLiteral("自动检测");
    }
}

bool Translator::translate(const QString &text, Direction dir, QString *output, QString *error)
{
    if (output) output->clear();
    if (error) error->clear();

    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        if (error) *error = QStringLiteral("没有需要翻译的文字");
        return false;
    }

    const Direction actual = detectDirection(trimmed, dir);
    DirectionModel *m = nullptr;
    {
        std::lock_guard<std::mutex> lock(m_impl->mutex);
        m = m_impl->session(actual);
    }
    if (!m) {
        if (error) *error = QStringLiteral("离线翻译模型未加载（%1）").arg(directionLabel(actual));
        return false;
    }

    try {
        std::vector<std::string> tokens;
        if (!m->sourceSp.Encode(trimmed.toStdString(), &tokens).ok() || tokens.empty()) {
            if (error) *error = QStringLiteral("分词失败");
            return false;
        }

        // Marian/OPUS-MT expects an explicit source EOS token at the end.
        tokens.emplace_back("</s>");

        ctranslate2::TranslationOptions opts;
        opts.beam_size = 4;
        opts.max_decoding_length = 256;
        auto results = m->translator->translate_batch({tokens}, opts);
        if (results.empty() || results[0].hypotheses.empty()) {
            if (error) *error = QStringLiteral("翻译未返回结果");
            return false;
        }

        std::string decoded;
        if (!m->targetSp.Decode(results[0].hypotheses[0], &decoded).ok()) {
            decoded.clear();
            for (const std::string &piece : results[0].hypotheses[0]) {
                decoded += piece;
            }
            QString out = QString::fromStdString(decoded);
            out.replace(QString::fromUtf8("\xe2\x96\x81"), QStringLiteral(" "));
            if (output) *output = out.trimmed();
            return true;
        }
        if (output) *output = QString::fromStdString(decoded).trimmed();
        return true;
    } catch (const std::exception &e) {
        if (error) *error = QString::fromUtf8(e.what());
        return false;
    }
}
