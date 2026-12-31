// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "identifydevicestep.h"

#include <QJsonValue>
#include <QTimer>
#include <QUuid>

namespace {

constexpr int FinalUiPhaseId = 440;
constexpr int LastPhasePassed = 1;
constexpr int MissingPhaseId = -1;

} // namespace

IdentifyDeviceStep::IdentifyDeviceStep(
    ParaFlow::DeviceIdentificationService *service,
    ParaFlow::WorkflowMode mode)
    : m_service(service),
      m_mode(mode),
      m_timeout(new QTimer(this))
{
    m_timeout->setSingleShot(true);
    connect(m_timeout, &QTimer::timeout,
            this, &IdentifyDeviceStep::onTimeout);

    if (service) {
        connect(this, &IdentifyDeviceStep::identifyRequested,
                service, &ParaFlow::DeviceIdentificationService::identify,
                Qt::QueuedConnection);
        connect(this, &IdentifyDeviceStep::cancelRequested,
                service, &ParaFlow::DeviceIdentificationService::cancel,
                Qt::QueuedConnection);
        connect(service, &ParaFlow::DeviceIdentificationService::identified,
                this, &IdentifyDeviceStep::onIdentified,
                Qt::QueuedConnection);
        connect(service,
                &ParaFlow::DeviceIdentificationService::identificationFailed,
                this, &IdentifyDeviceStep::onIdentificationFailed,
                Qt::QueuedConnection);
        connect(service, &QObject::destroyed, this, [this] {
            if (m_pending)
                finishFailure(
                    QStringLiteral("Device identification service was destroyed."),
                    false);
        }, Qt::QueuedConnection);
    }
}

void IdentifyDeviceStep::start(const QJsonObject &parameters)
{
    if (m_pending) {
        emit completed(false,
                       QStringLiteral("Device identification is already running."));
        return;
    }
    if (!m_service) {
        emit completed(
            false,
            QStringLiteral("The device-identification service is unavailable."));
        return;
    }

    m_identifierType = parameters.value(QStringLiteral("identifierType"))
                           .toString().trimmed();
    m_identifier = parameters.value(QStringLiteral("identifier"))
                       .toString().trimmed();
    if (m_identifierType.isEmpty() || m_identifier.isEmpty()) {
        emit completed(false, QStringLiteral(
                                  "identifierType and identifier are required."));
        return;
    }

    m_requestId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_pending = true;
    m_timeout->start(30000);
    emit progress(QStringLiteral("Querying device identification service."));
    emit identifyRequested(m_requestId, m_identifierType, m_identifier);
}

void IdentifyDeviceStep::cancel()
{
    if (!m_pending) {
        emit completed(false, QStringLiteral("Step cancelled."));
        return;
    }
    finishFailure(QStringLiteral("Device identification cancelled."), true);
}

void IdentifyDeviceStep::onIdentified(const QString &requestId,
                                      const QJsonObject &deviceData)
{
    if (!m_pending || requestId != m_requestId)
        return;
    if (deviceData.value(QStringLiteral("identifierType")).toString()
            != m_identifierType
        || deviceData.value(QStringLiteral("identifier")).toString()
            != m_identifier) {
        finishFailure(
            QStringLiteral("Identification service returned data for a different identifier."),
            false);
        return;
    }

    const QJsonValue lastPhaseIdValue =
        deviceData.value(QStringLiteral("lastPhaseId"));
    const QJsonValue lastPhaseStatusValue =
        deviceData.value(QStringLiteral("lastPhaseStatus"));
    if (!lastPhaseIdValue.isDouble() || !lastPhaseStatusValue.isDouble()) {
        finishFailure(
            QStringLiteral("Identification service returned incomplete phase status."),
            false);
        return;
    }

    const int lastPhaseId = lastPhaseIdValue.toInt(MissingPhaseId);
    const int lastPhaseStatus = lastPhaseStatusValue.toInt(MissingPhaseId);
    if (lastPhaseId == MissingPhaseId) {
        finishFailure(QStringLiteral("Device has no recorded previous phase."),
                      false);
        return;
    }
    if (lastPhaseId == FinalUiPhaseId
        && m_mode != ParaFlow::WorkflowMode::Test
        && lastPhaseStatus != LastPhasePassed) {
        finishFailure(QStringLiteral("Device did not pass the Final-UI phase."),
                      false);
        return;
    }

    m_pending = false;
    m_timeout->stop();
    m_requestId.clear();
    emit outputAvailable(deviceData);
    emit completed(true, QStringLiteral("Device identified."));
}

void IdentifyDeviceStep::onIdentificationFailed(const QString &requestId,
                                                const QString &message)
{
    if (!m_pending || requestId != m_requestId)
        return;
    finishFailure(message.isEmpty()
                      ? QStringLiteral("Device identification failed.")
                      : message,
                  false);
}

void IdentifyDeviceStep::onTimeout()
{
    finishFailure(QStringLiteral("Device identification timed out."), true);
}

void IdentifyDeviceStep::finishFailure(const QString &message,
                                       bool cancelService)
{
    if (!m_pending)
        return;
    const QString requestId = m_requestId;
    m_pending = false;
    m_requestId.clear();
    m_timeout->stop();
    if (cancelService && m_service)
        emit cancelRequested(requestId);
    emit completed(false, message);
}
