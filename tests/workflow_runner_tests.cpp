// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "pluginregistry.h"
#include "adapters/trainingdatabase/sqlitedeviceidentificationservice.h"
#include "deviceidentificationservice.h"
#include "workflowdefinition.h"
#include "workflowrunner.h"

#include <QCoreApplication>
#include <QDir>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>

class FakeDeviceIdentificationService final
    : public ParaFlow::DeviceIdentificationService
{
    Q_OBJECT

public:
    FakeDeviceIdentificationService()
        : ParaFlow::DeviceIdentificationService(nullptr)
    {
    }

    bool returnMismatchedIdentifier = false;
    QString productCode = QStringLiteral("TEST-PRODUCT");
    QString typeDesignator = QStringLiteral("TEST-TYPE");
    int lastPhaseId = 440;
    int lastPhaseStatus = 1;

public slots:
    void identify(const QString &requestId,
                  const QString &identifierType,
                  const QString &identifier) override
    {
        const QString resultIdentifier = returnMismatchedIdentifier
            ? identifier + QStringLiteral("-other")
            : identifier;
        emit identified(requestId, QJsonObject{
                                       {QStringLiteral("identifierType"),
                                        identifierType},
                                       {QStringLiteral("identifier"),
                                        resultIdentifier},
                                       {QStringLiteral("productCode"),
                                        productCode},
                                       {QStringLiteral("typeDesignator"),
                                        typeDesignator},
                                       {QStringLiteral("lastPhaseId"),
                                        lastPhaseId},
                                       {QStringLiteral("lastPhaseStatus"),
                                        lastPhaseStatus}});
    }

    void cancel(const QString &) override
    {
    }
};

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

    ParaFlow::WorkflowDefinition identifyWorkflow() const
    {
        return definition(R"({
            "version": 1,
            "id": "identify-device-phase-rule",
            "steps": [
                {
                    "id": "identify",
                    "plugin": "org.paraflow.s2-label1.identify-device",
                    "parameters": {
                        "identifierType": "PSN",
                        "identifier": "TEST-123"
                    }
                }
            ]
        })");
    }

    ParaFlow::WorkflowDefinition compatibleIdentifyWorkflow() const
    {
        return definition(R"({
            "version": 1,
            "id": "compatible-identify-device",
            "deviceCompatibility": {
                "identifyStep": "identify",
                "typeDesignator": "TEST-TYPE",
                "productCode": "TEST-PRODUCT"
            },
            "steps": [
                {
                    "id": "identify",
                    "plugin": "org.paraflow.s2-label1.identify-device",
                    "parameters": {
                        "identifierType": "PSN",
                        "identifier": "TEST-123"
                    },
                    "onSuccess": "complete",
                    "onFailure": "cleanup"
                },
                {
                    "id": "cleanup",
                    "plugin": "org.paraflow.example.delay",
                    "parameters": {"delayMs": 1}
                }
            ]
        })");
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

    void identifyDeviceUsesServiceAndPublishesOutput()
    {
        auto plugins = makeRegistry();
        QString error;
        QVERIFY2(plugins.load(error), qPrintable(error));
        const auto descriptors = plugins.pluginDescriptors();
        const auto identifyDescriptor = std::find_if(
            descriptors.cbegin(), descriptors.cend(),
            [](const ParaFlow::WorkflowPluginDescriptor &descriptor) {
                return descriptor.id
                    == QStringLiteral("org.paraflow.s2-label1.identify-device");
            });
        QVERIFY(identifyDescriptor != descriptors.cend());
        QCOMPARE(identifyDescriptor->name, QStringLiteral("Identify device"));
        QCOMPARE(identifyDescriptor->version, QStringLiteral("1.0.0"));
        QCOMPARE(identifyDescriptor->requiredServices,
                 QStringList{QStringLiteral("device-identification")});

        FakeDeviceIdentificationService service;
        ParaFlow::WorkflowRunner runner(
            plugins, ParaFlow::WorkflowStepContext{&service});
        const auto workflow = definition(R"({
            "version": 1,
            "id": "identify-device",
            "steps": [
                {
                    "id": "identify",
                    "plugin": "org.paraflow.s2-label1.identify-device",
                    "parameters": {
                        "identifierType": "PSN",
                        "identifier": "TEST-123"
                    }
                }
            ]
        })");

        bool finished = false;
        bool succeeded = false;
        QJsonObject output;
        connect(&runner, &ParaFlow::WorkflowRunner::stepOutput, this,
                [&output](const QString &, const QJsonObject &data) {
                    output = data;
                });
        connect(&runner, &ParaFlow::WorkflowRunner::finished, this,
                [&finished, &succeeded](bool success, const QString &) {
                    finished = true;
                    succeeded = success;
                });
        QVERIFY2(runner.start(workflow, error), qPrintable(error));
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QVERIFY(succeeded);
        QCOMPARE(output.value(QStringLiteral("identifier")).toString(),
                 QStringLiteral("TEST-123"));
        QCOMPARE(output.value(QStringLiteral("productCode")).toString(),
                 QStringLiteral("TEST-PRODUCT"));
    }

    void identifyDeviceRejectsMismatchedServiceResponse()
    {
        auto plugins = makeRegistry();
        FakeDeviceIdentificationService service;
        service.returnMismatchedIdentifier = true;
        ParaFlow::WorkflowRunner runner(
            plugins, ParaFlow::WorkflowStepContext{&service});
        const auto workflow = definition(R"({
            "version": 1,
            "id": "identify-device-invalid-result",
            "steps": [
                {
                    "id": "identify",
                    "plugin": "org.paraflow.s2-label1.identify-device",
                    "parameters": {
                        "identifierType": "PSN",
                        "identifier": "TEST-123"
                    }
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
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QVERIFY(!succeeded);
    }

    void identifyDeviceAppliesLegacyPhaseRules_data()
    {
        QTest::addColumn<bool>("testMode");
        QTest::addColumn<int>("lastPhaseId");
        QTest::addColumn<int>("lastPhaseStatus");
        QTest::addColumn<bool>("expectedSuccess");

        QTest::newRow("final-ui-failure-production")
            << false << 440 << 0 << false;
        QTest::newRow("final-ui-failure-test")
            << true << 440 << 0 << true;
        QTest::newRow("missing-phase-test")
            << true << -1 << -1 << false;
        QTest::newRow("other-phase-failure-production")
            << false << 300 << 0 << true;
    }

    void identifyDeviceAppliesLegacyPhaseRules()
    {
        QFETCH(bool, testMode);
        QFETCH(int, lastPhaseId);
        QFETCH(int, lastPhaseStatus);
        QFETCH(bool, expectedSuccess);

        auto plugins = makeRegistry();
        FakeDeviceIdentificationService service;
        service.lastPhaseId = lastPhaseId;
        service.lastPhaseStatus = lastPhaseStatus;
        const auto mode = testMode ? ParaFlow::WorkflowMode::Test
                                   : ParaFlow::WorkflowMode::Production;
        ParaFlow::WorkflowRunner runner(
            plugins, ParaFlow::WorkflowStepContext{&service, mode});
        bool finished = false;
        bool succeeded = false;
        connect(&runner, &ParaFlow::WorkflowRunner::finished, this,
                [&finished, &succeeded](bool success, const QString &) {
                    finished = true;
                    succeeded = success;
                });

        QString error;
        QVERIFY2(runner.start(identifyWorkflow(), error), qPrintable(error));
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QCOMPARE(succeeded, expectedSuccess);
    }

    void workflowRejectsIncompatibleIdentifiedDevice_data()
    {
        QTest::addColumn<QString>("typeDesignator");
        QTest::addColumn<QString>("productCode");
        QTest::addColumn<bool>("expectedSuccess");

        QTest::newRow("matches-sequence")
            << QStringLiteral("TEST-TYPE") << QStringLiteral("TEST-PRODUCT")
            << true;
        QTest::newRow("type-does-not-match")
            << QStringLiteral("OTHER-TYPE") << QStringLiteral("TEST-PRODUCT")
            << false;
        QTest::newRow("product-does-not-match")
            << QStringLiteral("TEST-TYPE") << QStringLiteral("OTHER-PRODUCT")
            << false;
    }

    void workflowRejectsIncompatibleIdentifiedDevice()
    {
        QFETCH(QString, typeDesignator);
        QFETCH(QString, productCode);
        QFETCH(bool, expectedSuccess);

        auto plugins = makeRegistry();
        FakeDeviceIdentificationService service;
        service.typeDesignator = typeDesignator;
        service.productCode = productCode;
        ParaFlow::WorkflowRunner runner(
            plugins, ParaFlow::WorkflowStepContext{&service});
        bool finished = false;
        bool succeeded = false;
        bool cleanupStarted = false;
        QString message;
        connect(&runner, &ParaFlow::WorkflowRunner::finished, this,
                [&finished, &succeeded, &message](bool success,
                                                  const QString &resultMessage) {
                    finished = true;
                    succeeded = success;
                    message = resultMessage;
                });
        connect(&runner, &ParaFlow::WorkflowRunner::stepStarted, this,
                [&cleanupStarted](const QString &stepId) {
                    cleanupStarted = stepId == QStringLiteral("cleanup");
                });

        QString error;
        QVERIFY2(runner.start(compatibleIdentifyWorkflow(), error),
                 qPrintable(error));
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QCOMPARE(succeeded, expectedSuccess);
        QCOMPARE(cleanupStarted, !expectedSuccess);
        if (!expectedSuccess)
            QVERIFY(message.contains(QStringLiteral("does not match")));
    }

    void identifyDeviceRequiresItsService()
    {
        auto plugins = makeRegistry();
        ParaFlow::WorkflowRunner runner(plugins);
        const auto workflow = definition(R"({
            "version": 1,
            "id": "identify-device-no-service",
            "steps": [
                {
                    "id": "identify",
                    "plugin": "org.paraflow.s2-label1.identify-device",
                    "parameters": {
                        "identifierType": "PSN",
                        "identifier": "TEST-123"
                    }
                }
            ]
        })");

        QString error;
        QVERIFY(!runner.start(workflow, error));
        QVERIFY(error.contains(QStringLiteral("device-identification")));
    }

    void identifyDeviceRunsAgainstTrainingDatabase()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString databasePath =
            directory.filePath(QStringLiteral("training.sqlite"));
        QString error;
        QVERIFY2(ParaFlow::SqliteDeviceIdentificationService::initializeDatabase(
                     databasePath, error),
                 qPrintable(error));

        auto plugins = makeRegistry();
        ParaFlow::SqliteDeviceIdentificationService service(databasePath);
        ParaFlow::WorkflowRunner runner(
            plugins, ParaFlow::WorkflowStepContext{&service});
        const auto workflow = definition(R"({
            "version": 1,
            "id": "training-identify-device",
            "deviceCompatibility": {
                "identifyStep": "identify",
                "typeDesignator": "PF-TRAIN-A",
                "productCode": "PF-TRAINING-A"
            },
            "steps": [
                {
                    "id": "identify",
                    "plugin": "org.paraflow.s2-label1.identify-device",
                    "parameters": {
                        "identifierType": "PSN",
                        "identifier": "TRAINING-PSN-001"
                    }
                }
            ]
        })");

        bool finished = false;
        bool succeeded = false;
        QJsonObject output;
        connect(&runner, &ParaFlow::WorkflowRunner::stepOutput, this,
                [&output](const QString &, const QJsonObject &data) {
                    output = data;
                });
        connect(&runner, &ParaFlow::WorkflowRunner::finished, this,
                [&finished, &succeeded](bool success, const QString &) {
                    finished = true;
                    succeeded = success;
                });
        QVERIFY2(runner.start(workflow, error), qPrintable(error));
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QVERIFY(succeeded);
        QCOMPARE(output.value(QStringLiteral("identifier")).toString(),
                 QStringLiteral("TRAINING-PSN-001"));
        QCOMPARE(output.value(QStringLiteral("productCode")).toString(),
                 QStringLiteral("PF-TRAINING-A"));
        QCOMPARE(output.value(QStringLiteral("typeDesignator")).toString(),
                 QStringLiteral("PF-TRAIN-A"));
    }
};

QTEST_GUILESS_MAIN(WorkflowRunnerTests)
#include "workflow_runner_tests.moc"
