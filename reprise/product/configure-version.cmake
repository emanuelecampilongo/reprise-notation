# SPDX-License-Identifier: GPL-3.0-only

include("${CMAKE_CURRENT_LIST_DIR}/version-policy.cmake")
set(REPRISE_PRODUCT_VERSION "${REPRISE_PRODUCT_FIRST_VERSION}" CACHE STRING
    "Reprise product version for this build; never changes the MuseScore engine version")
reprise_validate_product_version("${REPRISE_PRODUCT_VERSION}" _reprise_patch)
configure_file("${CMAKE_CURRENT_LIST_DIR}/reprise_product_version.h.in"
    "${PROJECT_BINARY_DIR}/reprise-product/reprise_product_version.h" @ONLY)

# Private, target-scoped build metadata. No global compile definitions.
add_library(reprise_product_metadata INTERFACE)
target_include_directories(reprise_product_metadata INTERFACE
    "$<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/reprise-product>")
