file(GLOB_RECURSE BenchmarkFiles CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/*.h")

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/benchmarks PREFIX "" FILES ${BenchmarkFiles})

add_executable(Benchmarks ${BenchmarkFiles})
target_compile_features(Benchmarks PRIVATE cxx_std_20)
catch_discover_tests(Benchmarks)

target_include_directories(Benchmarks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/source/core")
target_link_libraries(Benchmarks PRIVATE StudioTimerCore Catch2::Catch2WithMain)

set_target_properties(Benchmarks PROPERTIES XCODE_GENERATE_SCHEME ON)

target_compile_definitions(Benchmarks PUBLIC
    JUCE_MODAL_LOOPS_PERMITTED=1
    RUN_PAMPLEJUCE_TESTS=1
)
