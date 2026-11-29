target_compile_definitions(${MODULE_NAME} PRIVATE ENABLE_MAT_PYBIND)
file(GLOB SOURCE_FILES "./*.cpp")
target_sources(${MODULE_NAME} PRIVATE ${SOURCE_FILES})
target_link_libraries(${MODULE_NAME} PRIVATE snt-mat)

if(ENABLE_MAT_PYTEST)
    register_pytests(mat)
endif()
