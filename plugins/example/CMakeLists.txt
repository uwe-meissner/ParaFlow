# SPDX-FileCopyrightText: 2026 ParaFlow contributors
# SPDX-License-Identifier: Apache-2.0

add_library(paraflow_example_step MODULE
    delaystep.cpp
    delaystep.h
    exampleplugin.cpp
    exampleplugin.h
    example-step.json
)

target_link_libraries(paraflow_example_step PRIVATE paraflow_core Qt6::Core)
target_include_directories(paraflow_example_step PRIVATE "${PROJECT_SOURCE_DIR}/src/core")
set_target_properties(paraflow_example_step PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
)

foreach(config Debug Release RelWithDebInfo MinSizeRel)
    set_target_properties(paraflow_example_step PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY_${config} "${CMAKE_BINARY_DIR}/plugins"
        RUNTIME_OUTPUT_DIRECTORY_${config} "${CMAKE_BINARY_DIR}/plugins"
    )
endforeach()
