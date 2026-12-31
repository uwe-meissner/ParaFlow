// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "workflowrunner.h"

#include "pluginregistry.h"

#include <QMetaObject>
#include <QJsonObject>
#include <QThread>
#include <QtAlgorithms>

namespace ParaFlow {
namespace {

const QString CompleteDestination = QStringLiteral("complete");
const QString FailedDestination = QStringLiteral("failed");

} // namespace

class WorkflowWorker final : public QObject
{
    Q_OBJECT

public:
    void configure(WorkflowDefinition definition,
                   QHash<QString, WorkflowStep *> steps)
    {
        m_definition = std::move(definition);
        m_steps = std::move(steps);
        m_stepOutputs.clear();
        m_fatalCompatibilityError.clear();
    }

public slots:
    void begin()
    {
        for (auto it = m_steps.cbegin(); it != m_steps.cend(); ++it) {
            WorkflowStep *step = it.value();
            step->setParent(this);
            connect(step, &WorkflowStep::progress, this,
                    [this, id = it.key()](const QString &message) {
                        emit stepProgress(id, message);
                    });
            connect(step, &WorkflowStep::outputAvailable, this,
                    [this, id = it.key()](const QJsonObject &output) {
                        m_stepOutputs.insert(id, output);
                        emit stepOutput(id, output);
                    });
            connect(step, &WorkflowStep::completed, this,
                    [this, id = it.key()](bool success, const QString &message) {
                        onStepCompleted(id, success, message);
                    }, Qt::QueuedConnection);
        }
        m_currentStepId = m_definition.firstStepId;
        startCurrentStep();
    }

    void cancel()
    {
        if (m_finished || m_cancelRequested)
            return;

        m_cancelRequested = true;
        if (m_activeStep) {
            m_activeStep->cancel();
        } else {
            finish(false, QStringLiteral("Workflow cancelled."));
        }
    }

signals:
    void stepStarted(const QString &stepId);
    void stepProgress(const QString &stepId, const QString &message);
    void stepOutput(const QString &stepId, const QJsonObject &output);
    void finished(bool success, const QString &message);

private:
    const WorkflowStepDefinition *definitionFor(const QString &id) const
    {
        for (const WorkflowStepDefinition &step : m_definition.steps) {
            if (step.id == id)
                return &step;
        }
        return nullptr;
    }

    bool validateDeviceCompatibility(const QString &stepId,
                                     QString &error) const
    {
        const WorkflowDeviceCompatibility &compatibility =
            m_definition.deviceCompatibility;
        if (compatibility.identifyStepId != stepId)
            return true;

        const QJsonObject deviceData = m_stepOutputs.value(stepId);
        const QJsonValue actualTypeValue =
            deviceData.value(QStringLiteral("typeDesignator"));
        if (!actualTypeValue.isString()) {
            error = QStringLiteral(
                "Device compatibility check received no typeDesignator from step '%1'.")
                        .arg(stepId);
            return false;
        }

        const QString actualTypeDesignator = actualTypeValue.toString();
        if (actualTypeDesignator != compatibility.typeDesignator) {
            error = QStringLiteral(
                "Identified device type '%1' does not match workflow type '%2'.")
                        .arg(actualTypeDesignator,
                             compatibility.typeDesignator);
            return false;
        }

        if (!compatibility.productCode.isEmpty()) {
            const QJsonValue actualProductCodeValue =
                deviceData.value(QStringLiteral("productCode"));
            if (!actualProductCodeValue.isString()) {
                error = QStringLiteral(
                    "Device compatibility check received no productCode from step '%1'.")
                            .arg(stepId);
                return false;
            }

            const QString actualProductCode = actualProductCodeValue.toString();
            if (actualProductCode != compatibility.productCode) {
                error = QStringLiteral(
                    "Identified product code '%1' does not match workflow product code '%2'.")
                            .arg(actualProductCode, compatibility.productCode);
                return false;
            }
        }
        return true;
    }

    void startCurrentStep()
    {
        if (m_cancelRequested) {
            finish(false, QStringLiteral("Workflow cancelled."));
            return;
        }

        if (m_currentStepId == CompleteDestination) {
            if (m_fatalCompatibilityError.isEmpty())
                finish(true, QStringLiteral("Workflow completed."));
            else
                finish(false, m_fatalCompatibilityError);
            return;
        }
        if (m_currentStepId == FailedDestination) {
            finish(false, m_fatalCompatibilityError.isEmpty()
                              ? QStringLiteral("Workflow failed.")
                              : m_fatalCompatibilityError);
            return;
        }

        const WorkflowStepDefinition *definition = definitionFor(m_currentStepId);
        m_activeStep = m_steps.value(m_currentStepId, nullptr);
        if (!definition || !m_activeStep) {
            finish(false, QStringLiteral("Workflow references an unknown step '%1'.")
                              .arg(m_currentStepId));
            return;
        }

        emit stepStarted(m_currentStepId);
        m_activeStep->start(definition->parameters);
    }

    void onStepCompleted(const QString &stepId, bool success, const QString &message)
    {
        if (m_finished || stepId != m_currentStepId)
            return;

        m_activeStep = nullptr;
        if (m_cancelRequested) {
            finish(false, message.isEmpty()
                              ? QStringLiteral("Workflow cancelled.")
                              : message);
            return;
        }

        const WorkflowStepDefinition *definition = definitionFor(stepId);
        if (!definition) {
            finish(false, QStringLiteral("Missing definition for step '%1'.")
                              .arg(stepId));
            return;
        }

        if (success) {
            QString compatibilityError;
            if (!validateDeviceCompatibility(stepId, compatibilityError)) {
                success = false;
                m_fatalCompatibilityError = compatibilityError;
            }
        }

        m_currentStepId = success ? definition->onSuccess : definition->onFailure;
        startCurrentStep();
    }

    void finish(bool success, const QString &message)
    {
        if (m_finished)
            return;
        m_finished = true;
        emit finished(success, message);
    }

    WorkflowDefinition m_definition;
    QHash<QString, WorkflowStep *> m_steps;
    QHash<QString, QJsonObject> m_stepOutputs;
    QString m_currentStepId;
    QString m_fatalCompatibilityError;
    WorkflowStep *m_activeStep = nullptr;
    bool m_cancelRequested = false;
    bool m_finished = false;
};

WorkflowRunner::WorkflowRunner(PluginRegistry &plugins,
                               WorkflowStepContext context,
                               QObject *parent)
    : QObject(parent),
      m_plugins(plugins),
      m_context(context),
      m_worker(new WorkflowWorker)
{
    connect(m_worker, &WorkflowWorker::stepStarted,
            this, &WorkflowRunner::stepStarted, Qt::QueuedConnection);
    connect(m_worker, &WorkflowWorker::stepProgress,
            this, &WorkflowRunner::progress, Qt::QueuedConnection);
    connect(m_worker, &WorkflowWorker::stepOutput,
            this, &WorkflowRunner::stepOutput, Qt::QueuedConnection);
    connect(m_worker, &WorkflowWorker::finished,
            this, [this](bool success, const QString &message) {
                m_finished = true;
                m_thread.quit();
                emit finished(success, message);
            }, Qt::QueuedConnection);
    connect(&m_thread, &QThread::started,
            m_worker, &WorkflowWorker::begin);
    connect(&m_thread, &QThread::finished,
            m_worker, &QObject::deleteLater);
}

WorkflowRunner::~WorkflowRunner()
{
    if (!m_started) {
        delete m_worker;
        return;
    }

    if (m_thread.isRunning()) {
        if (!m_finished) {
            QMetaObject::invokeMethod(m_worker, &WorkflowWorker::cancel,
                                      Qt::BlockingQueuedConnection);
        }
        m_thread.quit();
        m_thread.wait();
    }
}

bool WorkflowRunner::start(const WorkflowDefinition &definition, QString &error)
{
    if (m_started) {
        error = QStringLiteral("Workflow runner can only be started once.");
        return false;
    }
    if (QThread::currentThread() != thread()) {
        error = QStringLiteral("Workflow must be started on its controller thread.");
        return false;
    }
    if (!m_plugins.load(error))
        return false;

    QHash<QString, WorkflowStep *> steps;
    QList<WorkflowStep *> createdSteps;
    for (const WorkflowStepDefinition &definitionStep : definition.steps) {
        WorkflowStep *step = m_plugins.createStep(definitionStep.pluginId,
                                                  m_context,
                                                  error);
        if (!step) {
            qDeleteAll(createdSteps);
            return false;
        }
        steps.insert(definitionStep.id, step);
        createdSteps.append(step);
    }

    m_worker->configure(definition, std::move(steps));

    for (WorkflowStep *step : createdSteps)
        step->moveToThread(&m_thread);
    m_worker->moveToThread(&m_thread);

    m_started = true;
    m_thread.start();
    error.clear();
    return true;
}

void WorkflowRunner::cancel()
{
    if (!m_started || !m_thread.isRunning())
        return;
    QMetaObject::invokeMethod(m_worker, &WorkflowWorker::cancel,
                              Qt::QueuedConnection);
}

} // namespace ParaFlow

#include "workflowrunner.moc"
