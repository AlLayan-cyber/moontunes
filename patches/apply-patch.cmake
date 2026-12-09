# Applies PATCH_FILE to the current directory (a fetched dependency's source tree) once:
# skipped when it is already applied, so re-configuring a build directory works.
execute_process (COMMAND git apply --reverse --check "${PATCH_FILE}"
                 RESULT_VARIABLE alreadyApplied OUTPUT_QUIET ERROR_QUIET)
if (NOT alreadyApplied EQUAL 0)
    execute_process (COMMAND git apply --whitespace=nowarn "${PATCH_FILE}" RESULT_VARIABLE result)
    if (NOT result EQUAL 0)
        message (FATAL_ERROR "Could not apply ${PATCH_FILE}")
    endif()
    message (STATUS "Applied ${PATCH_FILE}")
endif()
