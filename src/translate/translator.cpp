#include "translator.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QStringList>

#include <algorithm>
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

struct ScriptStats {
    int han = 0;        // 汉字（中日共用）
    int kana = 0;       // 平假名/片假名
    int hangul = 0;     // 韩文
    int latinWords = 0; // 拉丁词数（按连续字母计一个词）
    int latinLetters = 0;
    int otherLetters = 0; // 其他文字（西里尔、阿拉伯、泰文等）
};

bool isHan(uint cp)
{
    return (cp >= 0x3400 && cp <= 0x4DBF)
            || (cp >= 0x4E00 && cp <= 0x9FFF)
            || (cp >= 0xF900 && cp <= 0xFAFF)
            || (cp >= 0x20000 && cp <= 0x2FA1F);
}

bool isKana(uint cp)
{
    return (cp >= 0x3040 && cp <= 0x309F)
            || (cp >= 0x30A0 && cp <= 0x30FF)
            || (cp >= 0x31F0 && cp <= 0x31FF)
            || (cp >= 0xFF66 && cp <= 0xFF9D);
}

bool isHangul(uint cp)
{
    return (cp >= 0xAC00 && cp <= 0xD7AF)
            || (cp >= 0x1100 && cp <= 0x11FF)
            || (cp >= 0x3130 && cp <= 0x318F);
}

bool isLatinLetter(uint cp)
{
    return (cp >= 'A' && cp <= 'Z')
            || (cp >= 'a' && cp <= 'z')
            || (cp >= 0x00C0 && cp <= 0x024F)
            || (cp >= 0x1E00 && cp <= 0x1EFF);
}

bool isDigit(uint cp)
{
    return cp >= '0' && cp <= '9';
}

bool isOtherLetter(uint cp)
{
    return (cp >= 0x0370 && cp <= 0x03FF)   // 希腊文
            || (cp >= 0x0400 && cp <= 0x052F)   // 西里尔文
            || (cp >= 0x0590 && cp <= 0x05FF)   // 希伯来文
            || (cp >= 0x0600 && cp <= 0x06FF)   // 阿拉伯文
            || (cp >= 0x0750 && cp <= 0x077F)
            || (cp >= 0x0900 && cp <= 0x097F)   // 天城文
            || (cp >= 0x0980 && cp <= 0x09FF)
            || (cp >= 0x0A00 && cp <= 0x0A7F)
            || (cp >= 0x0B80 && cp <= 0x0BFF)
            || (cp >= 0x0C00 && cp <= 0x0C7F)
            || (cp >= 0x0D00 && cp <= 0x0D7F)
            || (cp >= 0x0E00 && cp <= 0x0E7F)   // 泰文
            || (cp >= 0x10A0 && cp <= 0x10FF)   // 格鲁吉亚文
            || (cp >= 0x1C90 && cp <= 0x1CBF);
}

ScriptStats analyzeScripts(const QString &text)
{
    ScriptStats s;
    bool inLatinWord = false;
    const QVector<uint> ucs4 = text.toUcs4();
    for (uint cp : ucs4) {
        if (isHan(cp)) {
            ++s.han;
            inLatinWord = false;
        } else if (isKana(cp)) {
            ++s.kana;
            inLatinWord = false;
        } else if (isHangul(cp)) {
            ++s.hangul;
            inLatinWord = false;
        } else if (isLatinLetter(cp)) {
            ++s.latinLetters;
            if (!inLatinWord) {
                ++s.latinWords;
                inLatinWord = true;
            }
        } else if (isDigit(cp)) {
            // 数字不打断拉丁词（abc123 视为一个词）
        } else if (isOtherLetter(cp)) {
            ++s.otherLetters;
            inLatinWord = false;
        } else {
            inLatinWord = false;
        }
    }
    return s;
}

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

Translator::Language Translator::detectLanguage(const QString &text)
{
    const ScriptStats s = analyzeScripts(text);

    // 日文：含假名，且假名+汉字在文本中占主导（按词数折算，避免少量假名误判）
    if (s.kana > 0 && (static_cast<double>(s.kana) + s.han) > s.latinWords * 1.5) {
        return Language::Japanese;
    }
    // 韩文：韩文字母数量占优
    if (s.hangul > 0 && s.hangul >= s.han && s.hangul > s.latinWords) {
        return Language::Korean;
    }
    // 其他文字系统（西里尔/阿拉伯/泰文等）占优
    if (s.otherLetters > 0
            && s.otherLetters >= s.latinLetters
            && s.otherLetters >= s.han) {
        return Language::Other;
    }

    // 中文按字计分；英文按词计分并乘权重（一个英文词大致对应一个汉字词）
    const double zhScore = static_cast<double>(s.han);
    const double enScore = static_cast<double>(s.latinWords) * 1.5;
    if (zhScore == 0.0 && enScore == 0.0) {
        return Language::Unknown;
    }
    if (zhScore > enScore) {
        return Language::Chinese;
    }
    if (enScore > zhScore) {
        return Language::English;
    }
    // 中英数量持平：按系统界面语言兜底
    return QLocale::system().language() == QLocale::Chinese ? Language::Chinese : Language::English;
}

QString Translator::languageName(Language lang)
{
    switch (lang) {
    case Language::Chinese: return QStringLiteral("中文");
    case Language::English: return QStringLiteral("英文");
    case Language::Japanese: return QStringLiteral("日文");
    case Language::Korean: return QStringLiteral("韩文");
    case Language::Other: return QStringLiteral("其他语言");
    default: return QStringLiteral("未知语言");
    }
}

Translator::Direction Translator::detectDirection(const QString &text, Direction preferred)
{
    if (preferred == Direction::ZhToEn || preferred == Direction::EnToZh) {
        return preferred;
    }
    switch (detectLanguage(text)) {
    case Language::Chinese:
        return Direction::ZhToEn;
    case Language::English:
        return Direction::EnToZh;
    case Language::Japanese:
    case Language::Korean:
        // 日韩文含汉字/东亚文字，方向仅作兜底展示；translate() 会明确提示不支持
        return Direction::ZhToEn;
    case Language::Other:
        return Direction::EnToZh;
    case Language::Unknown:
    default:
        // 纯数字/符号等无法判断语言时，跟随系统界面语言
        return QLocale::system().language() == QLocale::Chinese ? Direction::ZhToEn : Direction::EnToZh;
    }
}

QString Translator::directionLabel(Direction dir)
{
    switch (dir) {
    case Direction::ZhToEn: return QStringLiteral("简体中文 → English");
    case Direction::EnToZh: return QStringLiteral("English → 简体中文");
    default: return QStringLiteral("自动检测");
    }
}

QString Translator::translateHint(const QString &text, Direction preferred)
{
    if (preferred == Direction::ZhToEn || preferred == Direction::EnToZh) {
        return directionLabel(preferred);
    }
    const Language lang = detectLanguage(text);
    if (lang == Language::Japanese || lang == Language::Korean || lang == Language::Other) {
        return QStringLiteral("检测到%1，暂不支持自动翻译").arg(languageName(lang));
    }
    return directionLabel(detectDirection(text, preferred));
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

    Direction actual = dir;
    if (actual == Direction::Auto) {
        const Language lang = detectLanguage(trimmed);
        if (lang == Language::Japanese || lang == Language::Korean || lang == Language::Other) {
            if (error) {
                *error = QStringLiteral("检测到%1，当前离线翻译仅支持中文与英文").arg(languageName(lang));
            }
            return false;
        }
        actual = detectDirection(trimmed, Direction::Auto);
    }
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
        // 输出长度随输入增长，避免长文档译文被截断（Marian 位置编码上限约 512）
        opts.max_decoding_length = static_cast<int>(
                    std::min<size_t>(512, std::max<size_t>(256, tokens.size() * 2 + 32)));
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
