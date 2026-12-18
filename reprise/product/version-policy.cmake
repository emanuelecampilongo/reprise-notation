# SPDX-License-Identifier: GPL-3.0-only

# Product numbering is independent of MuseScore, API versions and profile names.
set(REPRISE_PRODUCT_SERIES "1.3")
set(REPRISE_PRODUCT_FIRST_VERSION "${REPRISE_PRODUCT_SERIES}.0")

function(reprise_validate_product_version version out_patch)
    if (NOT "${version}" MATCHES "^((0|[1-9][0-9]*)\\.(0|[1-9][0-9]*))\\.(0|[1-9][0-9]*)$")
        message(FATAL_ERROR "Invalid Reprise product version: '${version}' (expected MAJOR.MINOR.PATCH)")
    endif()
    if (NOT CMAKE_MATCH_1 STREQUAL REPRISE_PRODUCT_SERIES)
        message(FATAL_ERROR "Reprise product version '${version}' is outside series ${REPRISE_PRODUCT_SERIES}")
    endif()
    if (CMAKE_MATCH_4 GREATER 65535)
        message(FATAL_ERROR "Reprise product patch must fit a future MSIX version field (0-65535)")
    endif()
    set("${out_patch}" "${CMAKE_MATCH_4}" PARENT_SCOPE)
endfunction()
