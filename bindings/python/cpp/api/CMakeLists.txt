target_compile_definitions(${MODULE_NAME} PRIVATE ENABLE_API_PYBIND)
if(ENABLE_MAT_PYBIND)
    target_compile_definitions(${MODULE_NAME} PRIVATE ENABLE_MAT_PYBIND)
endif()
file(GLOB SOURCE_FILES "./*.cpp")    
if(NOT ENABLE_MAT_PYBIND)
    list(FILTER SOURCE_FILES EXCLUDE REGEX "/bind_mat\\.cpp$")
endif()
target_sources(${MODULE_NAME} PRIVATE ${SOURCE_FILES})
target_link_libraries(${MODULE_NAME} PRIVATE snt-api)

target_include_directories(${MODULE_NAME}
  PRIVATE
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src>
)

if (ENABLE_API_PYTEST)
    register_pytests(api)
endif()
