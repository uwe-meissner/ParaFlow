# SPDX-FileCopyrightText: 2026 ParaFlow contributors
# SPDX-License-Identifier: Apache-2.0

add_library(paraflow_identify_device_step MODULE
    identifydeviceplugin.cpp
    identifydeviceplugin.h
    identifydevicestep.cpp
    identifydevicestep.h
    identify-device.json
)

target_link_libraries(paraflow_identify_device_step PRIVATE paraflow_core Qt6::Core)
target_include_directories(paraflow_identify_device_step PRIVATE "${PROJECT_SOURCE_DIR}/src/core")
set_target_properties(paraflow_identify_device_step PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
)

foreach(config Debug Release RelWithDebInfo MinSizeRel)
    set_target_properties(paraflow_identify_device_step PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY_${config} "${CMAKE_BINARY_DIR}/plugins"
        RUNTIME_OUTPUT_DIRECTORY_${config} "${CMAKE_BINARY_DIR}/plugins"
    )
endforeach()
