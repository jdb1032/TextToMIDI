# Required for ctest
enable_testing()

include(CPM)

set(CTEST_OUTPUT_ON_FAILURE ON)
set_property(GLOBAL PROPERTY CTEST_TARGETS_ADDED 1)

file(GLOB_RECURSE TestFiles CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.h")

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/tests PREFIX "" FILES ${TestFiles})

if (DEFINED ENV{CLION_IDE})
    set(CATCH_CONFIG_CONSOLE_WIDTH 200 CACHE STRING "CLion Workaround" FORCE)
endif ()

CPMAddPackage("gh:catchorg/Catch2@3.8.1")

add_executable(Tests ${TestFiles})
target_compile_features(Tests PRIVATE cxx_std_20)

# Tests only link against the JUCE-free Core library — no JuceHeader.h needed
target_include_directories(Tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/core")
target_link_libraries(Tests PRIVATE TextToMIDICore Catch2::Catch2WithMain)

set_target_properties(Tests PROPERTIES XCODE_GENERATE_SCHEME ON)

target_compile_definitions(Tests PUBLIC
    JUCE_MODAL_LOOPS_PERMITTED=1
    RUN_PAMPLEJUCE_TESTS=1
)

if ((DEFINED ENV{CI}))
    target_compile_definitions(Tests PUBLIC CI=1)
endif ()

include(${Catch2_SOURCE_DIR}/extras/Catch.cmake)
catch_discover_tests(Tests DISCOVERY_MODE PRE_TEST)
