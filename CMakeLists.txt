cmake_minimum_required(VERSION 3.16)
project(tq_ids_sat C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(PQ_BIT_WIDTH "4" CACHE STRING "PolarQuant bit width (0=FP32, 3, 4, 8)")
option(PQ_NO_ROTATION "Disable PolarQuant rotation (for INT baseline)" OFF)
option(PQ_ENABLE_QJL "Enable QJL sign-bit correction" ON)

add_compile_definitions(PQ_BIT_WIDTH=${PQ_BIT_WIDTH})
if(PQ_NO_ROTATION)
    add_compile_definitions(PQ_NO_ROTATION=1)
endif()
if(PQ_ENABLE_QJL)
    add_compile_definitions(PQ_ENABLE_QJL=1)
endif()

add_compile_options(-Wall -Wextra -Wpedantic)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_options(-g -fsanitize=address)
    add_link_options(-fsanitize=address)
else()
    add_compile_options(-O2)
endif()

set(SIM_SOURCES
    src/main.c
    src/tq_ids/tq_quantize.c
    src/tq_ids/tq_qjl.c
    src/tq_ids/tq_nn.c
    src/tq_ids/tq_codebook.c
    src/tq_ids/ids_classifier.c
    src/traffic/flow_feeder.c
    src/metrics/confusion_matrix.c
    src/metrics/cri_tracker.c
    src/satellite/coverage_model.c
    src/resilience/alert_buffer.c
    src/resilience/energy_model.c
    src/resilience/resilience_agent.c
)

add_executable(tq_ids_sim ${SIM_SOURCES})
target_include_directories(tq_ids_sim PRIVATE src)
target_link_libraries(tq_ids_sim m)

set(TEST_SOURCES
    tests/test_tq_quantize.c
    tests/test_tq_qjl.c
    tests/test_tq_nn.c
    tests/test_ids_classifier.c
    tests/test_alert_buffer.c
    tests/test_coverage_model.c
    tests/test_cri_tracker.c
    tests/test_flow_feeder.c
)

foreach(TEST_SRC ${TEST_SOURCES})
    get_filename_component(TEST_NAME ${TEST_SRC} NAME_WE)
    add_executable(${TEST_NAME}
        ${TEST_SRC}
        src/tq_ids/tq_quantize.c
        src/tq_ids/tq_qjl.c
        src/tq_ids/tq_nn.c
        src/tq_ids/tq_codebook.c
        src/tq_ids/ids_classifier.c
        src/traffic/flow_feeder.c
        src/metrics/confusion_matrix.c
        src/metrics/cri_tracker.c
        src/satellite/coverage_model.c
        src/resilience/alert_buffer.c
        src/resilience/energy_model.c
        src/resilience/resilience_agent.c
    )
    target_include_directories(${TEST_NAME} PRIVATE src tests)
    target_link_libraries(${TEST_NAME} m)
    add_test(NAME ${TEST_NAME} COMMAND ${TEST_NAME})
endforeach()

enable_testing()
