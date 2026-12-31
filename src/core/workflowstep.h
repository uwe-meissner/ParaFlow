// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "core_export.h"

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QtPlugin>

namespace ParaFlow {

class DeviceIdentificationService;

inline constexpr char DeviceIdentificationServiceId[] =
    "device-identification";

enum class WorkflowMode
{
    Production,
    Test
};

struct WorkflowStepContext
{
    DeviceIdentificationService *deviceIdentificationService = nullptr;
    WorkflowMode mode = WorkflowMode::Production;

    bool hasService(const QString &serviceId) const
    {
        return serviceId == QString::fromLatin1(DeviceIdentificationServiceId)
            && deviceIdentificationService;
    }
};

class PARAFLOW_CORE_EXPORT WorkflowStep : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;
    ~WorkflowStep() override = default;

public slots:
    // Steps must not block their event loop; cancel() must stop outstanding
    // work promptly so the execution thread can shut down cleanly.
    virtual void start(const QJsonObject &parameters) = 0;
    virtual void cancel() = 0;

signals:
    void progress(const QString &message);
    void outputAvailable(const QJsonObject &output);
    void completed(bool success, const QString &message);
};

class PARAFLOW_CORE_EXPORT WorkflowStepPlugin
{
public:
    virtual ~WorkflowStepPlugin() = default;
    virtual WorkflowStep *createStep(const WorkflowStepContext &context) = 0;
};

} // namespace ParaFlow

#define ParaFlowStepPlugin_iid "org.paraflow.WorkflowStepPlugin/2.0"
Q_DECLARE_INTERFACE(ParaFlow::WorkflowStepPlugin, ParaFlowStepPlugin_iid)
