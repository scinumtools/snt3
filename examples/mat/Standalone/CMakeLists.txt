file(GLOB EXEC_FILES "./*.cpp" "./**/*.cpp")
set(EXEC_NAME ExampleMatStandalone)

add_executable(${EXEC_NAME} ${EXEC_FILES})

target_link_libraries(${EXEC_NAME} PRIVATE snt-mat)

set_target_properties(${EXEC_NAME} PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

enable_coverage(${EXEC_NAME})
