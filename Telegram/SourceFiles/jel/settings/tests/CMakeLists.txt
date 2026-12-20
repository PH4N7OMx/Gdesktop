cmake_minimum_required(VERSION 3.25)
project(JelSettingsTest LANGUAGES CXX)
find_package(Qt6 REQUIRED COMPONENTS Core)
enable_testing()
add_executable(settings-test settings_test.cpp ../settings_file.cpp)
target_include_directories(settings-test PRIVATE ../../..)
target_compile_features(settings-test PRIVATE cxx_std_20)
target_link_libraries(settings-test PRIVATE Qt6::Core)
add_test(NAME settings-file COMMAND settings-test)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(
    OUTPUT settings_under_test.h
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/extract_codec.py"
        "${CMAKE_CURRENT_BINARY_DIR}/settings_under_test.h"
    DEPENDS extract_codec.py ../serialization.cpp ../ghost.cpp ../ghost.h
        ../message_shot.h ../../jel_settings.h ../../jel_settings.cpp
    VERBATIM)
add_executable(settings-codec-test codec_test.cpp settings_under_test.h ../settings_file.cpp)
target_include_directories(settings-codec-test PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}" ../../.. ../../../../lib_rpl
    ../../../../lib_base ../../../../ThirdParty/GSL/include)
target_compile_features(settings-codec-test PRIVATE cxx_std_20)
target_link_libraries(settings-codec-test PRIVATE Qt6::Core)
if(MSVC)
    target_compile_options(settings-codec-test PRIVATE /bigobj /utf-8)
endif()
add_test(NAME settings-codec COMMAND settings-codec-test)
