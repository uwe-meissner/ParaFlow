// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "core_export.h"
#include "workflowdefinition.h"
#include "workflowstep.h"

#include <QHash>
#include <QObject>
#include <QThread>

namespace ParaFlow {

class PluginRegistry;
class WorkflowWorker;

class PARAFLOW_CORE_EXPORT WorkflowRunner : public QObject
{
    Q_OBJECT

public:
    explicit WorkflowRunner(PluginRegistry &plugins,
                            WorkflowStepContext context = {},
                            QObject *parent = nullptr);
    ~WorkflowRunner() override;

    bool start(const WorkflowDefinition &definition, QString &error);

public slots:
    void cancel();

signals:
    void stepStarted(const QString &stepId);
    void progress(const QString &stepId, const QString &message);
    void stepOutput(const QString &stepId, const QJsonObject &output);
    void finished(bool success, const QString &message);

private:
    PluginRegistry &m_plugins;
    WorkflowStepContext m_context;
    QThread m_thread;
    WorkflowWorker *m_worker = nullptr;
    bool m_started = false;
    bool m_finished = false;
};

} // namespace ParaFlow
