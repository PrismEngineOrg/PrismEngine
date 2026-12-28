set(_PRISM_EMBED_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/embed_pac_script.cmake")

function(prism_embed_pac)
    cmake_parse_arguments(ARG "" "INPUT;OUTPUT;SYMBOL" "" ${ARGN})
    if(NOT ARG_INPUT OR NOT ARG_OUTPUT OR NOT ARG_SYMBOL)
        message(FATAL_ERROR "prism_embed_pac requires INPUT, OUTPUT, and SYMBOL")
    endif()

    add_custom_command(
        OUTPUT "${ARG_OUTPUT}"
        COMMAND ${CMAKE_COMMAND}
            -DINPUT=${ARG_INPUT}
            -DOUTPUT=${ARG_OUTPUT}
            -DSYMBOL=${ARG_SYMBOL}
            -P "${_PRISM_EMBED_SCRIPT}"
        DEPENDS "${ARG_INPUT}" "${_PRISM_EMBED_SCRIPT}"
        COMMENT "Embedding ${ARG_INPUT} into ${ARG_OUTPUT}"
        VERBATIM
    )
endfunction()
