target_sources(snt PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp")

if(ENABLE_UNIT_TESTS)
  add_snt_pytest(cli.report test_report.py)
endif()
