cmake_minimum_required(VERSION 3.22)

project(snt3_dip_adapter LANGUAGES CXX)

if(NOT SNT3_SOURCE_DIR)
    message(FATAL_ERROR "SNT3_SOURCE_DIR is required")
endif()
if(NOT SNT3_CODE_VERSION)
    message(FATAL_ERROR "SNT3_CODE_VERSION is required")
endif()

get_filename_component(SNT3_SOURCE_DIR "${SNT3_SOURCE_DIR}" ABSOLUTE)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(MSVC)
    add_compile_options(/utf-8)
else()
    add_compile_options(-Wno-deprecated)
endif()

find_package(HDF5 REQUIRED COMPONENTS C)

include("${SNT3_SOURCE_DIR}/cmake/snt-dip-hdf5.cmake")
snt3_add_dip_hdf5_adapter(snt-dip-hdf5 "${SNT3_SOURCE_DIR}" "${SNT3_CODE_VERSION}")
snt3_write_hdf5_link_file("${CMAKE_BINARY_DIR}/hdf5-link.txt")
