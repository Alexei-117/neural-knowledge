option(NK_WARNINGS_AS_ERRORS "Treat warnings as errors on our targets" OFF)
option(NK_ENABLE_LTO         "Enable IPO/LTO on Release builds"        ON)

if(NK_ENABLE_LTO)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT _ipo_ok OUTPUT _ipo_msg)
    if(_ipo_ok)
        message(STATUS "neural-knowledge: IPO/LTO supported, enabling for Release")
    else()
        message(STATUS "neural-knowledge: IPO/LTO not supported: ${_ipo_msg}")
        set(NK_ENABLE_LTO OFF)
    endif()
endif()

function(nk_apply_options target)
    if(NK_ENABLE_LTO)
        set_property(TARGET ${target} PROPERTY
            INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
    endif()
    if(MSVC)
        target_compile_definitions(${target} PRIVATE
            NOMINMAX
            WIN32_LEAN_AND_MEAN
            _CRT_SECURE_NO_WARNINGS
        )
    endif()
endfunction()
