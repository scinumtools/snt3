add_executable(ExampleSolverFunctions main.cpp)
target_link_libraries(ExampleSolverFunctions PRIVATE snt-exs)
set_target_properties(ExampleSolverFunctions PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
add_test(NAME example.exs.functions COMMAND ExampleSolverFunctions)
enable_coverage(ExampleSolverFunctions)
