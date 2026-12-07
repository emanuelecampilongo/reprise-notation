muse_create_module(reprise_product)
set_target_properties(reprise_product PROPERTIES AUTORCC ON)
target_sources(reprise_product PRIVATE
    reprisepreset.cpp
    reprisepreset.h
    repriseproductmodule.cpp
    repriseproductmodule.h
    repriseproductdialogs.qrc
    productsettings.h
    ../runtime/modules/product/clefedit.cpp
    ../runtime/modules/product/clefedit.h
    ../runtime/modules/product/cleftool.cpp
    ../runtime/modules/product/cleftool.h
    ../runtime/modules/product/repeattool.cpp
    ../runtime/modules/product/keyedit.cpp
    ../runtime/modules/product/keyedit.h
    ../runtime/modules/product/timeedit.cpp
    ../runtime/modules/product/timeedit.h
    ../runtime/modules/product/smartshapecatalog.cpp
    ../runtime/modules/product/smartshapecatalog.h
    ../runtime/modules/product/smartshapepalette.cpp
    ../runtime/modules/product/smartshapepalette.h
    ../runtime/modules/product/smartshapegesture.cpp
    ../runtime/modules/product/smartshapegesture.h
)
target_include_directories(reprise_product PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${PROJECT_SOURCE_DIR}/src/palette ${PROJECT_SOURCE_DIR}/src/engraving)
target_link_libraries(reprise_product PRIVATE Qt::Qml Qt::Widgets engraving notation notationscene_qml palette)
if (MUE_BUILD_REPRISE_BRIDGE AND NOT MUE_CONFIGURATION_IS_APPWEB AND MUE_BUILD_NOTATIONSCENE_QML)
    target_link_libraries(reprise_product PRIVATE reprise_bridge)
else()
    target_sources(reprise_product PRIVATE ../bridge/notationanchors.cpp)
endif()

if (MUSE_ENABLE_UNIT_TESTS)
    set(MODULE_TEST reprise_clef_tests)
    set(MODULE_TEST_SRC
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/clefedit_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../runtime/modules/product/clefedit.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../runtime/modules/product/keyedit.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../runtime/modules/product/timeedit.cpp
        ${PROJECT_SOURCE_DIR}/src/engraving/tests/environment.cpp
        ${PROJECT_SOURCE_DIR}/src/engraving/tests/utils/scorerw.cpp
    )
    set(MODULE_TEST_DEF engraving_tests_DATA_ROOT="${PROJECT_SOURCE_DIR}/src/engraving/tests")
    set(MODULE_TEST_DATA_ROOT ${PROJECT_SOURCE_DIR}/src/engraving/tests)
    set(MODULE_TEST_LINK engraving notation)
    include(SetupGTest)
    target_include_directories(reprise_clef_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/notation)
endif()
