/*
* Copyright (C) 2020 ~ 2022 Deepin Technology Co., Ltd.
*
* Author: WangZhengYang<wangzhengyang@uniontech.com>
*
* Maintainer: WangZhengYang<wangzhengyang@uniontech.com>
*
* This program is free software: you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation, either version 3 of the License, or
* any later version.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program. If not, see <http://www.gnu.org/licenses/>.
*/

#include "paddleocr.h"
#include "details.h"

#include <QCoreApplication>
#include <QDir>
#include <QLocale>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QtDebug>

#ifdef IN_TEST
#include <QStandardPaths>
#endif

PaddleOCRApp *PaddleOCRApp::instance()
{
    static PaddleOCRApp ocrInterface;
    return &ocrInterface;
}

//根据区域代码判断语言，例如 zh-Hans-CN / zh_CN / zh-Hant-TW / zh_TW
static PaddleOCRApp::Languages languageFromLocaleName(const QString &name)
{
    const QString lower = name.toLower();
    if (!lower.startsWith("zh"))
        return PaddleOCRApp::UNKNOWN;
    if (lower.contains("hant") || lower.contains("cht")
            || lower.contains("-tw") || lower.contains("_tw")
            || lower.contains("-hk") || lower.contains("_hk")
            || lower.contains("-mo") || lower.contains("_mo"))
        return PaddleOCRApp::CHI_TRA;
    return PaddleOCRApp::CHI_SIM;
}

//获取系统当前的语言
//当前策略：中文环境下，简体环境使用简体中文+英文模型，其余环境使用繁体模型；非中文环境下使用英文增强模型
PaddleOCRApp::Languages PaddleOCRApp::getSystemLang()
{
    //优先按系统界面语言判断：Windows 下 uiLanguages 来自系统 UI 语言，
    //不受 LANG / LC_ALL 等环境变量影响（这些变量可能被终端或启动器设置为 en_US）
    const QStringList uiLanguages = QLocale::system().uiLanguages();
    if (!uiLanguages.isEmpty()) {
        const Languages lang = languageFromLocaleName(uiLanguages.first());
        return lang == Languages::UNKNOWN ? Languages::ENG : lang;
    }

    //兜底：按区域设置判断（Qt6 用 territory()，Qt5 只有 country()）
    const QLocale locale = QLocale::system();
    if (locale.language() == QLocale::Chinese) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        const QLocale::Country country = locale.territory();
#else
        const QLocale::Country country = locale.country();
#endif
        if (country == QLocale::China || country == QLocale::Singapore) {
            return Languages::CHI_SIM;
        } else {
            return Languages::CHI_TRA;
        }
    } else {
        return Languages::ENG;
    }
}

//获取模型根目录路径（跨平台）
//查找顺序：可执行文件同级 assets/model -> 可执行文件同级 model -> 当前工作目录 assets/model
//          -> 安装目录 share/durian-ocr/model -> Linux 系统路径 /usr/share/durian-ocr/model
QString durianModelRootPath()
{
#ifdef IN_TEST
    return QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + "/ocr_test/testResource/";
#else
    const QString appDir = QCoreApplication::applicationDirPath();
    QStringList candidates;
    candidates << appDir + "/assets/model"
               << appDir + "/model"
               << QDir::currentPath() + "/assets/model"
               << QDir::currentPath() + "/../assets/model"
               << appDir + "/../share/durian-ocr/model";
#ifdef Q_OS_UNIX
    candidates << QStringLiteral("/usr/share/durian-ocr/model");
#endif
    for (const QString &dir : candidates) {
        const QString normalized = QDir(dir).absolutePath() + "/";
        if (QFileInfo::exists(normalized + "det.bin")) {
            return normalized;
        }
    }
    // 找不到时返回第一个候选路径，让 ncnn 报出明确的文件名
    return QDir(candidates.first()).absolutePath() + "/";
#endif
}

PaddleOCRApp::PaddleOCRApp()
{
    //初始化变量
    m_isRunning = false;

    //初始化识别模型路径
    //检测模型是全语种通用，不需要初始化
    QString rootPath = durianModelRootPath();
    QString paramPath;  //模型结构文件路径
    QString binPath;    //权重文件路径
    QString dictPath;   //字典文件路径
    int recOutIndex = 0;//识别模型的输出位置（需要预先确认好，然后写进程序里）
    switch (getSystemLang()) {
    default: //使用英语
        paramPath = rootPath + "rec_eng.param.bin";
        binPath = rootPath + "rec_eng.bin";
        dictPath = "://assets/dict/dict_eng.txt";
        recOutIndex = 146;
        break;
    case Languages::CHI_TRA: //使用繁中
        paramPath = rootPath + "rec_chi_tra.param.bin";
        binPath = rootPath + "rec_chi_tra.bin";
        dictPath = "://assets/dict/dict_chi_tra.txt";
        recOutIndex = 146;
        break;
    case Languages::CHI_SIM: //使用简中
        paramPath = rootPath + "rec_chi_sim.param.bin";
        binPath = rootPath + "rec_chi_sim.bin";
        dictPath = "://assets/dict/dict_chi_sim.txt";
        recOutIndex = 78;
        break;
    }

    auto dict = loadDict(dictPath);

    //初始化神经网络
    ocrDetails = new Details(paramPath.toStdString().c_str(), binPath.toStdString().c_str(), dict, recOutIndex);
}

PaddleOCRApp::~PaddleOCRApp()
{
    delete ocrDetails;
}

std::vector<std::string> PaddleOCRApp::loadDict(const QString &dictPath)
{
    //字典初始化：字典文件的每一行都是一个单独的字符，但需要在开头额外插入一个不参与识别的占位符，同时在末尾插入空格
    QFile qrcFile(dictPath);
    qrcFile.open(QIODevice::ReadOnly);
    QTextStream stream(&qrcFile);
    std::vector<std::string> result;
    result.push_back("#");
    while (1) {
        auto temp = stream.readLine();
        if (temp.isEmpty()) {
            break;
        }
        result.push_back(temp.toStdString());
    }
    result.push_back(" ");
    return result;
}

QVector<OcrTextLine> PaddleOCRApp::getRecognitionLines(const QImage &image)
{
    m_isRunning = true;

    auto stdImg = image.convertToFormat(QImage::Format_RGB888).rgbSwapped(); //确保数据格式是BGR888以匹配模型
    cv::Mat mat = cv::Mat(stdImg.height(), stdImg.width(), CV_8UC3, stdImg.bits(), static_cast<size_t>(stdImg.bytesPerLine())).clone(); //转换到OpenCV格式
    auto result = ocrDetails->runWithBoxes(mat); //执行识别，获取带位置的文本行

    QVector<OcrTextLine> lines;
    lines.reserve(static_cast<int>(result.size()));
    for (const auto &item : result) {
        OcrTextLine line;
        line.text = QString::fromStdString(item.text);
        for (const auto &pt : item.box) {
            if (pt.size() >= 2) {
                line.quad << QPointF(pt[0], pt[1]);
            }
        }
        if (line.quad.size() >= 4 && !line.text.isEmpty()) {
            lines.append(line);
        }
    }

    m_isRunning = false;
    return lines;
}

QString PaddleOCRApp::getRecogitionResult(const QImage &image)
{
    const QVector<OcrTextLine> lines = getRecognitionLines(image);

    //组装识别结果，注意：目前没有版面识别功能，只能这样简单堆叠，然后将结果刷到界面上
    QString text;
    for (const auto &line : lines) {
        text += line.text;
        text += "\n";
    }
    return text;
}

void PaddleOCRApp::setLanguages(PaddleOCRApp::Languages data)
{

    if (ocrDetails)
    {
        delete ocrDetails;
        ocrDetails = nullptr;
    }

    //初始化识别模型路径
    //检测模型是全语种通用，不需要初始化
    QString rootPath = durianModelRootPath();
    QString paramPath;  //模型结构文件路径
    QString binPath;    //权重文件路径
    QString dictPath;   //字典文件路径
    int recOutIndex = 0;//识别模型的输出位置（需要预先确认好，然后写进程序里）
    switch (data) {
    case Languages::CHI_TRA: //使用繁中
        paramPath = rootPath + "rec_chi_tra.param.bin";
        binPath = rootPath + "rec_chi_tra.bin";
        dictPath = "://assets/dict/dict_chi_tra.txt";
        recOutIndex = 146;
        break;
    case Languages::CHI_SIM: //使用简中
        paramPath = rootPath + "rec_chi_sim.param.bin";
        binPath = rootPath + "rec_chi_sim.bin";
        dictPath = "://assets/dict/dict_chi_sim.txt";
        recOutIndex = 78;
        break;
    default: //使用英语
        paramPath = rootPath + "rec_eng.param.bin";
        binPath = rootPath + "rec_eng.bin";
        dictPath = "://assets/dict/dict_eng.txt";
        recOutIndex = 146;
        break;
    }

    auto dict = loadDict(dictPath);

    //初始化神经网络
    ocrDetails = new Details(paramPath.toStdString().c_str(), binPath.toStdString().c_str(), dict, recOutIndex);
}
