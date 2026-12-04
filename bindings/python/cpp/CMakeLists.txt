find_package(Python3 REQUIRED COMPONENTS Interpreter Development.Module)
find_package(pybind11 QUIET)  # for Linux and macOS build
if(NOT pybind11_FOUND)        # for Windows build
    include(FetchContent)
    FetchContent_Declare(
        pybind11
        GIT_REPOSITORY https://github.com/pybind/pybind11.git
        GIT_TAG v3.0.1
    )
    FetchContent_MakeAvailable(pybind11)
endif()

set(MODULE_NAME _snt)

file(GLOB SOURCE_FILES "./*.cpp")
pybind11_add_module(${MODULE_NAME} ${SOURCE_FILES})

# Link the Python import library so the linker can resolve Python C API symbols on Windows.
# Prefer the managed CMake targets provided by FindPython / FindPython3.
if (TARGET Python3::Python)
    message(STATUS "Linking ${MODULE_NAME} against Python3::Python")
    target_link_libraries(${MODULE_NAME} PRIVATE Python3::Python)
elseif (TARGET Python::Python)
    message(STATUS "Linking ${MODULE_NAME} against Python::Python")
    target_link_libraries(${MODULE_NAME} PRIVATE Python::Python)
else()
    # Diagnostic info if CI can't find the dev library
    message(STATUS "Python library target not found; printing Python3 variables for debugging:")
    message(STATUS "  Python3_EXECUTABLE: ${Python3_EXECUTABLE}")
    message(STATUS "  Python3_VERSION: ${Python3_VERSION}")
    message(STATUS "  Python3_INCLUDE_DIRS: ${Python3_INCLUDE_DIRS}")
    message(STATUS "  Python3_LIBRARIES: ${Python3_LIBRARIES}")
endif()

target_include_directories(${MODULE_NAME}
  PRIVATE
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
)

set_target_properties(${MODULE_NAME} PROPERTIES
    OUTPUT_NAME ${MODULE_NAME}
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/python/scinumtools3    
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/python/scinumtools3
)

file(MAKE_DIRECTORY
    ${CMAKE_BINARY_DIR}/python/scinumtools3
)

file(COPY
    ${CMAKE_SOURCE_DIR}/bindings/python/src/scinumtools3
    DESTINATION ${CMAKE_BINARY_DIR}/python
)
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/python/scinumtools3/resources)
configure_file(
    ${CMAKE_SOURCE_DIR}/docs/dipl/cheatsheet/dipl-cheatsheet.pdf
    ${CMAKE_BINARY_DIR}/python/scinumtools3/resources/dipl-cheatsheet.pdf COPYONLY
)

# copy _snt library from 'Release' or 'Debug' directory to the main directory
add_custom_command(TARGET ${MODULE_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:${MODULE_NAME}>"
        "${CMAKE_BINARY_DIR}/python/scinumtools3/"
)

# vcpkg places DLL dependencies beside the module in the configuration
# directory (for example, Release). Copy them with the .pyd used by pytest.
if(WIN32 AND CMAKE_CONFIGURATION_TYPES)
    add_custom_command(TARGET ${MODULE_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "$<TARGET_FILE_DIR:${MODULE_NAME}>"
            "${CMAKE_BINARY_DIR}/python/scinumtools3"
        VERBATIM
    )
endif()

# this needs to be here, so that ctest notice it!
if(
    ENABLE_CORE_PYTEST OR
    ENABLE_EXS_PYTEST OR
    ENABLE_VAL_PYTEST OR
    ENABLE_PUQ_PYTEST OR
    ENABLE_DIP_PYTEST OR
    ENABLE_MAT_PYTEST OR
    ENABLE_API_PYTEST
)

    # register pytests
    function(register_pytests MODULE_DIR)
    file(GLOB_RECURSE PYTEST_FILES "${CMAKE_SOURCE_DIR}/bindings/python/tests/${MODULE_DIR}/test_*.py")
    foreach(TEST_FILE ${PYTEST_FILES})
        get_filename_component(TEST_NAME ${TEST_FILE} NAME_WE)
        string(REGEX REPLACE "^test_" "" TEST_NAME ${TEST_NAME})

        # The cross-module example imports both public Python bindings. The
        # misc suite is registered whenever any binding tests are enabled, so
        # skip this example when either required submodule is disabled.
        if(MODULE_DIR STREQUAL "misc" AND TEST_NAME STREQUAL "example" AND
           (NOT ENABLE_DIP_PYBIND OR NOT ENABLE_PUQ_PYBIND))
            continue()
        endif()

        set(TEST_FULL_NAME pytest.${MODULE_DIR}.${TEST_NAME})
        add_test(
            NAME ${TEST_FULL_NAME}
            COMMAND ${Python3_EXECUTABLE} -m pytest -v ${TEST_FILE}
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/bindings/python/tests
        )
        set_tests_properties(${TEST_FULL_NAME} PROPERTIES 
            DEPENDS ${MODULE_NAME}
            ENVIRONMENT "PROJECT_SOURCE_ROOT=${CMAKE_SOURCE_DIR};SNT_TEST_PYTHON_DIR=${CMAKE_BINARY_DIR}/python"
        )
    endforeach()
    endfunction()

endif()

if (ENABLE_CORE_PYBIND)
   add_subdirectory(core)
endif()

if (ENABLE_VAL_PYBIND)
   add_subdirectory(val)
endif()

if (ENABLE_PUQ_PYBIND)
   add_subdirectory(puq)
endif()

if (ENABLE_DIP_PYBIND)
   add_subdirectory(dip)
endif()

if (ENABLE_API_PYBIND)
   add_subdirectory(api)
endif()

if (ENABLE_MAT_PYBIND)
   add_subdirectory(mat)
endif()

# The public dependency of snt-dip-hdf5 supplies the HDF5 C library to this module.
if (ENABLE_DIP_PYBIND)
    if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_link_options(${MODULE_NAME} PRIVATE "LINKER:--no-as-needed")
    endif()
endif()

if(
    ENABLE_CORE_PYTEST OR
    ENABLE_EXS_PYTEST OR
    ENABLE_VAL_PYTEST OR
    ENABLE_PUQ_PYTEST OR
    ENABLE_DIP_PYTEST OR
    ENABLE_MAT_PYTEST OR
    ENABLE_API_PYTEST
)
    register_pytests(misc)
    
    enable_testing()
    
    ### register pytest into ctest
    list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_LIST_DIR}/cmake)
    find_package(Pytest 8.2.1 REQUIRED)
endif()

# install python module
install(TARGETS ${MODULE_NAME}
        LIBRARY DESTINATION scinumtools3)
install(FILES ${CMAKE_SOURCE_DIR}/docs/dipl/cheatsheet/dipl-cheatsheet.pdf
        DESTINATION scinumtools3/resources)

enable_coverage(${MODULE_NAME})
