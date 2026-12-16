set(commit "unknown")
set(modified "unknown")

if(GIT_EXECUTABLE AND EXISTS "${SOURCE_DIR}/.git")
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --verify HEAD
        WORKING_DIRECTORY "${SOURCE_DIR}"
        RESULT_VARIABLE result OUTPUT_VARIABLE revision
        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(result EQUAL 0)
        set(commit "${revision}")
        execute_process(COMMAND "${GIT_EXECUTABLE}" status --porcelain=v1
            --untracked-files=normal --ignore-submodules=none
            WORKING_DIRECTORY "${SOURCE_DIR}"
            RESULT_VARIABLE result OUTPUT_VARIABLE changes ERROR_QUIET)
        if(result EQUAL 0)
            if(changes STREQUAL "")
                set(modified "false")
            else()
                set(modified "true")
            endif()
        endif()
    endif()
endif()

file(READ "${SETTINGS_FILE}" settings)
string(APPEND settings "\n[Source]\ncommit = ${commit}\nmodified = ${modified}\n")
# Escape arbitrary compiler options as a C++ string literal.
string(REPLACE "\\" "\\\\" settings "${settings}")
string(REPLACE "\"" "\\\"" settings "${settings}")
string(REPLACE "\r" "\\r" settings "${settings}")
string(REPLACE "\n" "\\n" settings "${settings}")
string(REPLACE "\t" "\\t" settings "${settings}")
set(content "#include \"utility/process.h\"\n\nstd::string_view utility::process::build_info() noexcept\n{\n    return \"${settings}\";\n}\n")
# file(CONFIGURE) updates the output timestamp only on a content change.
file(CONFIGURE OUTPUT "${OUTPUT_FILE}" CONTENT "${content}" @ONLY)
