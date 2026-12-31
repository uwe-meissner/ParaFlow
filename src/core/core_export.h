// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <QtCore/qglobal.h>

#if defined(PARAFLOW_CORE_BUILD)
#define PARAFLOW_CORE_EXPORT Q_DECL_EXPORT
#else
#define PARAFLOW_CORE_EXPORT Q_DECL_IMPORT
#endif
