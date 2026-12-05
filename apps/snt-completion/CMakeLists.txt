target_sources(snt PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp")

# POST_BUILD commands must be attached in the directory that creates snt.
function(snt_configure_completions output_directory)
  # Generate shell completions from the CLI's own completion metadata.
  set(SNT_COMPLETION_DIR "${output_directory}")
  add_custom_command(TARGET ${EXEC_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${SNT_COMPLETION_DIR}"
    COMMAND ${CMAKE_COMMAND}
      "-DSNT_EXECUTABLE=$<TARGET_FILE:${EXEC_NAME}>"
      "-DOUTPUT_FILE=${SNT_COMPLETION_DIR}/snt"
      "-DSHELL=bash"
      -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/write_completion.cmake"
    COMMAND ${CMAKE_COMMAND}
      "-DSNT_EXECUTABLE=$<TARGET_FILE:${EXEC_NAME}>"
      "-DOUTPUT_FILE=${SNT_COMPLETION_DIR}/_snt"
      "-DSHELL=zsh"
      -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/write_completion.cmake"
    VERBATIM)
  install(FILES "${SNT_COMPLETION_DIR}/snt"
          DESTINATION ${CMAKE_INSTALL_DATADIR}/bash-completion/completions)
  install(FILES "${SNT_COMPLETION_DIR}/_snt"
          DESTINATION ${CMAKE_INSTALL_DATADIR}/zsh/site-functions)

endfunction()
