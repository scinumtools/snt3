target_sources(snt PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/docs.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/experiment.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/format.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/init.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/lint.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/package.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/pattern.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/semantic.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/setup.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/validate.cpp")

# Generate CLI documentation from the same Markdown chapters used for the DIPL PDF.
file(GLOB_RECURSE SNT_DIPL_DOC_FILES CONFIGURE_DEPENDS
  "${PROJECT_SOURCE_DIR}/docs/dipl/*.md"
  "${PROJECT_SOURCE_DIR}/docs/dipl/*.ebnf")
set(SNT_DIPL_DOC_HEADER "${CMAKE_CURRENT_BINARY_DIR}/dip_docs_generated.inc")
add_custom_command(
  OUTPUT "${SNT_DIPL_DOC_HEADER}"
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/generate_dip_docs.py"
    --root "${PROJECT_SOURCE_DIR}" --output "${SNT_DIPL_DOC_HEADER}"
  DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generate_dip_docs.py"
    "${PROJECT_SOURCE_DIR}/docs/dipl/pandoc.yaml" ${SNT_DIPL_DOC_FILES}
  VERBATIM)
add_custom_target(snt-dip-docs DEPENDS "${SNT_DIPL_DOC_HEADER}")
add_dependencies(snt snt-dip-docs)
target_sources(${EXEC_NAME} PRIVATE "${SNT_DIPL_DOC_HEADER}")
target_include_directories(${EXEC_NAME} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

if(ENABLE_UNIT_TESTS)
  add_test(NAME cli.docs
    COMMAND "${Python3_EXECUTABLE}" "${SNT_CLI_TEST_DIR}/docs.py"
      "$<TARGET_FILE:snt>" "${PROJECT_SOURCE_DIR}")
  set(GENERATED_PARAMETERS_DIR "${CMAKE_CURRENT_BINARY_DIR}/tests/generated-parameters")
  set(GENERATED_CPP_HEADER "${GENERATED_PARAMETERS_DIR}/parameters.hpp")
  set(GENERATED_C_HEADER "${GENERATED_PARAMETERS_DIR}/parameters.h")
  set(GENERATED_PARAMETERS_DIP "${PROJECT_SOURCE_DIR}/tests/dip/fixtures/generated_parameters.dip")
  add_custom_command(
    OUTPUT "${GENERATED_CPP_HEADER}" "${GENERATED_C_HEADER}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${GENERATED_PARAMETERS_DIR}"
    COMMAND $<TARGET_FILE:snt> dip parse -i file
      "${GENERATED_PARAMETERS_DIP}"
      --generate cpp "${GENERATED_CPP_HEADER}"
    COMMAND $<TARGET_FILE:snt> dip parse -i file
      "${GENERATED_PARAMETERS_DIP}"
      --generate c "${GENERATED_C_HEADER}"
    DEPENDS snt "${GENERATED_PARAMETERS_DIP}"
    VERBATIM
  )
  add_custom_target(snt-generated-parameters
    DEPENDS "${GENERATED_CPP_HEADER}" "${GENERATED_C_HEADER}")
  add_executable(snt-generated-parameters-cpp
    "${PROJECT_SOURCE_DIR}/tests/dip/fixtures/generated_parameters_cpp.cpp")
  add_executable(snt-generated-parameters-c
    "${PROJECT_SOURCE_DIR}/tests/dip/fixtures/generated_parameters_c.c")
  target_include_directories(snt-generated-parameters-cpp PRIVATE "${GENERATED_PARAMETERS_DIR}")
  target_include_directories(snt-generated-parameters-c PRIVATE "${GENERATED_PARAMETERS_DIR}")
  add_dependencies(snt-generated-parameters-cpp snt-generated-parameters)
  add_dependencies(snt-generated-parameters-c snt-generated-parameters)
  add_test(NAME cli.generated.cpp-values COMMAND $<TARGET_FILE:snt-generated-parameters-cpp>)
  add_test(NAME cli.generated.c-values COMMAND $<TARGET_FILE:snt-generated-parameters-c>)

  add_snt_pytest(cli.dip.persistence test_dip_persistence.py)
  add_snt_pytest(cli.dip.exists test_dip_exists.py)
  add_snt_pytest(cli.dip.experiment test_dip_experiment.py)
  add_snt_pytest(cli.init test_init.py)
  add_snt_pytest(cli.dip.comparison test_dip_comparison.py)
  add_snt_pytest(cli.dip.semantic test_dip_semantic.py)
  add_snt_pytest(cli.dip.records test_dip_records.py)
  add_snt_pytest(cli.dip.bundle test_dip_bundle.py)
  add_snt_pytest(cli.dip.formatter test_formatter.py)
  add_snt_pytest(cli.dip.validator test_validator.py)
  add_snt_pytest(cli.dip.linter test_linter.py)
  add_snt_pytest(cli.pattern test_pattern.py)
endif()
