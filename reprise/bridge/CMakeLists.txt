muse_create_module(reprise_bridge)
target_sources(reprise_bridge PRIVATE
    notationanchors.cpp
    notationanchors.h
    pointertoolrouter.cpp
    pointertoolrouter.h
    reprisebridgemodule.cpp
    reprisebridgemodule.h
    scriptedpointertool.cpp
    scriptedpointertool.h
)
target_include_directories(reprise_bridge PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(reprise_bridge PRIVATE Qt::Quick engraving notationscene_qml)

if (MUSE_ENABLE_UNIT_TESTS)
    set(MODULE_TEST reprise_bridge_tests)
    set(MODULE_TEST_SRC
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/notationanchors_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/pointertoolrouter_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../tests/smartslurscript_tests.cpp
        ${PROJECT_SOURCE_DIR}/src/engraving/tests/environment.cpp
        ${PROJECT_SOURCE_DIR}/src/engraving/tests/utils/scorerw.cpp
    )
    set(MODULE_TEST_DEF engraving_tests_DATA_ROOT="${PROJECT_SOURCE_DIR}/src/engraving/tests")
    set(MODULE_TEST_DATA_ROOT ${PROJECT_SOURCE_DIR}/reprise/runtime/modules/smart-slur)
    set(MODULE_TEST_LINK Qt::Quick reprise_bridge engraving notation)
    include(SetupGTest)
    target_include_directories(reprise_bridge_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/notation)
endif()
