// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "exampleplugin.h"

#include "delaystep.h"

ParaFlow::WorkflowStep *ExamplePlugin::createStep(
    const ParaFlow::WorkflowStepContext &context)
{
    Q_UNUSED(context);
    return new DelayStep;
}
