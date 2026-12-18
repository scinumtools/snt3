cmake_minimum_required(VERSION 3.22)
set(SNT_WEB_PACKAGE_DIR "${CMAKE_BINARY_DIR}/package")
include("${CMAKE_CURRENT_LIST_DIR}/package.cmake")
project(snt_dipl_web VERSION "${SNT_WEB_VERSION}" LANGUAGES CXX)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${SNT_ROOT}/settings.env" "${CMAKE_CURRENT_LIST_DIR}/package.json")

if(NOT EMSCRIPTEN)
  message(FATAL_ERROR "Build this integration with emcmake cmake -S bindings/web -B build-web")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Emscripten renamed TOTAL_STACK to STACK_SIZE. Probe the linker setting so
# distribution-packaged and current SDK toolchains both get the same stack.
include(CheckLinkerFlag)
check_linker_flag(CXX "-sSTACK_SIZE=4194304" SNT_WEB_HAS_STACK_SIZE)
if(SNT_WEB_HAS_STACK_SIZE)
  set(SNT_WEB_STACK_OPTION "-sSTACK_SIZE=4194304")
else()
  check_linker_flag(CXX "-sTOTAL_STACK=4194304" SNT_WEB_HAS_TOTAL_STACK)
  if(NOT SNT_WEB_HAS_TOTAL_STACK)
    message(FATAL_ERROR "Emscripten does not support a recognized stack-size setting")
  endif()
  set(SNT_WEB_STACK_OPTION "-sTOTAL_STACK=4194304")
endif()

# Compile the existing language implementation without native persistence,
# reports, adapters, or application front ends. No browser parser is forked.
file(GLOB_RECURSE SNT_SOURCES CONFIGURE_DEPENDS
  "${SNT_ROOT}/src/snt/core/*.cpp"
  "${SNT_ROOT}/src/snt/exs/*.cpp"
  "${SNT_ROOT}/src/snt/val/*.cpp"
  "${SNT_ROOT}/src/snt/puq/*.cpp"
  "${SNT_ROOT}/src/snt/mat/*.cpp"
  "${SNT_ROOT}/src/snt/dip/*.cpp")
list(FILTER SNT_SOURCES EXCLUDE REGEX "/(hdf5|report|adapter|generate)/")
list(FILTER SNT_SOURCES EXCLUDE REGEX "/functions/hdf5\\.cpp$")
list(FILTER SNT_SOURCES EXCLUDE REGEX "/pattern/hdf5_reader\\.cpp$")
list(FILTER SNT_SOURCES EXCLUDE REGEX "/pattern/checker\\.cpp$")
# Archive editing reopens and rewrites DIPH5 files through native HDF5.
list(FILTER SNT_SOURCES EXCLUDE REGEX "/src/snt/dip/analysis/(archive_edit|preview)\\.cpp$")

add_executable(dipl_web
  embind.cpp
  runtime.cpp
  "${SNT_ROOT}/src/snt/api/puq_convert.cpp"
  "${SNT_ROOT}/src/snt/api/mat_eval.cpp"
  "${SNT_ROOT}/src/snt/api/mat_json.cpp"
  ${SNT_SOURCES})
target_include_directories(dipl_web PRIVATE "${SNT_ROOT}/include" "${SNT_ROOT}/src")
target_compile_definitions(dipl_web PRIVATE SNT_DIP_ENABLE_MAT CODE_VERSION="${SNT_WEB_VERSION}")
target_compile_options(dipl_web PRIVATE -fexceptions)
target_link_options(dipl_web PRIVATE
  --bind
  -fexceptions
  "-sMODULARIZE=1"
  "-sEXPORT_ES6=1"
  "-sEXPORT_NAME=createDIPLRuntime"
  "-sENVIRONMENT=web,worker,node"
  "-sALLOW_MEMORY_GROWTH=1"
  "-sFORCE_FILESYSTEM=1"
  "-sEXPORTED_RUNTIME_METHODS=['FS']"
  "-sINITIAL_MEMORY=33554432"
  "${SNT_WEB_STACK_OPTION}"
  "-sSTACK_OVERFLOW_CHECK=2")
set_target_properties(dipl_web PROPERTIES
  SUFFIX ".mjs"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/dist")

configure_file(index.mjs "${SNT_WEB_PACKAGE_DIR}/index.mjs" COPYONLY)
configure_file(index.d.ts "${SNT_WEB_PACKAGE_DIR}/index.d.ts" COPYONLY)
file(MAKE_DIRECTORY "${SNT_WEB_PACKAGE_DIR}/dist")
add_custom_command(TARGET dipl_web POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "$<TARGET_FILE:dipl_web>"
    "${CMAKE_CURRENT_SOURCE_DIR}/dist/dipl_web.wasm"
    "${SNT_WEB_PACKAGE_DIR}/dist"
  VERBATIM)
