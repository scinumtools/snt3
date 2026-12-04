# build library
if(ENABLE_SNT_REPORT)
  find_path(SNT_BRIEFPP_INCLUDE_DIR briefpp/report.hpp
    HINTS "${PROJECT_SOURCE_DIR}/external/briefpp/include"
    DOC "Directory containing briefpp/report.hpp")
  if(NOT SNT_BRIEFPP_INCLUDE_DIR)
    message(FATAL_ERROR
      "DIP reports require Brief++. Initialize external/briefpp or set SNT_BRIEFPP_INCLUDE_DIR.")
  endif()
endif()
file(GLOB SOURCE_FILES CONFIGURE_DEPENDS "./*.cpp" "./**/*.cpp")
list(FILTER SOURCE_FILES EXCLUDE REGEX "/hdf5/.*\\.cpp$")
list(FILTER SOURCE_FILES EXCLUDE REGEX "/analysis/archive_edit\\.cpp$")
include("${PROJECT_SOURCE_DIR}/cmake/snt-dip-hdf5.cmake")
if(NOT ENABLE_MAT)
  list(FILTER SOURCE_FILES EXCLUDE REGEX "/functions/mat\\.cpp$")
endif()
if(ENABLE_SNT_REPORT)
  list(FILTER SOURCE_FILES EXCLUDE REGEX "/report/disabled\\.cpp$")
else()
  list(FILTER SOURCE_FILES EXCLUDE REGEX "/report/(compiler|docs|model|renderer|report)\\.cpp$")
endif()
set(BASE_EXEC_NAME snt-dip-base)
set(EXEC_NAME snt-dip)

add_library(${BASE_EXEC_NAME} STATIC ${SOURCE_FILES})
snt3_add_dip_hdf5_adapter(${EXEC_NAME} "${PROJECT_SOURCE_DIR}" "${CODE_VERSION}")
target_include_directories(${EXEC_NAME} PRIVATE
  $<$<BOOL:${ENABLE_SNT_REPORT}>:${SNT_BRIEFPP_INCLUDE_DIR}>
)
target_link_libraries(${BASE_EXEC_NAME} PUBLIC snt-puq snt-core)
# The HDF5 adapter is static, so HDF5 must propagate to every final binary
# that consumes it, including the Python extension built for wheels.
target_link_libraries(${EXEC_NAME} PUBLIC ${BASE_EXEC_NAME})
if(ENABLE_MAT)
  target_link_libraries(${BASE_EXEC_NAME} PUBLIC snt-mat)
  target_compile_definitions(${BASE_EXEC_NAME} PRIVATE SNT_DIP_ENABLE_MAT)
  target_compile_definitions(${EXEC_NAME} PRIVATE SNT_DIP_ENABLE_MAT)
endif()
if(ENABLE_SNT_REPORT)
  target_compile_definitions(${BASE_EXEC_NAME} PUBLIC SNT_ENABLE_REPORT)
endif()

target_include_directories(${BASE_EXEC_NAME}
  PUBLIC
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
  PRIVATE
    ${PROJECT_SOURCE_DIR}/src
    $<$<BOOL:${ENABLE_SNT_REPORT}>:${SNT_BRIEFPP_INCLUDE_DIR}>
)

foreach(target ${BASE_EXEC_NAME} ${EXEC_NAME})
  set_target_properties(${target} PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
  )
  enable_coverage(${target})
endforeach()

# install libraries and executables
install(
    TARGETS ${BASE_EXEC_NAME} ${EXEC_NAME}
    EXPORT TargetsSNT
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# install header files 
install(
    DIRECTORY ${PROJECT_SOURCE_DIR}/include/snt/dip/
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/snt/dip
    FILES_MATCHING PATTERN "*.h"
)
