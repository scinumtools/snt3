include_guard(GLOBAL)

option(SNT_USE_SYSTEM_NLOHMANN_JSON "Use an installed nlohmann_json package instead of the bundled header" OFF)
if(SNT_USE_SYSTEM_NLOHMANN_JSON)
    find_package(nlohmann_json CONFIG REQUIRED)
endif()

function(snt3_target_json target source_root)
    if(SNT_USE_SYSTEM_NLOHMANN_JSON)
        # JSON is a private header dependency, not an installed API requirement.
        target_link_libraries(${target} PRIVATE "$<BUILD_INTERFACE:nlohmann_json::nlohmann_json>")
    else()
        target_include_directories(${target} PRIVATE "${source_root}/external")
    endif()
endfunction()
