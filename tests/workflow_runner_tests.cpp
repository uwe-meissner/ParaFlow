// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "pluginregistry.h"
#include "workflowdefinition.h"
#include "workflowrunner.h"

#include <QCoreApplication>
#include <QDir>
#include <QTest>

class WorkflowRunnerTests final : public QObject
{
    Q_OBJECT

private:
    ParaFlow::PluginRegistry makeRegistry() const
    {
        return ParaFlow::PluginRegistry(
            QDir(QCoreApplication::applicationDirPath())
                .filePath(QStringLiteral("plugins")));
    }

    ParaFlow::WorkflowDefinition definition(const QByteArray &json) const
    {
        ParaFlow::WorkflowDefinition result;
        QString error;
        if (!ParaFlow::WorkflowDefinition::parse(json, result, error))
            qFatal("%s", qPrintable(error));
        return result;
    }

private slots:
    void executesPluginStepAndCompletes()
    {
        auto plugins = makeRegistry();
        ParaFlow::WorkflowRunner runner(plugins);
        const auto workflow = definition(R"({
            "version": 1,
            "id": "test",
            "steps": [
                {
                    "id": "delay",
                    "plugin": "org.paraflow.example.delay",
                    "parameters": {"delayMs": 1, "message": "done"}
                }
            ]
        })");

        QVERIFY(runner.metaObject()->indexOfSignal("stepStarted(QString)") >= 0);
        QVERIFY(runner.metaObject()->indexOfSignal("finished(bool,QString)") >= 0);
        bool started = false;
        bool finished = false;
        bool succeeded = false;
        connect(&runner, &ParaFlow::WorkflowRunner::stepStarted, this,
                [&started](const QString &) { started = true; });
        connect(&runner, &ParaFlow::WorkflowRunner::finished, this,
                [&finished, &succeeded](bool success, const QString &) {
                    finished = true;
                    succeeded = success;
                });
        QString error;
        QVERIFY2(runner.start(workflow, error), qPrintable(error));
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QVERIFY(started);
        QVERIFY(succeeded);
    }

    void cancellationStopsTheActiveStep()
    {
        auto plugins = makeRegistry();
        ParaFlow::WorkflowRunner runner(plugins);
        const auto workflow = definition(R"({
            "version": 1,
            "id": "cancel",
            "steps": [
                {
                    "id": "delay",
                    "plugin": "org.paraflow.example.delay",
                    "parameters": {"delayMs": 30000}
                }
            ]
        })");

        bool finished = false;
        bool succeeded = true;
        connect(&runner, &ParaFlow::WorkflowRunner::finished, this,
                [&finished, &succeeded](bool success, const QString &) {
                    finished = true;
                    succeeded = success;
                });
        QString error;
        QVERIFY2(runner.start(workflow, error), qPrintable(error));
        runner.cancel();
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QVERIFY(!succeeded);
    }
};

QTEST_GUILESS_MAIN(WorkflowRunnerTests)
#include "workflow_runner_tests.moc"
