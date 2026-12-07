add_executable(ExampleDipFunctionExpressions main.cpp)
target_link_libraries(ExampleDipFunctionExpressions PRIVATE snt-dip-hdf5)
set_target_properties(ExampleDipFunctionExpressions PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
enable_coverage(ExampleDipFunctionExpressions)
if(ENABLE_UNIT_TESTS)
  add_test(NAME example.dip.functions COMMAND ExampleDipFunctionExpressions)
endif()
