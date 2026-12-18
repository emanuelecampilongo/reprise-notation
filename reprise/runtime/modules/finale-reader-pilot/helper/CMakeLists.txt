cmake_minimum_required(VERSION 3.24)
project(RepriseFinaleReaderPilot LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Only pinned offline source trees. No prebuilt parser is accepted.
set(REPRISE_MUSXDOM_SOURCE "" CACHE PATH "Clean musxdom checkout at the pinned revision")
set(REPRISE_PUGIXML_SOURCE "" CACHE PATH "Exact unpacked pugixml 1.15 source directory")
set(REPRISE_ZLIB_SOURCE "" CACHE PATH "Exact unpacked zlib 1.3.1 source directory")
find_package(Git REQUIRED)
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${REPRISE_MUSXDOM_SOURCE}" rev-parse HEAD
    OUTPUT_VARIABLE revision OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE revision_error)
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${REPRISE_MUSXDOM_SOURCE}" status --porcelain --untracked-files=no
    OUTPUT_VARIABLE musx_diff OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE musx_diff_error)
if(revision_error OR musx_diff_error OR musx_diff OR NOT revision STREQUAL "dcc858ddc61a4600a762798d18344d057c872868")
    message(FATAL_ERROR "Require clean pinned musxdom source dcc858ddc61a4600a762798d18344d057c872868")
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/PinnedSources.cmake")
set(musx_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(MUSX_USE_PUGIXML ON CACHE BOOL "" FORCE)
set(MUSX_USE_TINYXML2 OFF CACHE BOOL "" FORCE)
set(MUSX_USE_RAPIDXML OFF CACHE BOOL "" FORCE)
set(MUSX_USE_QTXML OFF CACHE BOOL "" FORCE)
set(MUSX_DISPLAY_NODE_NAMES OFF CACHE BOOL "" FORCE)
set(MUSX_THROW_ON_UNKNOWN_XML OFF CACHE BOOL "" FORCE)
set(MUSX_THROW_ON_INTEGRITY_CHECK_FAIL OFF CACHE BOOL "" FORCE)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
    add_compile_options(/Brepro /utf-8 /bigobj)
    add_link_options(/Brepro /INCREMENTAL:NO)
    add_compile_definitions(NOMINMAX _CRT_SECURE_NO_WARNINGS)
endif()

add_subdirectory("${REPRISE_MUSXDOM_SOURCE}" "${CMAKE_BINARY_DIR}/musx" EXCLUDE_FROM_ALL)
add_library(pugixml_pilot STATIC "${REPRISE_PUGIXML_SOURCE}/src/pugixml.cpp")
target_include_directories(pugixml_pilot PUBLIC "${REPRISE_PUGIXML_SOURCE}/src")
target_link_libraries(musx PRIVATE pugixml_pilot)

# zlib upstream CMake may rename zconf.h. Only allow that in a build-owned copy.
set(zlib_copy "${CMAKE_BINARY_DIR}/verified-zlib")
file(MAKE_DIRECTORY "${zlib_copy}")
file(COPY "${REPRISE_ZLIB_SOURCE}/" DESTINATION "${zlib_copy}" PATTERN ".git" EXCLUDE)
set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory("${zlib_copy}" "${CMAKE_BINARY_DIR}/zlib-build" EXCLUDE_FROM_ALL)

add_executable(reprise-finale-reader musx-stdio.cpp boundedzip.h score_encoder.h)
target_link_libraries(reprise-finale-reader PRIVATE musx pugixml_pilot zlibstatic)
target_include_directories(reprise-finale-reader PRIVATE "${zlib_copy}" "${CMAKE_BINARY_DIR}/zlib-build")
