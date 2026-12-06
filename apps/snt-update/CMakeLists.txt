target_sources(snt PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp")
target_include_directories(snt PRIVATE "${PROJECT_SOURCE_DIR}/external")
target_link_libraries(snt PRIVATE CURL::libcurl)

if(ENABLE_UNIT_TESTS)
  add_executable(snt-update-test-driver tests/update_driver.cc main.cpp)
  target_include_directories(snt-update-test-driver PRIVATE
    "${PROJECT_SOURCE_DIR}/src" "${PROJECT_SOURCE_DIR}/external")
  target_link_libraries(snt-update-test-driver PRIVATE snt-core CURL::libcurl)
  enable_coverage(snt-update-test-driver)
  set_target_properties(snt-update-test-driver PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
  add_test(NAME cli.update
    COMMAND ${CMAKE_COMMAND} -E env
      "SNT_EXECUTABLE=$<TARGET_FILE:snt>"
      "SNT_UPDATE_DRIVER=$<TARGET_FILE:snt-update-test-driver>"
      "${Python3_EXECUTABLE}" -m pytest -q
      "${SNT_CLI_TEST_DIR}/test_update.py")
endif()
