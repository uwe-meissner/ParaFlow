<!-- SPDX-FileCopyrightText: 2026 ParaFlow contributors -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# ParaFlow

ParaFlow is a Qt Widgets application for defining and executing ordered workflows.
This initial Qt 6 vertical slice establishes the CMake build, JSON workflow
validation, an asynchronous step-plugin contract, and a sample plugin.

## Build

Install Qt 6.10 (including Qt Base, Qt SQL with the SQLite driver, and Qt Tools)
and CMake 3.24 or newer.
Set `QT_ROOT`, `MINGW_ROOT`, and `NINJA_EXE`, then use the Windows preset:

```powershell
cmake --preset windows-mingw-debug
cmake --build --preset windows-mingw-debug
ctest --preset windows-mingw-debug
```

Use the MinGW compiler shipped with the matching Qt kit. The legacy application
is being migrated in vertical slices. The first device-identification slice uses a local SQLite training database with
synthetic records. The legacy MESAPI is intentionally not used. Production MES
connectivity, station policies, variant testing, and reprint/rework behavior are
not part of this training adapter.

## Workflow format

Workflow files are versioned JSON documents (JSON itself does not support comment
headers). Each step references a stable
plugin identifier, optional parameters, and success/failure destinations. Empty
destinations advance to the next listed step, or end the run when no step follows.
The reserved destinations `complete` and `failed` end the workflow.
An optional `deviceCompatibility` object can bind a workflow to the output of
one identification step:

```json
"deviceCompatibility": {
  "identifyStep": "identify",
  "typeDesignator": "PF-TRAIN-A",
  "productCode": "PF-TRAINING-A"
}
```

The type designator is required and the product code is optional. The runner
checks these values after the identified step succeeds. A mismatch follows that
step's failure path and remains a failed workflow, so later workflow actions
cannot proceed as if the loaded sequence matched. This slice validates device
compatibility metadata; legacy phase-specific sequence-file selection is not
implemented yet.

## Step plugins

Plugins export the `org.paraflow.WorkflowStepPlugin/2.0` interface and declare
their stable id, display name, version, API version, and required services in
Qt plugin metadata. The registry validates this metadata and exposes descriptors
for UI/catalog use. Steps receive a typed execution context, run asynchronously,
and may publish a JSON output object through the runner. The device-identification
service is asynchronous and cancelable. The training database is created under
Qt's `AppLocalDataLocation` and seeded on first run. To exercise the identification
plugin, select `training-identify-workflow.json`; synthetic identifiers include
`TRAINING-PSN-001` and `TRAINING-PUBLIC-001`. Seed records also cover a failed
Final-UI phase (`TRAINING-PSN-002`), unknown phase history
(`TRAINING-PSN-003`), and a failed non-Final-UI phase (`TRAINING-PSN-004`).
Production mode rejects failed Final-UI status and missing phase history; test
mode permits the failed Final-UI status but still requires phase history.
Version-1 training databases are migrated transactionally to schema version 2,
with existing device rows retained.

## Licensing

ParaFlow-authored files are provided under Apache-2.0. Third-party components
retain their original licenses and notices; see `NOTICE` as dependencies are
integrated.
