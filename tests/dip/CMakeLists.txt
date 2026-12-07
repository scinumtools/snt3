# build test
file(GLOB TEST_FILES "*.cpp")
set(EXEC_NAME gtest-dip)

add_executable(${EXEC_NAME} ${TEST_FILES})
target_sources(${EXEC_NAME} PRIVATE "${PROJECT_SOURCE_DIR}/bindings/web/runtime.cpp")

target_include_directories(${EXEC_NAME}
  PRIVATE
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
)

target_link_libraries(${EXEC_NAME} PRIVATE GTest::gtest_main snt-dip-hdf5 HDF5::HDF5)
if(ENABLE_MAT)
    target_compile_definitions(${EXEC_NAME} PRIVATE SNT_DIP_ENABLE_MAT)
endif()

if(NOT ENABLE_CLANG_TIDY)
target_precompile_headers(${EXEC_NAME} PRIVATE pch_tests.h)
endif()

set_target_properties(${EXEC_NAME} PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

target_compile_definitions(${EXEC_NAME} PRIVATE 
    PROJECT_SOURCE_ROOT_DIR="${CMAKE_SOURCE_DIR}/"
)

gtest_discover_tests(${EXEC_NAME}
  DISCOVERY_TIMEOUT 30
  TEST_PREFIX gtest.dip.
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)

enable_coverage(${EXEC_NAME})

add_executable(gtest-dip-core-functions core/functions.cpp)
target_link_libraries(gtest-dip-core-functions PRIVATE GTest::gtest_main snt-dip)
if(ENABLE_MAT)
  target_compile_definitions(gtest-dip-core-functions PRIVATE SNT_DIP_ENABLE_MAT)
endif()
set_target_properties(gtest-dip-core-functions PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
gtest_discover_tests(gtest-dip-core-functions
  DISCOVERY_TIMEOUT 30
  TEST_PREFIX gtest.dip-core.
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)
enable_coverage(gtest-dip-core-functions)
