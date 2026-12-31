// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "core_export.h"

#include <QJsonObject>
#include <QList>
#include <QString>

namespace ParaFlow {

struct WorkflowStepDefinition
{
    QString id;
    QString pluginId;
    QJsonObject parameters;
    QString onSuccess;
    QString onFailure;
};

struct WorkflowDeviceCompatibility
{
    QString identifyStepId;
    QString typeDesignator;
    QString productCode;
};

struct PARAFLOW_CORE_EXPORT WorkflowDefinition
{
    QString id;
    QString firstStepId;
    QList<WorkflowStepDefinition> steps;
    WorkflowDeviceCompatibility deviceCompatibility;

    static bool loadFile(const QString &filePath,
                         WorkflowDefinition &definition,
                         QString &error);
    static bool parse(const QByteArray &json,
                      WorkflowDefinition &definition,
                      QString &error);
};

} // namespace ParaFlow
