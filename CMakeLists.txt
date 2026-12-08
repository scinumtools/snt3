cmake_minimum_required(VERSION 3.22)
cmake_policy(SET CMP0074 NEW)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

# set environmental variables
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/settings.env"
)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/settings.env" ENV_CONTENTS)
string(REGEX MATCH "CODE_VERSION=([^\n\r]*)" _ ${ENV_CONTENTS})
string(REGEX REPLACE ".*CODE_VERSION=([^\n\r]*).*" "\\1" CODE_VERSION "${_}")

project(scinumtools3 VERSION "${CODE_VERSION}" LANGUAGES C CXX)
if(CMAKE_CROSSCOMPILING)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
endif()
include(GNUInstallDirs)
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/snt-json.cmake")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    # compile as UTF-8 on Windows
    add_compile_options(/utf-8)
else()
    # use flag only on macOS and linux
    add_compile_options(-Wno-deprecated)
endif()

set(MODULE_NAME snt)
#set(CMAKE_INSTALL_PREFIX "${CMAKE_BINARY_DIR}/install")
set(CMAKE_INSTALL_BINDIR bin CACHE STRING "Executable installation directory")
set(CMAKE_INSTALL_LIBDIR lib)
set(CMAKE_INSTALL_INCLUDEDIR include)

# limit error number
if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    add_compile_options(-ferror-limit=3)
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    add_compile_options(-fmax-errors=3)
endif()

# ensure all targets (executables, static libs, shared libs) are built with -fPIC if required
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# set preprocessor flags
add_compile_definitions(CODE_VERSION="${CODE_VERSION}")
configure_file(
    ${CMAKE_SOURCE_DIR}/cmake/settings.h.in
    ${CMAKE_BINARY_DIR}/settings.h
)

# force macro paths (__FILE__) to start from the source directory and not from the system root
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
    add_compile_options(
        "-fmacro-prefix-map=${CMAKE_SOURCE_DIR}=scinumtools3"
    )
endif()

# analyze code compilation
option(ENABLE_TIME_TRACE "Enable Clang time tracing" OFF)
if(ENABLE_TIME_TRACE)
    add_compile_options(-ftime-trace)
endif()

# pad strings right
function(pad_right out value width)
    string(LENGTH "${value}" len)
    math(EXPR pad "${width} - ${len}")

    if(pad GREATER 0)
        string(REPEAT " " ${pad} spaces)
        set(${out} "${value}${spaces}" PARENT_SCOPE)
    else()
        set(${out} "${value}" PARENT_SCOPE)
    endif()
endfunction()

# function that sets generic module options
function(set_module_options NAME DEFAULT_MODULES DEFAULT_PYTHON DEFAULT_TESTS)
    # set default values
    option(ENABLE_${NAME} "Enable ${NAME}" ${DEFAULT_MODULES})
    option(ENABLE_${NAME}_GTEST "Enable ${NAME} gtests" ${DEFAULT_TESTS})
    option(ENABLE_${NAME}_PYBIND "Enable ${NAME} pytests" ${DEFAULT_PYTHON})
    option(ENABLE_${NAME}_PYTEST "Enable ${NAME} pytests" ${DEFAULT_TESTS})
    # set parts off if main switch is off
    if(NOT ENABLE_${NAME})
        set(ENABLE_${NAME}_GTEST OFF CACHE BOOL "" FORCE)
        set(ENABLE_${NAME}_PYBIND OFF CACHE BOOL "" FORCE)
    endif()
    if(NOT ENABLE_${NAME}_PYBIND)
        set(ENABLE_${NAME}_PYTEST OFF CACHE BOOL "" FORCE)
    endif()
    pad_right( STATUS_NAME "${NAME}" 4)
    pad_right( STATUS_MODULE "${ENABLE_${NAME}}" 7)
    pad_right( STATUS_GTEST "${ENABLE_${NAME}_GTEST}" 7)
    pad_right( STATUS_PYBIND "${ENABLE_${NAME}_PYBIND}" 7)
    pad_right( STATUS_PYTEST "${ENABLE_${NAME}_PYTEST}" 7)
    message(STATUS "${STATUS_NAME} ${STATUS_MODULE} ${STATUS_GTEST} ${STATUS_PYBIND} ${STATUS_PYTEST}")
endfunction()

# set options for all modules
message("Scientific Numerical Tools v3 (SNT)")
message("Code version: ${CODE_VERSION}")
message(STATUS "Compiled parts:")
option(ENABLE_UNIT_TESTS "Main testing enabler" ON)  # switch off all tests
message(STATUS "ENABLE_UNIT_TESTS            ${ENABLE_UNIT_TESTS}")
option(ENABLE_BINDING_PYTHON "Main Python bind enabler" ON)  # switch off all pybinds 
option(ENABLE_BINDING_C "Build the C ABI binding" ON)
option(ENABLE_CABI_GTEST "Enable C ABI gtests" "${ENABLE_UNIT_TESTS}")
if(NOT ENABLE_UNIT_TESTS OR NOT ENABLE_BINDING_C)
    set(ENABLE_CABI_GTEST OFF CACHE BOOL "" FORCE)
endif()
message(STATUS "ENABLE_BINDING_PYTHON        ${ENABLE_BINDING_PYTHON}")
message(STATUS "ENABLE_CABI_GTEST            ${ENABLE_CABI_GTEST}")
message(STATUS "     Module  GTests  PyBind  PyTests")
set_module_options(CORE ON "${ENABLE_BINDING_PYTHON}" "${ENABLE_UNIT_TESTS}")
set_module_options(EXS ON OFF "${ENABLE_UNIT_TESTS}")
# EXS is a C++ implementation detail used by PUQ; it has no standalone
# Python binding, so its Python binding option is intentionally disabled.
set_module_options(VAL ON "${ENABLE_BINDING_PYTHON}" "${ENABLE_UNIT_TESTS}")
set_module_options(PUQ ON "${ENABLE_BINDING_PYTHON}" "${ENABLE_UNIT_TESTS}")
set_module_options(DIP ON "${ENABLE_BINDING_PYTHON}" "${ENABLE_UNIT_TESTS}")
set_module_options(MAT ON "${ENABLE_BINDING_PYTHON}" "${ENABLE_UNIT_TESTS}")
set_module_options(API ON "${ENABLE_BINDING_PYTHON}" "${ENABLE_UNIT_TESTS}")

if(ENABLE_DIP)
    find_package(HDF5 REQUIRED COMPONENTS C)
endif()
option(ENABLE_SNT_REPORT "Enable DIP report generation" "${ENABLE_DIP}")
message(STATUS "ENABLE_SNT_REPORT            ${ENABLE_SNT_REPORT}")
if(ENABLE_SNT_REPORT AND NOT ENABLE_DIP)
    message(FATAL_ERROR "snt report requires ENABLE_DIP.")
endif()

# enable building of executables
option(ENABLE_EXEC_APPS "Enable build of SNT application" ON)
message(STATUS "ENABLE_EXEC_APPS             ${ENABLE_EXEC_APPS}")
option(ENABLE_EXEC_APPS_SNT "Enable main SciNumTools CLI executable" "${ENABLE_EXEC_APPS}")
message(STATUS "ENABLE_EXEC_APPS_SNT         ${ENABLE_EXEC_APPS_SNT}")
option(ENABLE_SNT_DMAP "Enable snt dmap command support" "${ENABLE_EXEC_APPS_SNT}")
message(STATUS "ENABLE_SNT_DMAP              ${ENABLE_SNT_DMAP}")
# Server and viewer are optional modules of the main executable.
option(ENABLE_SNT_SERVER "Enable snt server command support" "${ENABLE_EXEC_APPS_SNT}")
message(STATUS "ENABLE_SNT_SERVER            ${ENABLE_SNT_SERVER}")
option(ENABLE_SNT_MCP "Enable native snt mcp command support" "${ENABLE_EXEC_APPS_SNT}")
message(STATUS "ENABLE_SNT_MCP               ${ENABLE_SNT_MCP}")
option(ENABLE_SNT_VIEW "Enable snt view command support" OFF)
message(STATUS "ENABLE_SNT_VIEW              ${ENABLE_SNT_VIEW}")
if((ENABLE_SNT_SERVER OR ENABLE_SNT_MCP OR ENABLE_SNT_VIEW OR ENABLE_SNT_DMAP) AND
   NOT (ENABLE_EXEC_APPS AND ENABLE_EXEC_APPS_SNT AND ENABLE_PUQ AND ENABLE_DIP AND ENABLE_API))
    message(FATAL_ERROR "snt modules require ENABLE_EXEC_APPS, ENABLE_EXEC_APPS_SNT, ENABLE_PUQ, ENABLE_DIP, and ENABLE_API.")
endif()
option(ENABLE_EXEC_EXAMPLES "Enable build of example executables" ON)
message(STATUS "ENABLE_EXEC_EXAMPLES         ${ENABLE_EXEC_EXAMPLES}")
option(ENABLE_EXEC_BENCHMARKS "Build benchmarks" OFF)
message(STATUS "ENABLE_EXEC_BENCHMARKS       ${ENABLE_EXEC_BENCHMARKS}")

# run ctests
option(RUN_UNIT_TESTS "Run tests after building" OFF)
message(STATUS "RUN_UNIT_TESTS               ${RUN_UNIT_TESTS}")

# import GTest
###############

# this needs to be here, so that ctest notice it!
if(ENABLE_UNIT_TESTS)
  find_package(GTest QUIET)  # usualy for Linux and macOS build
  if(NOT GTest_FOUND)  # needed for Windows build
      include(FetchContent)
      if(WIN32)
          set(gtest_disable_pthreads ON CACHE BOOL
              "Disable pthreads for GoogleTest on Windows" FORCE)
      endif()
      FetchContent_Declare(
          googletest
          URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
      )
      FetchContent_MakeAvailable(googletest)
  endif()
  include_directories(${GTEST_INCLUDE_DIRS})
  set(CMAKE_GTEST_DISCOVER_TESTS_DISCOVERY_MODE PRE_TEST)
  include(GoogleTest)
  enable_testing()
endif()

# enable clang-tidy during the compilation
##########################################

option(ENABLE_CLANG_TIDY "Run clang-tidy during build" OFF)
if(ENABLE_CLANG_TIDY)
    find_program(CLANG_TIDY_COMMAND NAMES clang-tidy)
    if(NOT CLANG_TIDY_COMMAND)
        message(FATAL_ERROR "clang-tidy not found!")
    else()
        message(STATUS "Running with clang-tidy ${ENABLE_CLANG_TIDY}")
    endif()

    # This makes all targets run clang-tidy automatically during compilation
    set(CMAKE_CXX_CLANG_TIDY ${CLANG_TIDY_COMMAND}
    			     -p=${CMAKE_BINARY_DIR})
endif()

# enable coverate calculation
#############################
option(ENABLE_COVERAGE "Enable code coverage" OFF)
message(STATUS "ENABLE_COVERAGE              ${ENABLE_COVERAGE}")
function(enable_coverage target)
    if(ENABLE_COVERAGE)
        target_compile_options(${target} PRIVATE -O0 -g --coverage)
        target_link_options(${target} PRIVATE --coverage)
    endif()
endfunction()

# compile libraries and executables
###################################

set(SNT3_PREBUILT_PREFIX "" CACHE PATH
    "Installed SNT3 native prefix to reuse instead of building native libraries")
if(NOT SNT3_PREBUILT_PREFIX AND DEFINED ENV{SNT3_PREBUILT_PREFIX})
    set(SNT3_PREBUILT_PREFIX "$ENV{SNT3_PREBUILT_PREFIX}" CACHE PATH
        "Installed SNT3 native prefix to reuse instead of building native libraries" FORCE)
endif()
if(SNT3_PREBUILT_PREFIX)
    get_filename_component(SNT3_PREBUILT_PREFIX "${SNT3_PREBUILT_PREFIX}" ABSOLUTE)
    if(NOT EXISTS "${SNT3_PREBUILT_PREFIX}/lib/cmake/snt/snt-config.cmake")
        message(FATAL_ERROR
            "SNT3_PREBUILT_PREFIX does not contain lib/cmake/snt/snt-config.cmake: ${SNT3_PREBUILT_PREFIX}")
    endif()
    if(NOT ENABLE_BINDING_PYTHON)
        message(FATAL_ERROR "SNT3_PREBUILT_PREFIX requires ENABLE_BINDING_PYTHON=ON")
    endif()
    if(ENABLE_BINDING_C OR ENABLE_EXEC_APPS OR ENABLE_EXEC_EXAMPLES OR
       ENABLE_EXEC_BENCHMARKS OR ENABLE_UNIT_TESTS)
        message(FATAL_ERROR
            "SNT3_PREBUILT_PREFIX only supports Python binding builds; disable native executables, tests, and the C ABI")
    endif()
    if(NOT ENABLE_SNT_REPORT)
        message(FATAL_ERROR "SNT3_PREBUILT_PREFIX requires ENABLE_SNT_REPORT=ON")
    endif()
    list(PREPEND CMAKE_PREFIX_PATH "${SNT3_PREBUILT_PREFIX}")
    find_package(snt CONFIG REQUIRED)
    message(STATUS "Reusing prebuilt SNT3 native prefix: ${SNT3_PREBUILT_PREFIX}")
else()
    add_subdirectory(src)              # build dip-cpp library
endif()
if (ENABLE_EXEC_APPS)
    add_subdirectory(apps)             # build executable applications
endif()
if (ENABLE_EXEC_EXAMPLES)
    add_subdirectory(examples)         # build example applications
endif()
add_subdirectory(tests)                # build gtest executable

if(ENABLE_UNIT_TESTS AND TARGET snt AND NOT CMAKE_CROSSCOMPILING)
    add_subdirectory(bindings/cmake/tests)
endif()

if (ENABLE_BINDING_PYTHON)
   add_subdirectory(bindings/python/cpp)  # build Python bindings
endif()
if (ENABLE_BINDING_C AND ENABLE_PUQ AND ENABLE_DIP)
   add_subdirectory(bindings/c)
endif()


# setup Google Benchmark
########################

if(ENABLE_EXEC_BENCHMARKS)

  find_package(benchmark 1.8.3 CONFIG QUIET)
  if(NOT benchmark_FOUND)
    include(FetchContent)

    FetchContent_Declare(
        benchmark
        GIT_REPOSITORY https://github.com/google/benchmark.git
        GIT_TAG v1.8.3
    )

    set(BENCHMARK_ENABLE_TESTING OFF)
    FetchContent_MakeAvailable(benchmark)

    set_target_properties(
        benchmark
        benchmark_main
        PROPERTIES
        CXX_CLANG_TIDY ""
    )
  endif()

  add_subdirectory(benchmarks)
endif()

# create cmake export files
###########################

if(NOT SNT3_PREBUILT_PREFIX)
    include(CMakePackageConfigHelpers)

    configure_package_config_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/cmake/${MODULE_NAME}-config.cmake.in
        "${CMAKE_CURRENT_BINARY_DIR}/${MODULE_NAME}-config.cmake"
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${MODULE_NAME}
        PATH_VARS CMAKE_INSTALL_INCLUDEDIR
    )

    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/${MODULE_NAME}-config-version.cmake"
        VERSION ${CODE_VERSION}
        COMPATIBILITY AnyNewerVersion
    )

    # install files
    ###############

    install(FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/bindings/cmake/SNTDIPL.cmake"
            "${CMAKE_CURRENT_BINARY_DIR}/${MODULE_NAME}-config.cmake"
            "${CMAKE_CURRENT_BINARY_DIR}/${MODULE_NAME}-config-version.cmake"
            DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${MODULE_NAME}
    )

    install(EXPORT TargetsSNT
            FILE ${MODULE_NAME}-targets.cmake
            DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/${MODULE_NAME}"
    )

    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/docs/dipl/cheatsheet/dipl-cheatsheet.pdf"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/snt3")
endif()

# running ctest
###############

if(RUN_UNIT_TESTS)
    execute_process(
        COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        RESULT_VARIABLE CTEST_RESULT
    )

    if(NOT CTEST_RESULT EQUAL 0)
        message(FATAL_ERROR "Unit tests failed.")
    endif()
endif()
