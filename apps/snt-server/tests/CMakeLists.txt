find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(SERVER_TESTS PUQConvert DIPSingleValue DIPProjectBundle DIPSchemaUploads DIPH5 DIPCompare DIPExport)
if(ENABLE_SNT_REPORT)
  list(APPEND SERVER_TESTS DIPReport)
endif()
if(ENABLE_MAT)
  list(APPEND SERVER_TESTS MATElement MATSubstance MATMaterial MATOpenAPI DIPFunctionCollectionsAreExplicit)
endif()
foreach(TEST_NAME ${SERVER_TESTS})
  add_test(
    NAME server.${TEST_NAME}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_server.py
            ${TEST_NAME} $<TARGET_FILE:snt>
  )
  set_tests_properties(server.${TEST_NAME} PROPERTIES TIMEOUT 30)
endforeach()

add_test(
  NAME server.http_security
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/test_http_security.py
          $<TARGET_FILE:snt> ${ENABLE_SNT_MCP}
)
set_tests_properties(server.http_security PROPERTIES TIMEOUT 30)
