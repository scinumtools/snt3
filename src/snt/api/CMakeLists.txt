# build library
file(GLOB SOURCE_FILES "./*.cpp" "./**/*.cpp")
if(NOT ENABLE_MAT)
  list(FILTER SOURCE_FILES EXCLUDE REGEX "/mat_(eval|json)\\.cpp$")
endif()
set(EXEC_NAME snt-api)

add_library(${EXEC_NAME} STATIC ${SOURCE_FILES})
target_link_libraries(${EXEC_NAME} PUBLIC snt-puq snt-dip-hdf5)
if(ENABLE_MAT)
  target_link_libraries(${EXEC_NAME} PUBLIC snt-mat)
endif()

target_include_directories(${EXEC_NAME}
  PUBLIC	
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
  PRIVATE
    ${PROJECT_SOURCE_DIR}/src
)

set_target_properties(${EXEC_NAME} PROPERTIES
  ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
)

# install libraries and executables
install(
    TARGETS ${EXEC_NAME}
    EXPORT TargetsSNT
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# install header files 
install(
    DIRECTORY ${PROJECT_SOURCE_DIR}/include/snt/api/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/snt/api
    FILES_MATCHING PATTERN "*.h"
)


enable_coverage(${EXEC_NAME})
