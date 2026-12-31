// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "workflowstep.h"

#include <QMainWindow>

namespace ParaFlow {
class PluginRegistry;
class WorkflowRunner;
}

class QListWidget;
class QPushButton;
class QLabel;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(ParaFlow::PluginRegistry &plugins,
                        ParaFlow::WorkflowStepContext context,
                        QWidget *parent = nullptr);

private slots:
    void startWorkflow();

private:
    ParaFlow::PluginRegistry &m_plugins;
    ParaFlow::WorkflowStepContext m_context;
    ParaFlow::WorkflowRunner *m_runner = nullptr;
    QListWidget *m_steps = nullptr;
    QPushButton *m_startButton = nullptr;
    QPushButton *m_cancelButton = nullptr;
    QLabel *m_status = nullptr;
};
