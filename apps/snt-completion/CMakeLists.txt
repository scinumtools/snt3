target_sources(snt PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp")

set(SNT_HOST_EXECUTABLE "" CACHE FILEPATH "Host snt executable for build-time completion generation")
set(_snt_completion_default ON)
if(CMAKE_CROSSCOMPILING AND NOT SNT_HOST_EXECUTABLE AND NOT CMAKE_CROSSCOMPILING_EMULATOR)
  set(_snt_completion_default OFF)
endif()
option(SNT_GENERATE_COMPLETIONS "Generate and install Bash and Zsh completions" ${_snt_completion_default})

# POST_BUILD commands must be attached in the directory that creates snt.
function(snt_configure_completions output_directory)
  if(NOT SNT_GENERATE_COMPLETIONS)
    return()
  endif()
  set(_snt_completion_executable "$<TARGET_FILE:${EXEC_NAME}>")
  set(_snt_completion_runner "")
  if(SNT_HOST_EXECUTABLE)
    if(NOT EXISTS "${SNT_HOST_EXECUTABLE}" OR IS_DIRECTORY "${SNT_HOST_EXECUTABLE}")
      message(FATAL_ERROR "SNT_HOST_EXECUTABLE must name an existing host snt executable")
    endif()
    set(_snt_completion_executable "${SNT_HOST_EXECUTABLE}")
  elseif(CMAKE_CROSSCOMPILING)
    if(NOT CMAKE_CROSSCOMPILING_EMULATOR)
      message(FATAL_ERROR "Cross-built completions require SNT_HOST_EXECUTABLE or CMAKE_CROSSCOMPILING_EMULATOR; otherwise set SNT_GENERATE_COMPLETIONS=OFF")
    endif()
    set(_snt_completion_runner "${CMAKE_CROSSCOMPILING_EMULATOR}")
  endif()
  # Generate shell completions from the CLI's own completion metadata.
  set(SNT_COMPLETION_DIR "${output_directory}")
  add_custom_command(TARGET ${EXEC_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${SNT_COMPLETION_DIR}"
    COMMAND ${CMAKE_COMMAND}
      "-DSNT_EXECUTABLE=${_snt_completion_executable}"
      "-DSNT_RUNNER=${_snt_completion_runner}"
      "-DOUTPUT_FILE=${SNT_COMPLETION_DIR}/snt"
      "-DSHELL=bash"
      -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/write_completion.cmake"
    COMMAND ${CMAKE_COMMAND}
      "-DSNT_EXECUTABLE=${_snt_completion_executable}"
      "-DSNT_RUNNER=${_snt_completion_runner}"
      "-DOUTPUT_FILE=${SNT_COMPLETION_DIR}/_snt"
      "-DSHELL=zsh"
      -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/write_completion.cmake"
    VERBATIM)
  install(FILES "${SNT_COMPLETION_DIR}/snt"
          DESTINATION ${CMAKE_INSTALL_DATADIR}/bash-completion/completions)
  install(FILES "${SNT_COMPLETION_DIR}/_snt"
          DESTINATION ${CMAKE_INSTALL_DATADIR}/zsh/site-functions)

endfunction()
