<!-- SPDX-FileCopyrightText: 2026 ParaFlow contributors -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# ParaFlow

ParaFlow is a Qt Widgets application for defining and executing ordered workflows.
This initial Qt 6 vertical slice establishes the CMake build, JSON workflow
validation, an asynchronous step-plugin contract, and a sample plugin.

## Build

Install Qt 6.10 (including Qt Base and Qt Tools) and CMake 3.24 or newer.
Set `QT_ROOT`, `MINGW_ROOT`, and `NINJA_EXE`, then use the Windows preset:

```powershell
cmake --preset windows-mingw-debug
cmake --build --preset windows-mingw-debug
ctest --preset windows-mingw-debug
```

Use the MinGW compiler shipped with the matching Qt kit. The legacy application
is being migrated in vertical slices; the current target does not yet include
the old production flows, device integrations, printer support, or MES plugins.

## Workflow format

Workflow files are versioned JSON documents (JSON itself does not support comment
headers). Each step references a stable
plugin identifier, optional parameters, and success/failure destinations. Empty
destinations advance to the next listed step, or end the run when no step follows.
The reserved destinations `complete` and `failed` end the workflow.

## Licensing

ParaFlow-authored files are provided under Apache-2.0. Third-party components
retain their original licenses and notices; see `NOTICE` as dependencies are
integrated.
