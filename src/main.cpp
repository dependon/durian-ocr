/*
* Copyright (C) 2020 ~ 2021 Deepin Technology Co., Ltd.
*
* Author: He MingYang Hao<hemingyang@uniontech.com>
*
* Maintainer: He MingYang <hemingyang@uniontech.com>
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
#include "ocrapplication.h"
#ifdef Q_OS_LINUX
#include "service/ocrinterface.h"
#include "service/dbusocr_adaptor.h"
#endif

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QProcessEnvironment>
#include <QScreen>
#include <QWidget>

#ifdef Q_OS_LINUX
#include <QDBusConnection>
#endif

#include "controlwidget.h"

#ifdef Q_OS_LINUX
//判断是否是wayland
bool CheckWayland()
{
    auto e = QProcessEnvironment::systemEnvironment();
    QString XDG_SESSION_TYPE = e.value(QStringLiteral("XDG_SESSION_TYPE"));
    QString WAYLAND_DISPLAY = e.value(QStringLiteral("WAYLAND_DISPLAY"));

    if (XDG_SESSION_TYPE == QLatin1String("wayland") || WAYLAND_DISPLAY.contains(QLatin1String("wayland"), Qt::CaseInsensitive))
        return true;
    else {
        return false;
    }
}
#endif

static void moveToCenter(QWidget *widget)
{
    if (QScreen *screen = QGuiApplication::primaryScreen()) {
        widget->move(screen->availableGeometry().center() - widget->rect().center());
    }
}

int main(int argc, char *argv[])
{
#ifdef Q_OS_LINUX
    //判断是否是wayland
    if (CheckWayland()) {
        //默认走xdgv6,该库没有维护了，因此需要添加该代码
        //qputenv("QT_WAYLAND_SHELL_INTEGRATION", "kwayland-shell");
    }
#endif

    QApplication app(argc, argv);
    app.setOrganizationName("durian");
    app.setApplicationName("durian-ocr");
    app.setApplicationVersion("1.0");

    QCommandLineOption dbusOption(QStringList() << "u" << "dbus", "Start  from dbus.");
    QCommandLineParser cmdParser;
    cmdParser.setApplicationDescription("durian-Ocr");
    cmdParser.addHelpOption();
    cmdParser.addVersionOption();
    cmdParser.addOption(dbusOption);
    cmdParser.addPositionalArgument("image", "Image file to recognize.");
    cmdParser.process(app);

    const QStringList positionalArgs = cmdParser.positionalArguments();
    const QString filePath = positionalArgs.isEmpty() ? QString() : positionalArgs.first();

    OcrApplication *instance = OcrApplication::instance();

#ifdef Q_OS_LINUX
    QDBusConnection dbus = QDBusConnection::sessionBus();
    if (dbus.registerService("com.durian.Ocr")) {
        // 第一次启动
        // 注册Dbus服务和对象
        dbus.registerObject("/com/durian/Ocr", instance);
        // 初始化适配器
        new DbusOcrAdaptor(instance);

        if (cmdParser.isSet(dbusOption)) {
            // 第一调用已 --dbus参数启动
            qDebug() << "dbus register waiting!";
            return app.exec();
        }

        if (filePath.isEmpty() || !instance->openFile(filePath)) {
            ControlWidget *widget = new ControlWidget();
            widget->resize(800, 600);
            widget->show();
            moveToCenter(widget);
        }
    } else {
        // 第二次运行此应用，
        // 调用DBus接口，处理交给第一次调用的进程
        // 本进程退退出
        OcrInterface *pOcr = new OcrInterface("com.durian.Ocr", "/com/durian/Ocr", QDBusConnection::sessionBus(), instance);
        qDebug() << __FUNCTION__ << __LINE__;
        pOcr->openFile(filePath);
        delete pOcr;
        return 0;
    }
#else
    Q_UNUSED(dbusOption);
    // Windows 无 D-Bus：带图片路径启动则直接识别，否则显示主控制界面
    if (!filePath.isEmpty() && instance->openFile(filePath)) {
        return app.exec();
    }

    ControlWidget *widget = new ControlWidget();
    widget->resize(800, 600);
    widget->show();
    moveToCenter(widget);
#endif

    return app.exec();
}
