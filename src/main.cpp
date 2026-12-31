// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "pluginregistry.h"
#include "ui/mainwindow.h"

#include <QApplication>
#include <QCoreApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("ParaFlow"));

    ParaFlow::PluginRegistry plugins(QCoreApplication::applicationDirPath()
                                     + QStringLiteral("/plugins"));
    MainWindow window(plugins);
    window.show();

    return app.exec();
}
