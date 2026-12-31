// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "deviceidentificationservice.h"

#include <QSet>
#include <QThreadPool>

namespace ParaFlow {

class SqliteDeviceIdentificationService final
    : public DeviceIdentificationService
{
    Q_OBJECT

public:
    explicit SqliteDeviceIdentificationService(QString databasePath,
                                               QObject *parent = nullptr);
    ~SqliteDeviceIdentificationService() override;

    static bool initializeDatabase(const QString &databasePath,
                                   QString &error);

public slots:
    void identify(const QString &requestId,
                  const QString &identifierType,
                  const QString &identifier) override;
    void cancel(const QString &requestId) override;

private:
    bool takeCancellation(const QString &requestId);

    QString m_databasePath;
    QThreadPool m_pool;
    QSet<QString> m_activeRequests;
    QSet<QString> m_cancelledRequests;
};

} // namespace ParaFlow
