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

struct PARAFLOW_CORE_EXPORT WorkflowPluginDescriptor
{
    QString id;
    QString name;
    QString version;
    QStringList requiredServices;
};

class PARAFLOW_CORE_EXPORT PluginRegistry : public QObject
{
    Q_OBJECT

public:
    explicit PluginRegistry(QString pluginDirectory, QObject *parent = nullptr);

    bool load(QString &error);
    WorkflowStep *createStep(const QString &pluginId,
                             const WorkflowStepContext &context,
                             QString &error);
    QStringList pluginIds() const;
    QList<WorkflowPluginDescriptor> pluginDescriptors() const;

private:
    QString m_pluginDirectory;
    QHash<QString, WorkflowStepPlugin *> m_factories;
    QHash<QString, WorkflowPluginDescriptor> m_descriptors;
    QList<QPluginLoader *> m_loaders;
    bool m_loaded = false;
};

} // namespace ParaFlow
