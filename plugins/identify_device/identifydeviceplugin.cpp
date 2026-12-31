// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "identifydeviceplugin.h"

#include "identifydevicestep.h"

ParaFlow::WorkflowStep *IdentifyDevicePlugin::createStep(
    const ParaFlow::WorkflowStepContext &context)
{
    return new IdentifyDeviceStep(context.deviceIdentificationService,
                                  context.mode);
}
