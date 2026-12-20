add_executable(test_update_github)
init_target(test_update_github "(tests)")

target_include_directories(test_update_github PRIVATE
    ${src_loc}
    ${CMAKE_CURRENT_BINARY_DIR}/gen
    ${CMAKE_CURRENT_SOURCE_DIR}/lib_base
)
target_compile_definitions(test_update_github PRIVATE
    GUMMYGRAM_GITHUB_UPDATES
    GUMMYGRAM_VERSION="${gummy_version}"
    GUMMYGRAM_BUILD=${GummyBuild}
)
nice_target_sources(test_update_github ${src_loc}
PRIVATE
    core/update_github.cpp
    core/update_github.h
    core/update_keys.cpp
    core/update_unpack.cpp
    core/update_verify.cpp
    core/update_windows_files.h
    tests/test_update_github.cpp
)
add_dependencies(test_update_github Telegram_update_keys)
target_link_libraries(test_update_github PRIVATE
    desktop-app::external_qt
    desktop-app::external_openssl
    desktop-app::external_auto_updates
)
if (DESKTOP_APP_WIN7_BASELINE)
    target_link_libraries(test_update_github PRIVATE desktop-app::lib_base)
endif()
set_target_properties(test_update_github PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
