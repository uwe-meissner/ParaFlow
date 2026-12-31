// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "mainwindow.h"

#include "pluginregistry.h"
#include "workflowdefinition.h"
#include "workflowrunner.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

#include <utility>

MainWindow::MainWindow(ParaFlow::PluginRegistry &plugins,
                       ParaFlow::WorkflowStepContext context,
                       QWidget *parent)
    : QMainWindow(parent),
      m_plugins(plugins),
      m_context(std::move(context))
{
    setWindowTitle(QStringLiteral("ParaFlow"));
    resize(720, 480);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    m_status = new QLabel(QStringLiteral("Ready"), central);
    m_steps = new QListWidget(central);

    auto *buttons = new QHBoxLayout;
    m_startButton = new QPushButton(QStringLiteral("Start workflow"), central);
    m_cancelButton = new QPushButton(QStringLiteral("Cancel"), central);
    m_cancelButton->setEnabled(false);
    buttons->addWidget(m_startButton);
    buttons->addWidget(m_cancelButton);
    buttons->addStretch();

    layout->addWidget(m_status);
    layout->addWidget(m_steps);
    layout->addLayout(buttons);
    setCentralWidget(central);

    connect(m_startButton, &QPushButton::clicked,
            this, &MainWindow::startWorkflow);
    connect(m_cancelButton, &QPushButton::clicked, this, [this] {
        if (m_runner)
            m_runner->cancel();
    });
}

void MainWindow::startWorkflow()
{
    const QString workflowPath = QFileDialog::getOpenFileName(
        this, QStringLiteral("Select workflow"),
        QCoreApplication::applicationDirPath() + QStringLiteral("/examples"),
        QStringLiteral("Workflow JSON (*.json)"));
    if (workflowPath.isEmpty())
        return;

    ParaFlow::WorkflowDefinition definition;
    QString error;
    if (!ParaFlow::WorkflowDefinition::loadFile(workflowPath, definition, error)) {
        QMessageBox::critical(this, QStringLiteral("Invalid workflow"), error);
        return;
    }

    m_steps->clear();
    m_status->setText(QStringLiteral("Preparing workflow '%1'").arg(definition.id));
    m_startButton->setEnabled(false);
    m_cancelButton->setEnabled(true);
    m_runner = new ParaFlow::WorkflowRunner(m_plugins, m_context, this);

    connect(m_runner, &ParaFlow::WorkflowRunner::stepStarted,
            this, [this](const QString &stepId) {
                m_steps->addItem(QStringLiteral("Running: %1").arg(stepId));
                m_status->setText(QStringLiteral("Running"));
            });
    connect(m_runner, &ParaFlow::WorkflowRunner::progress,
            this, [this](const QString &stepId, const QString &message) {
                m_status->setText(QStringLiteral("%1: %2").arg(stepId, message));
            });
    connect(m_runner, &ParaFlow::WorkflowRunner::stepOutput,
            this, [this](const QString &stepId, const QJsonObject &output) {
                const QString identifier =
                    output.value(QStringLiteral("identifier")).toString();
                const QString productCode =
                    output.value(QStringLiteral("productCode")).toString();
                m_steps->addItem(
                    QStringLiteral("%1: %2 (%3)")
                        .arg(stepId, identifier, productCode));
            });
    connect(m_runner, &ParaFlow::WorkflowRunner::finished,
            this, [this](bool success, const QString &message) {
                m_status->setText(message);
                m_startButton->setEnabled(true);
                m_cancelButton->setEnabled(false);
                if (m_runner) {
                    m_runner->deleteLater();
                    m_runner = nullptr;
                }
                if (!success)
                    QMessageBox::warning(this, QStringLiteral("Workflow failed"), message);
            });

    if (!m_runner->start(definition, error)) {
        m_status->setText(QStringLiteral("Could not start workflow"));
        m_startButton->setEnabled(true);
        m_cancelButton->setEnabled(false);
        m_runner->deleteLater();
        m_runner = nullptr;
        QMessageBox::critical(this, QStringLiteral("Workflow error"), error);
    }
}
