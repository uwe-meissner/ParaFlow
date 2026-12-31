// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "delaystep.h"

#include <QJsonValue>
#include <QTimer>

void DelayStep::start(const QJsonObject &parameters)
{
    const QJsonValue delayValue = parameters.value(QStringLiteral("delayMs"));
    const int delayMs = delayValue.isUndefined() ? 0 : delayValue.toInt(-1);
    if (delayMs < 0 || delayMs > 60000) {
        emit completed(false, QStringLiteral("delayMs must be between 0 and 60000."));
        return;
    }

    const QString message = parameters.value(QStringLiteral("message"))
                                .toString(QStringLiteral("Step completed."));
    emit progress(message);
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, [this, message] {
        m_timer = nullptr;
        emit completed(true, message);
    });
    m_timer->start(delayMs);
}

void DelayStep::cancel()
{
    if (m_timer) {
        m_timer->stop();
        m_timer->deleteLater();
        m_timer = nullptr;
    }
    emit completed(false, QStringLiteral("Step cancelled."));
}
