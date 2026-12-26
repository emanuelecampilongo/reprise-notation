option(MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW "Install an isolated, consolidated review extension" OFF)
option(MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW "Allow an installed shortcut profile in consolidated review builds" OFF)
option(MUE_INSTALL_REPRISE_HELD_MIDI_REVIEW "Allow opt-in held MIDI entry in a Windows review bundle" OFF)
set(REPRISE_REVIEW_BUNDLE_DIR "" CACHE PATH "Exact locally staged consolidated review bundle")

muse_create_module(reprise_bridge)
if (MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW)
    if (MUE_INSTALL_REPRISE_PLUGIN_INFO OR MUE_INSTALL_REPRISE_SMART_SLUR_PILOT OR MUE_INSTALL_REPRISE_METATOOLS_PILOT
        OR MUE_INSTALL_REPRISE_CLEF_PILOT OR MUE_INSTALL_REPRISE_METER_PILOT OR MUE_INSTALL_REPRISE_KEY_PILOT
        OR MUE_INSTALL_REPRISE_VOLTA_PILOT OR MUE_INSTALL_REPRISE_SPEED_ENTRY_PILOT)
        message(FATAL_ERROR "The consolidated review bundle cannot coexist with individual Reprise pilot bundles")
    endif()
    if (NOT EXISTS "${REPRISE_REVIEW_BUNDLE_DIR}/manifest.json"
        OR NOT EXISTS "${REPRISE_REVIEW_BUNDLE_DIR}/product-info/ProductPreferences.qml"
        OR NOT EXISTS "${REPRISE_REVIEW_BUNDLE_DIR}/product-info/normal-mode.png")
        message(FATAL_ERROR "Stage the consolidated review bundle before building it")
    endif()
    file(READ "${REPRISE_REVIEW_BUNDLE_DIR}/manifest.json" _reprise_review_manifest)
    if(_reprise_review_manifest MATCHES [["reprise\.reader\.v1"]]
        AND NOT MUE_INSTALL_TRUSTED_FORMAT_READER_PILOT)
        message(FATAL_ERROR "The staged reader contribution requires an explicitly built trusted reader")
    endif()
    file(READ "${MUSE_FRAMEWORK_SRC_PATH}/global/api/iapiengine.h" _reprise_framework_api)
    if (NOT _reprise_framework_api MATCHES "io::path_t entryPath")
        message(FATAL_ERROR "The consolidated bundle needs the explicit framework entry provenance patch")
    endif()
    target_compile_definitions(reprise_bridge PRIVATE MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW)
    install(DIRECTORY "${REPRISE_REVIEW_BUNDLE_DIR}/"
        DESTINATION "${MUSE_APP_INSTALL_RESOURCES_LOCATION}/extensions/reprise-product")
endif()
if (MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW)
    if (NOT MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW OR NOT EXISTS "${MUSE_FRAMEWORK_SRC_PATH}/shortcuts_v2/iexternalshortcutpresets.h")
        message(FATAL_ERROR "Shortcut profile review needs the consolidated extension and the external shortcut provider framework patch")
    endif()
    target_compile_definitions(reprise_bridge PRIVATE MUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW)
    target_sources(reprise_bridge PRIVATE installedshortcutprofiles.h namedpresetnativeoverlay.h)
    target_link_libraries(reprise_bridge PRIVATE muse::shortcuts)
endif()
if (MUE_INSTALL_REPRISE_HELD_MIDI_REVIEW)
    if (NOT OS_IS_WIN OR NOT MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW OR NOT EXISTS "${MUSE_FRAMEWORK_SRC_PATH}/midi/midiportheldsnapshot.h")
        message(FATAL_ERROR "Held MIDI review needs Windows, the consolidated bundle and the native held-MIDI source patch")
    endif()
    target_compile_definitions(reprise_bridge PRIVATE MUE_INSTALL_REPRISE_HELD_MIDI_REVIEW)
    target_link_libraries(reprise_bridge PRIVATE muse::midi muse::midiremote)
endif()
set_target_properties(reprise_bridge PROPERTIES AUTORCC ON)
target_sources(reprise_bridge PRIVATE
    scopedbundlesettings.cpp
    scopedbundlesettings.h
    namedpresetprovider.cpp
    namedpresetprovider.h
    namedpresetoverrides.h
    scopededitoroffer.cpp
    scopededitoroffer.h
    scopedinputarticulation.h
    boundedkeyedit.cpp
    boundedkeyedit.h
    boundedmeteredit.cpp
    boundedmeteredit.h
    repeatnavigation.cpp
    repeatnavigation.h
    repeatendingedits.cpp
    repeatendingedits.h
    durationreflow.cpp
    staffnotationedits.cpp
    staffnotationedits.h
    stockpaletteicons.cpp
    stockpaletteicons.h
    notationpluginhost.qrc
    onsetaudition.cpp
    onsetaudition.h
    passagecopyeditor.cpp
    passagecopyeditor.h
    boundedstaffcopy.cpp
    boundedstaffcopy.h
    chordmarkings.cpp
    chordmarkings.h
    anchoredmark.cpp
    anchoredmark.h
    bundledformatreader.cpp
    bundledformatreader.h
    notationanchors.cpp
    notationanchors.h
    pointertoolrouter.cpp
    pointertoolrouter.h
    reprisebridgemodule.cpp
    reprisebridgemodule.h
    scriptedpointertool.cpp
    scriptedpointertool.h
    hovercursorartwork.h
    scopedkeyboardplatform.cpp
    scopedkeyboardplatform.h
    rhythmicentry.cpp
    rhythmicentry.h
    rhythmicinputscope.cpp
    rhythmicinputscope.h
    scopedrhythmicrequest.h
    scopedheldmidiadmission.h
    trustedformatreader.cpp
    trustedformatreader.h
)
set_source_files_properties(scopedkeyboardplatform.cpp PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
if (WIN32)
    target_sources(reprise_bridge PRIVATE
        ${PROJECT_SOURCE_DIR}/reprise/product/windowsdesktopshortcut.cpp
        ${PROJECT_SOURCE_DIR}/reprise/product/windowsdesktopshortcut.h
    )
    set_source_files_properties(${PROJECT_SOURCE_DIR}/reprise/product/windowsdesktopshortcut.cpp
        PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
    target_include_directories(reprise_bridge PRIVATE ${PROJECT_SOURCE_DIR}/reprise/product)
    target_link_libraries(reprise_bridge PRIVATE user32 ole32 shell32 uuid)
endif()
target_include_directories(reprise_bridge PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(reprise_bridge PRIVATE Qt::Quick engraving notationscene_qml)
if (MUE_BUILD_PALETTE_MODULE)
    target_compile_definitions(reprise_bridge PRIVATE REPRISE_HAVE_STOCK_PALETTE)
    target_include_directories(reprise_bridge PRIVATE "${PROJECT_SOURCE_DIR}/src/palette")
    target_link_libraries(reprise_bridge PRIVATE palette)
endif()

include(TrustedReaderPilot.cmake)
reprise_install_trusted_reader_pilot(reprise_bridge)

if (MUE_INSTALL_REPRISE_SMART_SLUR_PILOT)
    target_compile_definitions(reprise_bridge PRIVATE MUE_INSTALL_REPRISE_SMART_SLUR_PILOT)
    install(FILES
        ../runtime/modules/smart-slur/manifest.json
        ../runtime/modules/smart-slur/toolbar.js
        ../runtime/modules/smart-slur/Catalog.qml
        ../runtime/modules/smart-slur/InlineCatalog.qml
        ../runtime/modules/smart-slur/ShapePreview.qml
        ../runtime/modules/smart-slur/catalog.js
        ../runtime/modules/smart-slur/exit.js
        ../runtime/modules/smart-slur/gesture.js
        DESTINATION "${MUSE_APP_INSTALL_RESOURCES_LOCATION}/extensions/smart-slur"
    )
endif()

if (MUE_INSTALL_REPRISE_METATOOLS_PILOT AND MUE_INSTALL_REPRISE_SPEED_ENTRY_PILOT)
    install(FILES ../runtime/modules/product-info/ProductPreferences.qml
        DESTINATION "${MUSE_APP_INSTALL_RESOURCES_LOCATION}/extensions/metatools")
endif()

if (MUE_INSTALL_REPRISE_METATOOLS_PILOT)
    target_compile_definitions(reprise_bridge PRIVATE MUE_INSTALL_REPRISE_METATOOLS_PILOT)
    install(FILES
        ../runtime/modules/metatools/manifest.json
        ../runtime/modules/metatools/actions.js
        ../runtime/modules/metatools/articulations.js
        ../runtime/modules/metatools/expressions.js
        ../runtime/modules/metatools/gesture.js
        ../runtime/modules/metatools/play-from-point.js
        ../runtime/modules/metatools/scrub-audition.js
        ../runtime/modules/metatools/policy.js
        ../runtime/modules/metatools/strings.js
        ../runtime/modules/metatools/Assignments.qml
        ../runtime/modules/metatools/ExpressionsPicker.qml
        ../runtime/modules/metatools/ArticulationsPicker.qml
        ../runtime/modules/metatools/Audition.qml
        ../runtime/modules/metatools/PreferencesSection.qml
        DESTINATION "${MUSE_APP_INSTALL_RESOURCES_LOCATION}/extensions/metatools"
    )
endif()

if (MUE_INSTALL_REPRISE_KEY_PILOT)
    target_compile_definitions(reprise_bridge PRIVATE MUE_INSTALL_REPRISE_KEY_PILOT)
    install(FILES
        ../runtime/modules/key-picker/manifest.json
        ../runtime/modules/key-picker/arm.js
        ../runtime/modules/key-picker/measure-gesture.js
        ../runtime/modules/key-picker/choose.js
        ../runtime/modules/key-picker/selection-unavailable.js
        ../runtime/modules/key-picker/Picker.qml
        DESTINATION "${MUSE_APP_INSTALL_RESOURCES_LOCATION}/extensions/key-picker"
    )
endif()

if (MUE_INSTALL_REPRISE_VOLTA_PILOT)
    target_compile_definitions(reprise_bridge PRIVATE MUE_INSTALL_REPRISE_VOLTA_PILOT)
    install(FILES
        ../runtime/modules/volta-picker/manifest.json
        ../runtime/modules/volta-picker/choose.js
        ../runtime/modules/volta-picker/Picker.qml
        DESTINATION "${MUSE_APP_INSTALL_RESOURCES_LOCATION}/extensions/volta-picker"
    )
endif()

if (MUE_INSTALL_REPRISE_METER_PILOT)
    target_compile_definitions(reprise_bridge PRIVATE MUE_INSTALL_REPRISE_METER_PILOT)
    install(FILES
        ../runtime/modules/meter-picker/manifest.json
        ../runtime/modules/meter-picker/arm.js
        ../runtime/modules/meter-picker/measure-gesture.js
        ../runtime/modules/meter-picker/choose.js
        ../runtime/modules/meter-picker/Picker.qml
        DESTINATION "${MUSE_APP_INSTALL_RESOURCES_LOCATION}/extensions/meter-picker"
    )
endif()
if (MUE_INSTALL_REPRISE_CLEF_PILOT)
    target_compile_definitions(reprise_bridge PRIVATE MUE_INSTALL_REPRISE_CLEF_PILOT)
    install(FILES
        ../runtime/modules/clef-picker/manifest.json
        ../runtime/modules/clef-picker/arm.js
        ../runtime/modules/clef-picker/measure-gesture.js
        ../runtime/modules/clef-picker/choose.js
        ../runtime/modules/clef-picker/Picker.qml
        ../runtime/modules/clef-picker/NativeCellProperties.qml
        DESTINATION "${MUSE_APP_INSTALL_RESOURCES_LOCATION}/extensions/clef-picker"
    )
endif()

if (MUE_INSTALL_REPRISE_SPEED_ENTRY_PILOT)
    target_compile_definitions(reprise_bridge PRIVATE MUE_INSTALL_REPRISE_SPEED_ENTRY_PILOT)
    install(FILES
        ../runtime/modules/speed-entry/manifest.json
        ../runtime/modules/speed-entry/toggle.js
        ../runtime/modules/speed-entry/keyboard.js
        ../runtime/modules/speed-entry/computer-keyboard.js
        ../runtime/modules/speed-entry/measure-navigation.js
        ../runtime/modules/speed-entry/computer-keyboard-toggle.js
        ../runtime/modules/speed-entry/ToolbarPreferences.qml
        ../runtime/modules/speed-entry/InsertRhythm.qml
        ../runtime/modules/speed-entry/toolbar-preferences.js
        ../runtime/modules/speed-entry/alphakey-policy.js
        ../runtime/modules/speed-entry/transient-entry-policy.js
        DESTINATION "${MUSE_APP_INSTALL_RESOURCES_LOCATION}/extensions/speed-entry"
    )
endif()
if (MUSE_ENABLE_UNIT_TESTS)
    set(MODULE_TEST reprise_bridge_tests)
    set(MODULE_TEST_SRC
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/anchoredmark_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/rhythmicentry_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/pendinggraceentry_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/scopedrhythmicrequest_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/scopedbundlesettings_tests.cpp
        ${MUSE_FRAMEWORK_PATH}/framework/stubs/shortcuts_v2/shortcutsregisterstub.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/namedpresetprovider_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/notationanchors_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/staffnotationedits_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/onsetaudition_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/boundedmeteredit_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/pointertoolrouter_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/smartslurscript_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/trustedformatreader_tests.cpp
        ${PROJECT_SOURCE_DIR}/src/engraving/tests/environment.cpp
        ${PROJECT_SOURCE_DIR}/src/engraving/tests/utils/scorerw.cpp
    )
    set(MODULE_TEST_DEF engraving_tests_DATA_ROOT="${PROJECT_SOURCE_DIR}/src/engraving/tests")
    set(MODULE_TEST_DATA_ROOT ${PROJECT_SOURCE_DIR}/reprise/runtime/modules/smart-slur)
    # These regression tests load the installed-style editors, including the
    # native MuseScore controls, rather than substitutes for the QML types.
    find_package(Qt6 REQUIRED COMPONENTS Test)
    set(MODULE_TEST_LINK Qt::Quick Qt6::Test reprise_bridge engraving notation project
        muse_ui_qml muse_uicomponents_qml muse_graphicaleffects_qml muse_shortcuts_qml)
    include(SetupGTest)
    if (WIN32)
        target_sources(reprise_bridge_tests PRIVATE
            ${PROJECT_SOURCE_DIR}/reprise/tests/windowsdesktopshortcut_tests.cpp
        )
        target_include_directories(reprise_bridge_tests PRIVATE ${PROJECT_SOURCE_DIR}/reprise/product)
    endif()
    add_executable(reprise_trusted_reader_fake EXCLUDE_FROM_ALL ../tests/trustedformatreader_fake.cpp)
    add_dependencies(reprise_bridge_tests reprise_trusted_reader_fake)
    target_compile_definitions(reprise_bridge_tests PRIVATE "REPRISE_TEST_READER_HELPER=\"$<TARGET_FILE:reprise_trusted_reader_fake>\"")
    target_include_directories(reprise_bridge_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/notation ${PROJECT_SOURCE_DIR}/src/engraving/tests)
endif()

if (MUE_INSTALL_REPRISE_KEY_PILOT OR MUE_INSTALL_REPRISE_METER_PILOT OR MUE_INSTALL_REPRISE_CLEF_PILOT)
    install(FILES ../runtime/modules/shared-ui/MeasureMetaPolicy.js
            DESTINATION "${MUSE_APP_INSTALL_RESOURCES_LOCATION}/extensions/shared-ui")
endif()