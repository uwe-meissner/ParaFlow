// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "core_export.h"
#include "workflowstep.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>

class QPluginLoader;

namespace ParaFlow {

class PARAFLOW_CORE_EXPORT PluginRegistry : public QObject
{
    Q_OBJECT

public:
    explicit PluginRegistry(QString pluginDirectory, QObject *parent = nullptr);

    bool load(QString &error);
    WorkflowStep *createStep(const QString &pluginId, QString &error);
    QStringList pluginIds() const;

private:
    QString m_pluginDirectory;
    QHash<QString, WorkflowStepPlugin *> m_factories;
    QList<QPluginLoader *> m_loaders;
    bool m_loaded = false;
};

} // namespace ParaFlow
