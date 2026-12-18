option(MUE_INSTALL_REPRISE_PLUGIN_INFO "Install the nonprivileged Reprise Plugin Info form" OFF)
if(MUE_INSTALL_REPRISE_PLUGIN_INFO)
    install(FILES "${CMAKE_CURRENT_LIST_DIR}/manifest.json" "${CMAKE_CURRENT_LIST_DIR}/About.qml"
        "${CMAKE_CURRENT_LIST_DIR}/../finale-shortcuts/finale27-1.2.86.json"
        "${CMAKE_CURRENT_LIST_DIR}/normal-mode.js"
        "${CMAKE_CURRENT_LIST_DIR}/normal-mode.png"
        DESTINATION "${MUSE_APP_INSTALL_RESOURCES_LOCATION}/extensions/product-info")
endif()
