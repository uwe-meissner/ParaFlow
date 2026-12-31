// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "workflowstep.h"

class QTimer;

class DelayStep final : public ParaFlow::WorkflowStep
{
    Q_OBJECT

public:
    using WorkflowStep::WorkflowStep;

public slots:
    void start(const QJsonObject &parameters) override;
    void cancel() override;

private:
    QTimer *m_timer = nullptr;
};
