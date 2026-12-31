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
is being migrated in vertical slices; The first production-oriented plugin slice is the `s2_label1` device-identification
step. It uses an injected asynchronous service contract; the legacy MES and
offline adapters, station policies, variant testing, and reprint/rework behavior
are still to be migrated.

## Workflow format

Workflow files are versioned JSON documents (JSON itself does not support comment
headers). Each step references a stable
plugin identifier, optional parameters, and success/failure destinations. Empty
destinations advance to the next listed step, or end the run when no step follows.
The reserved destinations `complete` and `failed` end the workflow.

## Step plugins

Plugins export the `org.paraflow.WorkflowStepPlugin/2.0` interface and declare
their stable id, display name, version, API version, and required services in
Qt plugin metadata. The registry validates this metadata and exposes descriptors
for UI/catalog use. Steps receive a typed execution context, run asynchronously,
and may publish a JSON output object through the runner. The device-identification
service is asynchronous and cancelable; its production MES implementation will
be migrated separately from the step.

## Licensing

ParaFlow-authored files are provided under Apache-2.0. Third-party components
retain their original licenses and notices; see `NOTICE` as dependencies are
integrated.
