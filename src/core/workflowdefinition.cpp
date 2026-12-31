// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "workflowdefinition.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSet>

#include <utility>

namespace ParaFlow {
namespace {

const QString CompleteDestination = QStringLiteral("complete");
const QString FailedDestination = QStringLiteral("failed");

QString requiredString(const QJsonObject &object, const QString &key)
{
    const QJsonValue value = object.value(key);
    return value.isString() ? value.toString().trimmed() : QString();
}

bool validDestination(const QString &destination, const QSet<QString> &stepIds)
{
    return destination == CompleteDestination
        || destination == FailedDestination
        || stepIds.contains(destination);
}

} // namespace

bool WorkflowDefinition::loadFile(const QString &filePath,
                                 WorkflowDefinition &definition,
                                 QString &error)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("Cannot open workflow '%1': %2")
                    .arg(filePath, file.errorString());
        return false;
    }

    return parse(file.readAll(), definition, error);
}

bool WorkflowDefinition::parse(const QByteArray &json,
                               WorkflowDefinition &definition,
                               QString &error)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        error = QStringLiteral("Invalid workflow JSON: %1")
                    .arg(parseError.errorString());
        return false;
    }

    const QJsonObject root = document.object();
    if (root.value(QStringLiteral("version")).toInt(-1) != 1) {
        error = QStringLiteral("Unsupported or missing workflow version.");
        return false;
    }

    WorkflowDefinition parsed;
    parsed.id = requiredString(root, QStringLiteral("id"));
    if (parsed.id.isEmpty()) {
        error = QStringLiteral("Workflow id is required.");
        return false;
    }

    const QJsonValue stepsValue = root.value(QStringLiteral("steps"));
    if (!stepsValue.isArray() || stepsValue.toArray().isEmpty()) {
        error = QStringLiteral("Workflow must contain at least one step.");
        return false;
    }

    const QJsonArray stepsArray = stepsValue.toArray();
    QSet<QString> stepIds;
    parsed.steps.reserve(stepsArray.size());
    for (qsizetype index = 0; index < stepsArray.size(); ++index) {
        const QJsonValue value = stepsArray.at(index);
        if (!value.isObject()) {
            error = QStringLiteral("Workflow step %1 must be an object.")
                        .arg(index);
            return false;
        }

        const QJsonObject object = value.toObject();
        WorkflowStepDefinition step;
        step.id = requiredString(object, QStringLiteral("id"));
        step.pluginId = requiredString(object, QStringLiteral("plugin"));
        if (step.id.isEmpty() || step.pluginId.isEmpty()) {
            error = QStringLiteral("Workflow step %1 requires id and plugin.")
                        .arg(index);
            return false;
        }
        if (stepIds.contains(step.id)) {
            error = QStringLiteral("Duplicate workflow step id '%1'.").arg(step.id);
            return false;
        }

        const QJsonValue parameters = object.value(QStringLiteral("parameters"));
        if (!parameters.isUndefined() && !parameters.isObject()) {
            error = QStringLiteral("Parameters for step '%1' must be an object.")
                        .arg(step.id);
            return false;
        }
        step.parameters = parameters.toObject();
        stepIds.insert(step.id);
        parsed.steps.append(step);
    }

    parsed.firstStepId = parsed.steps.first().id;
    for (qsizetype index = 0; index < parsed.steps.size(); ++index) {
        WorkflowStepDefinition &step = parsed.steps[index];
        const QString defaultNext = index + 1 < parsed.steps.size()
            ? parsed.steps.at(index + 1).id
            : CompleteDestination;
        const QJsonObject object = stepsArray.at(index).toObject();
        step.onSuccess = object.value(QStringLiteral("onSuccess")).isUndefined()
            ? defaultNext
            : requiredString(object, QStringLiteral("onSuccess"));
        step.onFailure = object.value(QStringLiteral("onFailure")).isUndefined()
            ? FailedDestination
            : requiredString(object, QStringLiteral("onFailure"));

        if (step.onSuccess.isEmpty()
            || !validDestination(step.onSuccess, stepIds)) {
            error = QStringLiteral("Invalid success destination for step '%1'.")
                        .arg(step.id);
            return false;
        }
        if (step.onFailure.isEmpty()
            || !validDestination(step.onFailure, stepIds)) {
            error = QStringLiteral("Invalid failure destination for step '%1'.")
                        .arg(step.id);
            return false;
        }
    }

    const QJsonValue compatibilityValue =
        root.value(QStringLiteral("deviceCompatibility"));
    if (!compatibilityValue.isUndefined()) {
        if (!compatibilityValue.isObject()) {
            error = QStringLiteral("deviceCompatibility must be an object.");
            return false;
        }

        const QJsonObject compatibility = compatibilityValue.toObject();
        parsed.deviceCompatibility.identifyStepId =
            requiredString(compatibility, QStringLiteral("identifyStep"));
        parsed.deviceCompatibility.typeDesignator =
            requiredString(compatibility, QStringLiteral("typeDesignator"));
        const QJsonValue productCodeValue =
            compatibility.value(QStringLiteral("productCode"));
        if (parsed.deviceCompatibility.identifyStepId.isEmpty()
            || !stepIds.contains(parsed.deviceCompatibility.identifyStepId)) {
            error = QStringLiteral(
                "deviceCompatibility.identifyStep must reference a workflow step.");
            return false;
        }
        if (parsed.deviceCompatibility.typeDesignator.isEmpty()) {
            error = QStringLiteral(
                "deviceCompatibility.typeDesignator is required.");
            return false;
        }
        if (!productCodeValue.isUndefined()
            && (!productCodeValue.isString()
                || productCodeValue.toString().trimmed().isEmpty())) {
            error = QStringLiteral(
                "deviceCompatibility.productCode must be a non-empty string when specified.");
            return false;
        }
        parsed.deviceCompatibility.productCode =
            productCodeValue.toString().trimmed();
    }

    definition = std::move(parsed);
    error.clear();
    return true;
}

} // namespace ParaFlow
