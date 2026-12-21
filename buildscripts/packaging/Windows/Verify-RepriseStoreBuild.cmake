# SPDX-License-Identifier: GPL-3.0-only
cmake_minimum_required(VERSION 3.28)

if(NOT DEFINED REPRISE_APP_BUILD_DIR OR REPRISE_APP_BUILD_DIR STREQUAL "")
    message(FATAL_ERROR "Pass -DREPRISE_APP_BUILD_DIR:PATH=<app build directory>.")
endif()

set(_cache "${REPRISE_APP_BUILD_DIR}/CMakeCache.txt")
if(NOT EXISTS "${_cache}" OR IS_DIRECTORY "${_cache}")
    message(FATAL_ERROR "The app CMake cache is missing: ${_cache}")
endif()

function(_require_cache_entry _key _expected)
    # Check the literal type and value, not aliases, comments or normalized booleans.
    file(STRINGS "${_cache}" _entries REGEX "^${_key}(:[^=]*)?=")
    list(LENGTH _entries _count)
    if(NOT _count EQUAL 1 OR NOT "${_entries}" STREQUAL "${_expected}")
        message(FATAL_ERROR
            "Store preparation requires exactly ${_expected} in ${_cache}. "
            "Configure the app with -D${_expected} and rebuild.")
    endif()
endfunction()

_require_cache_entry(MUSE_APP_BUILD_MODE "MUSE_APP_BUILD_MODE:STRING=release")
_require_cache_entry(REPRISE_WINDOWS_STORE "REPRISE_WINDOWS_STORE:BOOL=ON")
message(STATUS "Reprise Store build mode verified: release, REPRISE_WINDOWS_STORE=ON")
