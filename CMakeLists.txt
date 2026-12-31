# SPDX-FileCopyrightText: 2026 ParaFlow contributors
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.24)

project(ParaFlow VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.10 REQUIRED COMPONENTS Core Widgets Sql)
qt_standard_project_setup()

add_library(paraflow_core SHARED
    src/core/pluginregistry.cpp
    src/core/pluginregistry.h
    src/core/core_export.h
    src/core/workflowdefinition.cpp
    src/core/workflowdefinition.h
    src/core/deviceidentificationservice.h
    src/core/workflowrunner.cpp
    src/core/workflowrunner.h
    src/core/workflowstep.h
)
target_compile_definitions(paraflow_core PRIVATE PARAFLOW_CORE_BUILD)
target_link_libraries(paraflow_core PUBLIC Qt6::Core)
target_include_directories(paraflow_core PUBLIC src/core)

add_library(paraflow_training_adapter STATIC
    src/adapters/trainingdatabase/sqlitedeviceidentificationservice.cpp
    src/adapters/trainingdatabase/sqlitedeviceidentificationservice.h
)
target_link_libraries(paraflow_training_adapter PUBLIC paraflow_core Qt6::Sql)
target_include_directories(paraflow_training_adapter PUBLIC src)

add_executable(ParaFlow WIN32
    src/main.cpp
    src/ui/mainwindow.cpp
    src/ui/mainwindow.h
)
target_link_libraries(ParaFlow PRIVATE paraflow_core paraflow_training_adapter Qt6::Widgets)

add_subdirectory(plugins/example)
add_subdirectory(plugins/identify_device)

file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/examples")
configure_file(
    "${CMAKE_SOURCE_DIR}/examples/demo-workflow.json"
    "${CMAKE_BINARY_DIR}/examples/demo-workflow.json"
    COPYONLY
)
configure_file(
    "${CMAKE_SOURCE_DIR}/examples/training-identify-workflow.json"
    "${CMAKE_BINARY_DIR}/examples/training-identify-workflow.json"
    COPYONLY
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.10 REQUIRED COMPONENTS Test)
    add_executable(workflow_definition_tests
        tests/workflow_definition_tests.cpp
    )
    target_link_libraries(workflow_definition_tests PRIVATE paraflow_core Qt6::Test)
    add_test(NAME workflow_definition_tests COMMAND workflow_definition_tests)

    add_executable(workflow_runner_tests
        tests/workflow_runner_tests.cpp
    )
    target_link_libraries(workflow_runner_tests
        PRIVATE paraflow_core paraflow_training_adapter Qt6::Test
    )
    add_dependencies(workflow_runner_tests paraflow_example_step)
    add_dependencies(workflow_runner_tests paraflow_identify_device_step)
    add_test(NAME workflow_runner_tests COMMAND workflow_runner_tests)
    set_tests_properties(workflow_runner_tests PROPERTIES TIMEOUT 20)

    add_executable(training_database_tests
        tests/training_database_tests.cpp
    )
    target_link_libraries(training_database_tests
        PRIVATE paraflow_training_adapter Qt6::Test
    )
    add_test(NAME training_database_tests COMMAND training_database_tests)
    set_tests_properties(training_database_tests PROPERTIES TIMEOUT 20)
endif()
