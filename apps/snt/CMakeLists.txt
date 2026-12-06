# Shared CLI entry point; command implementations are owned by sibling folders.
set(EXEC_NAME snt)
add_executable(${EXEC_NAME} main.cpp argparser.cpp)

find_package(Python3 COMPONENTS Interpreter REQUIRED)
find_package(CURL REQUIRED)
target_include_directories(${EXEC_NAME} PRIVATE
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/src>)
target_link_libraries(${EXEC_NAME} PRIVATE snt-api)
snt3_target_json(${EXEC_NAME} "${PROJECT_SOURCE_DIR}")
set_target_properties(${EXEC_NAME} PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# Integration tests share executable fixtures across the command modules.
set(SNT_CLI_TEST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/tests")
if(ENABLE_UNIT_TESTS)
  function(add_snt_pytest name filename)
    add_test(NAME ${name}
      COMMAND ${CMAKE_COMMAND} -E env
        "SNT_EXECUTABLE=$<TARGET_FILE:snt>"
        "SERVER_ENABLED=${ENABLE_SNT_SERVER}"
        "DMAP_ENABLED=${ENABLE_SNT_DMAP}"
        "VIEW_ENABLED=${ENABLE_SNT_VIEW}"
        "MCP_ENABLED=${ENABLE_SNT_MCP}"
        "REPORT_ENABLED=${ENABLE_SNT_REPORT}"
        "MAT_ENABLED=${ENABLE_MAT}"
        "${Python3_EXECUTABLE}" -m pytest -q
        "${SNT_CLI_TEST_DIR}/${filename}")
  endfunction()
  add_snt_pytest(cli.commands test_commands.py)
endif()

foreach(command IN ITEMS dip puq update completion hub)
  add_subdirectory(../snt-${command} ${CMAKE_CURRENT_BINARY_DIR}/${command})
endforeach()
snt_configure_completions("${CMAKE_CURRENT_BINARY_DIR}/completion/completions")
if(ENABLE_MAT)
  target_compile_definitions(snt PRIVATE ENABLE_SNT_MAT)
  add_subdirectory(../snt-mat ${CMAKE_CURRENT_BINARY_DIR}/mat)
endif()
if(ENABLE_SNT_REPORT)
  add_subdirectory(../snt-report ${CMAKE_CURRENT_BINARY_DIR}/report)
endif()
if(ENABLE_SNT_MCP)
  target_compile_definitions(snt PRIVATE ENABLE_SNT_MCP)
  add_subdirectory(../snt-mcp ${CMAKE_CURRENT_BINARY_DIR}/mcp)
endif()
if(ENABLE_SNT_SERVER)
  target_compile_definitions(snt PRIVATE ENABLE_SNT_SERVER)
  add_subdirectory(../snt-server ${CMAKE_CURRENT_BINARY_DIR}/server)
endif()
if(ENABLE_SNT_DMAP)
  target_compile_definitions(snt PRIVATE ENABLE_SNT_DMAP)
  add_subdirectory(../snt-dmap ${CMAKE_CURRENT_BINARY_DIR}/dmap)
endif()
if(ENABLE_SNT_VIEW)
  target_compile_definitions(snt PRIVATE ENABLE_SNT_VIEW)
  add_subdirectory(../snt-view ${CMAKE_CURRENT_BINARY_DIR}/view)
endif()

install(TARGETS ${EXEC_NAME}
  EXPORT SNTExecutables
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(EXPORT SNTExecutables
  FILE snt-executables.cmake
  NAMESPACE snt::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/snt)
enable_coverage(${EXEC_NAME})
