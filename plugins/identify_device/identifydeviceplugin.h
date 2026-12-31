// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "workflowstep.h"

#include <QObject>

class IdentifyDevicePlugin final : public QObject, public ParaFlow::WorkflowStepPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID ParaFlowStepPlugin_iid FILE "identify-device.json")
    Q_INTERFACES(ParaFlow::WorkflowStepPlugin)

public:
    ParaFlow::WorkflowStep *createStep(
        const ParaFlow::WorkflowStepContext &context) override;
};
