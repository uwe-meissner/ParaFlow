// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "workflowdefinition.h"

#include <QTest>

using ParaFlow::WorkflowDefinition;

class WorkflowDefinitionTests final : public QObject
{
    Q_OBJECT

private slots:
    void parsesWorkflowAndResolvesImplicitNextStep()
    {
        const QByteArray json = R"({
            "version": 1,
            "id": "sample",
            "steps": [
                {"id": "one", "plugin": "test.step"},
                {"id": "two", "plugin": "test.step"}
            ]
        })";

        WorkflowDefinition definition;
        QString error;
        QVERIFY2(WorkflowDefinition::parse(json, definition, error),
                 qPrintable(error));
        QCOMPARE(definition.firstStepId, QStringLiteral("one"));
        QCOMPARE(definition.steps.at(0).onSuccess, QStringLiteral("two"));
        QCOMPARE(definition.steps.at(0).onFailure, QStringLiteral("failed"));
        QCOMPARE(definition.steps.at(1).onSuccess, QStringLiteral("complete"));
    }

    void rejectsDuplicateStepIds()
    {
        const QByteArray json = R"({
            "version": 1,
            "id": "sample",
            "steps": [
                {"id": "duplicate", "plugin": "test.step"},
                {"id": "duplicate", "plugin": "test.step"}
            ]
        })";

        WorkflowDefinition definition;
        QString error;
        QVERIFY(!WorkflowDefinition::parse(json, definition, error));
        QVERIFY(error.contains(QStringLiteral("Duplicate")));
    }

    void rejectsMissingTransitionTargets()
    {
        const QByteArray json = R"({
            "version": 1,
            "id": "sample",
            "steps": [
                {"id": "one", "plugin": "test.step", "onSuccess": "missing"}
            ]
        })";

        WorkflowDefinition definition;
        QString error;
        QVERIFY(!WorkflowDefinition::parse(json, definition, error));
        QVERIFY(error.contains(QStringLiteral("destination")));
    }

    void parsesDeviceCompatibility()
    {
        const QByteArray json = R"({
            "version": 1,
            "id": "compatible",
            "deviceCompatibility": {
                "identifyStep": "identify",
                "typeDesignator": "PF-TRAIN-A",
                "productCode": "PF-TRAINING-A"
            },
            "steps": [
                {"id": "identify", "plugin": "test.identify"}
            ]
        })";

        WorkflowDefinition definition;
        QString error;
        QVERIFY2(WorkflowDefinition::parse(json, definition, error),
                 qPrintable(error));
        QCOMPARE(definition.deviceCompatibility.identifyStepId,
                 QStringLiteral("identify"));
        QCOMPARE(definition.deviceCompatibility.typeDesignator,
                 QStringLiteral("PF-TRAIN-A"));
        QCOMPARE(definition.deviceCompatibility.productCode,
                 QStringLiteral("PF-TRAINING-A"));
    }

    void rejectsInvalidDeviceCompatibility()
    {
        const QByteArray unknownStep = R"({
            "version": 1,
            "id": "invalid",
            "deviceCompatibility": {
                "identifyStep": "missing",
                "typeDesignator": "PF-TRAIN-A"
            },
            "steps": [
                {"id": "identify", "plugin": "test.identify"}
            ]
        })";
        WorkflowDefinition definition;
        QString error;
        QVERIFY(!WorkflowDefinition::parse(unknownStep, definition, error));
        QVERIFY(error.contains(QStringLiteral("identifyStep")));

        const QByteArray missingType = R"({
            "version": 1,
            "id": "invalid",
            "deviceCompatibility": {
                "identifyStep": "identify"
            },
            "steps": [
                {"id": "identify", "plugin": "test.identify"}
            ]
        })";
        QVERIFY(!WorkflowDefinition::parse(missingType, definition, error));
        QVERIFY(error.contains(QStringLiteral("typeDesignator")));
    }
};

QTEST_MAIN(WorkflowDefinitionTests)
#include "workflow_definition_tests.moc"
