// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "pluginregistry.h"
#include "adapters/trainingdatabase/sqlitedeviceidentificationservice.h"
#include "ui/mainwindow.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QMessageBox>
#include <QStandardPaths>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("ParaFlow"));
    QCoreApplication::setOrganizationName(QStringLiteral("ParaFlow"));

    const QString databaseDirectory =
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const QString databasePath =
        QDir(databaseDirectory).filePath(QStringLiteral("training.sqlite"));
    QString error;
    if (!ParaFlow::SqliteDeviceIdentificationService::initializeDatabase(
            databasePath, error)) {
        QMessageBox::critical(
            nullptr, QStringLiteral("Training database error"), error);
        return 1;
    }

    ParaFlow::PluginRegistry plugins(QCoreApplication::applicationDirPath()
                                     + QStringLiteral("/plugins"));
    ParaFlow::SqliteDeviceIdentificationService identificationService(databasePath);
    MainWindow window(
        plugins,
        ParaFlow::WorkflowStepContext{&identificationService});
    window.show();

    return app.exec();
}
