include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/snt-json.cmake")

function(snt3_add_dip_hdf5_adapter target source_root code_version)
    if(NOT TARGET HDF5::HDF5)
        message(FATAL_ERROR "snt3_add_dip_hdf5_adapter requires the HDF5::HDF5 target")
    endif()
    if(NOT source_root OR NOT code_version)
        message(FATAL_ERROR "snt3_add_dip_hdf5_adapter requires source_root and code_version")
    endif()

    set(dip_source_root "${source_root}/src/snt/dip")
    file(GLOB_RECURSE hdf5_sources CONFIGURE_DEPENDS
        "${dip_source_root}/hdf5/*.cpp"
    )
    list(APPEND hdf5_sources "${dip_source_root}/analysis/archive_edit.cpp")
    list(APPEND hdf5_sources "${dip_source_root}/pattern/hdf5_reader.cpp")
    list(APPEND hdf5_sources "${dip_source_root}/pattern/checker.cpp")
    list(APPEND hdf5_sources "${dip_source_root}/functions/hdf5.cpp")

    add_library(${target} STATIC ${hdf5_sources})
    target_include_directories(${target}
        PUBLIC
            $<BUILD_INTERFACE:${source_root}/include>
            $<INSTALL_INTERFACE:include>
        PRIVATE
            "${source_root}/src"
    )
    target_compile_definitions(${target}
        PRIVATE
            CODE_VERSION="${code_version}"
            $<$<PLATFORM_ID:Windows>:NOMINMAX>
    )
    target_link_libraries(${target} PUBLIC HDF5::HDF5)
    # Keep the optional provider in static links even when only DIP::load_functions is used.
    if(MSVC)
        if(CMAKE_SIZEOF_VOID_P EQUAL 4)
            target_link_options(${target} INTERFACE "/INCLUDE:_snt_dip_hdf5_function_module")
        else()
            target_link_options(${target} INTERFACE "/INCLUDE:snt_dip_hdf5_function_module")
        endif()
    elseif(APPLE OR (WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4))
        target_link_options(${target} INTERFACE "LINKER:-u,_snt_dip_hdf5_function_module")
    else()
        target_link_options(${target} INTERFACE "LINKER:-u,snt_dip_hdf5_function_module")
    endif()
    snt3_target_json(${target} "${source_root}")
    set_target_properties(${target} PROPERTIES
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
        ARCHIVE_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/lib"
        ARCHIVE_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/lib"
        ARCHIVE_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/lib"
        ARCHIVE_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_BINARY_DIR}/lib"
    )
endfunction()

function(_snt3_hdf5_target_link_items target items_var seen_var)
    if(NOT TARGET "${target}")
        return()
    endif()

    get_target_property(alias "${target}" ALIASED_TARGET)
    if(alias AND NOT alias MATCHES "-NOTFOUND$")
        set(target "${alias}")
    endif()
    if("${target}" IN_LIST ${seen_var})
        return()
    endif()
    set(seen ${${seen_var}})
    list(APPEND seen "${target}")
    set(${seen_var} "${seen}" PARENT_SCOPE)

    set(items ${${items_var}})
    get_target_property(target_type "${target}" TYPE)
    if(NOT target_type STREQUAL "INTERFACE_LIBRARY")
        # Prefer the MSVC import library; IMPORTED_LOCATION points at the DLL.
        foreach(property
                IMPORTED_IMPLIB_RELEASE IMPORTED_IMPLIB
                IMPORTED_LOCATION_RELEASE IMPORTED_LOCATION)
            get_target_property(location "${target}" "${property}")
            if(location AND NOT location MATCHES "-NOTFOUND$")
                if(target_type STREQUAL "STATIC_LIBRARY"
                        OR location MATCHES "\\.a$")
                    list(APPEND items "static_library=${location}")
                elseif(target_type STREQUAL "SHARED_LIBRARY"
                        OR location MATCHES "\\.(so|dylib)(\\..*)?$")
                    list(APPEND items "shared_library=${location}")
                else()
                    list(APPEND items "library=${location}")
                endif()
                break()
            endif()
        endforeach()
    endif()

    get_target_property(dependencies "${target}" INTERFACE_LINK_LIBRARIES)
    if(dependencies)
        foreach(dependency IN LISTS dependencies)
            # CMake commonly wraps link-only dependencies, including HDF5's
            # zlib, libaec, thread, and math libraries, in generator expressions.
            if(dependency MATCHES "^\\$<LINK_ONLY:(.*)>$")
                set(dependency "${CMAKE_MATCH_1}")
            endif()
            if(TARGET "${dependency}")
                _snt3_hdf5_target_link_items(
                    "${dependency}" "${items_var}" "${seen_var}")
                set(items ${${items_var}})
                set(seen ${${seen_var}})
            elseif(dependency MATCHES "^-l(.+)$")
                list(APPEND items "name=${CMAKE_MATCH_1}")
            elseif(dependency MATCHES "^[A-Za-z0-9_+.-]+$")
                list(APPEND items "name=${dependency}")
            endif()
        endforeach()
    endif()

    set(${items_var} "${items}" PARENT_SCOPE)
    set(${seen_var} "${seen}" PARENT_SCOPE)
endfunction()

function(snt3_write_hdf5_link_file output)
    file(WRITE "${output}" "# Generated by SciNumTools3; consumed by scinumtools3-sys.\n")
    foreach(directory IN LISTS HDF5_LIBRARY_DIRS)
        file(APPEND "${output}" "libdir=${directory}\n")
    endforeach()

    set(items "")
    set(seen "")
    if(TARGET HDF5::HDF5)
        _snt3_hdf5_target_link_items(HDF5::HDF5 items seen)
    endif()

    if(NOT items)
        if(HDF5_C_LIBRARY)
            list(APPEND items "library=${HDF5_C_LIBRARY}")
        endif()
        foreach(library IN LISTS HDF5_C_LIBRARIES HDF5_LIBRARIES)
            if(IS_ABSOLUTE "${library}")
                list(APPEND items "library=${library}")
            elseif(TARGET "${library}")
                _snt3_hdf5_target_link_items("${library}" items seen)
            elseif(library MATCHES "^[A-Za-z0-9_+.-]+$")
                list(APPEND items "name=${library}")
            endif()
        endforeach()
    endif()

    list(REMOVE_DUPLICATES items)
    foreach(item IN LISTS items)
        file(APPEND "${output}" "${item}\n")
    endforeach()
endfunction()
