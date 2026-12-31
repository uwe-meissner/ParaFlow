// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "core_export.h"

#include <QJsonObject>
#include <QObject>
#include <QString>

namespace ParaFlow {

class PARAFLOW_CORE_EXPORT DeviceIdentificationService : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;
    ~DeviceIdentificationService() override = default;

public slots:
    // Implementations must return promptly and report results asynchronously.
    virtual void identify(const QString &requestId,
                          const QString &identifierType,
                          const QString &identifier) = 0;
    virtual void cancel(const QString &requestId) = 0;

signals:
    void identified(const QString &requestId, const QJsonObject &deviceData);
    void identificationFailed(const QString &requestId, const QString &message);
};

} // namespace ParaFlow
