find_package(GTest CONFIG REQUIRED)

add_executable(TruePBR-Tests
    test_PBRTextureSet.cpp
    test_TextureSetValidator.cpp
    test_Project.cpp
    test_ModImporter.cpp
    test_VanillaConverter.cpp
)

set_target_properties(TruePBR-Tests PROPERTIES
    AUTOMOC OFF
    AUTORCC OFF
    AUTOUIC OFF
)

target_link_libraries(TruePBR-Tests PRIVATE
    TruePBR-Core
    GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(TruePBR-Tests)

# Core-only tests get their own target for the same reason the JSON and normal tests do: TruePBR-Tests does not
# link in this tree (its VanillaConverter test file needs symbols that are not part of TruePBR-Core), so anything
# added there is unreachable. These files need nothing beyond the core library.
add_executable(TruePBR-CoreTests
    test_PBRTextureSet.cpp
    test_TextureSetValidator.cpp
)

set_target_properties(TruePBR-CoreTests PROPERTIES
    AUTOMOC OFF
    AUTORCC OFF
    AUTOUIC OFF
)

target_link_libraries(TruePBR-CoreTests PRIVATE
    TruePBR-Core
    GTest::gtest_main
)

gtest_discover_tests(TruePBR-CoreTests)

# The JSON export/import tests get their own target: TruePBR-Tests does not link in this tree because the
# VanillaConverter symbols its test file needs are not part of TruePBR-Core, so adding these there would make them
# unreachable. This target only needs the core library.
add_executable(TruePBR-JsonTests
    test_JsonExporter.cpp
)

set_target_properties(TruePBR-JsonTests PROPERTIES
    AUTOMOC OFF
    AUTORCC OFF
    AUTOUIC OFF
)

target_link_libraries(TruePBR-JsonTests PRIVATE
    TruePBR-Core
    GTest::gtest_main
)

gtest_discover_tests(TruePBR-JsonTests)

# Normal-convention maths: pure functions over pixel buffers, so this target needs
# nothing beyond the core library. It is separate for the same reason as JsonTests --
# TruePBR-Tests does not link in this tree.
add_executable(TruePBR-NormalTests
    test_NormalConvention.cpp
    test_FeatureFlags.cpp
)

set_target_properties(TruePBR-NormalTests PROPERTIES
    AUTOMOC OFF
    AUTORCC OFF
    AUTOUIC OFF
)

target_link_libraries(TruePBR-NormalTests PRIVATE
    TruePBR-Core
    GTest::gtest_main
)

gtest_discover_tests(TruePBR-NormalTests)

# DDS encode/decode tests. DDSUtils is only compiled into the app (UTIL_SOURCES), not into
# TruePBR-Core, so this target compiles it directly and links DirectXTex the way the app does.
find_package(directxtex CONFIG REQUIRED)

add_executable(TruePBR-DDSTests
    test_DDSUtils.cpp
    ${CMAKE_SOURCE_DIR}/src/utils/DDSUtils.cpp
)

set_target_properties(TruePBR-DDSTests PROPERTIES
    AUTOMOC OFF
    AUTORCC OFF
    AUTOUIC OFF
)

target_include_directories(TruePBR-DDSTests PRIVATE
    ${CMAKE_SOURCE_DIR}/src
)

target_link_libraries(TruePBR-DDSTests PRIVATE
    TruePBR-Core
    Microsoft::DirectXTex
    GTest::gtest_main
)

gtest_discover_tests(TruePBR-DDSTests)
