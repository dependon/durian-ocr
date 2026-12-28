/*
* Copyright (C) 2020 ~ 2021 Deepin Technology Co., Ltd.
*
* Author: He MingYang Hao<hemingyang@uniontech.com>
*
* Maintainer: He Ming Yang <hemingyang@uniontech.com>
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

#include "mainwindow.h"
#include "mainwidget.h"
#include "icons.h"

#include <QApplication>
#include <QEvent>
#include <QGuiApplication>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    setWindowTitle(QStringLiteral("榴莲 OCR"));
    setStyleSheet(QStringLiteral("QMainWindow { background: transparent; }"));

    if (!m_mainWidget) {
        m_mainWidget = new MainWidget(this);
    }
    setCentralWidget(m_mainWidget);
    resize(1200, 780);
    setMinimumSize(960, 640);

    QGuiApplication::setWindowIcon(QIcon(appMarkPixmap(64)));

    connect(m_mainWidget, &MainWidget::minimizeRequested, this, &QWidget::showMinimized);
    connect(m_mainWidget, &MainWidget::maximizeToggleRequested, this, [this]() {
        if (isMaximized()) {
            showNormal();
        } else {
            showMaximized();
        }
    });
    connect(m_mainWidget, &MainWidget::closeRequested, this, &QWidget::close);
}

MainWindow::~MainWindow()
{
}

void MainWindow::changeEvent(QEvent *event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange && m_mainWidget) {
        m_mainWidget->setMaximized(isMaximized());
    }
}

bool MainWindow::openFile(const QString &filePaths)
{
    //更改打开判断文件是否是图片文件
    return m_mainWidget->openImage(filePaths);
}

bool MainWindow::openImage(const QImage &image, const QString &name)
{
    m_mainWidget->openImage(image, name);
    return true;
}
