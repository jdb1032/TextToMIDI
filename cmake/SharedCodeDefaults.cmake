if (MSVC)
    # Fast math and better SIMD support in Release
    target_compile_options(SharedCode INTERFACE $<$<CONFIG:RELEASE>:/fp:fast>)
    target_compile_options(SharedCode INTERFACE $<$<CONFIG:RELEASE>:/Ox>)
else ()
    target_compile_options(SharedCode INTERFACE $<$<CONFIG:RELEASE>:-Ofast>)
    target_compile_options(SharedCode INTERFACE $<$<CONFIG:RelWithDebInfo>:-Ofast>)
endif ()

# Tell MSVC to properly report what C++ version is being used
if (MSVC)
    target_compile_options(SharedCode INTERFACE /Zc:__cplusplus)
endif ()

# C++20
target_compile_features(SharedCode INTERFACE cxx_std_20)
