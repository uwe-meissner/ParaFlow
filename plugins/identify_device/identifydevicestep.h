// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "deviceidentificationservice.h"
#include "workflowstep.h"

#include <QPointer>

class QTimer;

class IdentifyDeviceStep final : public ParaFlow::WorkflowStep
{
    Q_OBJECT

public:
    explicit IdentifyDeviceStep(
        ParaFlow::DeviceIdentificationService *service,
        ParaFlow::WorkflowMode mode);

public slots:
    void start(const QJsonObject &parameters) override;
    void cancel() override;

private slots:
    void onIdentified(const QString &requestId, const QJsonObject &deviceData);
    void onIdentificationFailed(const QString &requestId, const QString &message);
    void onTimeout();

signals:
    void identifyRequested(const QString &requestId,
                           const QString &identifierType,
                           const QString &identifier);
    void cancelRequested(const QString &requestId);

private:
    void finishFailure(const QString &message, bool cancelService);

    QPointer<ParaFlow::DeviceIdentificationService> m_service;
    ParaFlow::WorkflowMode m_mode;
    QTimer *m_timeout = nullptr;
    QString m_requestId;
    QString m_identifierType;
    QString m_identifier;
    bool m_pending = false;
};
