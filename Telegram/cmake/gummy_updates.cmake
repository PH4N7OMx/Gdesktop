option(GUMMYGRAM_RELEASE "Display the four-part GummyGram release version" OFF)
set(update_keys_loc "${res_loc}/update")
if ((WIN32 OR GUMMYGRAM_RELEASE) AND NOT GUMMYGRAM_GITHUB_UPDATES
    AND TDESKTOP_UPDATE_CHANNEL STREQUAL "stable" AND NOT DESKTOP_APP_DISABLE_AUTOUPDATE)
    target_compile_definitions(Telegram PRIVATE TDESKTOP_DISABLE_AUTOUPDATE)
endif()
if (NOT GUMMYGRAM_RELEASE AND NOT GUMMYGRAM_GITHUB_UPDATES)
    return()
endif()

set(version_file "${CMAKE_CURRENT_SOURCE_DIR}/build/version")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${version_file}")
foreach(field GummyBuild GummyRevision)
    file(STRINGS "${version_file}" line REGEX "^${field} +[1-9][0-9]*$")
    if (NOT line MATCHES "^${field} +([1-9][0-9]*)$")
        message(FATAL_ERROR "Missing or invalid ${field} in Telegram/build/version")
    endif()
    set(${field} "${CMAKE_MATCH_1}")
endforeach()
if (GummyBuild LESS 1017 OR GummyBuild GREATER 999999999 OR GummyRevision GREATER 65535)
    message(FATAL_ERROR "GummyGram build or revision out of range")
endif()
if (NOT TDESKTOP_UPDATE_CHANNEL STREQUAL "stable" OR desktop_app_version_int_alpha OR desktop_app_version_beta_bool)
    message(FATAL_ERROR "The GummyGram release version is reserved for stable builds.")
endif()
set(gummy_version "${desktop_app_version_string}.${GummyRevision}")
string(REPLACE "." "," gummy_file_version "${gummy_version}")
set(gummy_version_definitions
    GUMMYGRAM_VERSION="${gummy_version}"
    GUMMYGRAM_BUILD_TEXT="${GummyBuild}"
    GUMMYGRAM_FILE_VERSION=${gummy_file_version}
)
target_compile_definitions(Telegram PRIVATE ${gummy_version_definitions})
if (NOT GUMMYGRAM_GITHUB_UPDATES)
    return()
endif()

if (NOT WIN32 OR NOT build_win64 OR build_winstore OR build_winarm
    OR DESKTOP_APP_USE_PACKAGED OR DESKTOP_APP_DISABLE_AUTOUPDATE)
    message(FATAL_ERROR "GitHub updates require direct Windows x64, stable, DESKTOP_APP_DISABLE_AUTOUPDATE=OFF and the bundled LZMA SDK.")
endif()

set(update_keys_loc "${GUMMYGRAM_UPDATE_KEYS_DIR}")
foreach(file root-public.pem manifest.min.json manifest.sig)
    if (NOT EXISTS "${update_keys_loc}/${file}")
        message(FATAL_ERROR "Missing GummyGram public trust file: ${update_keys_loc}/${file}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${update_keys_loc}/${file}")
endforeach()
file(SHA256 "${res_loc}/update/root-public.pem" upstream_root)
file(SHA256 "${update_keys_loc}/root-public.pem" gummy_root)
if (gummy_root STREQUAL upstream_root)
    message(FATAL_ERROR "GummyGram updates require a dedicated public root, not Telegram's.")
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(trust_validator "${CMAKE_CURRENT_SOURCE_DIR}/build/gummy_update_keys.py")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${trust_validator}")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" -B "${trust_validator}" verify --public "${update_keys_loc}"
    RESULT_VARIABLE trust_result
)
if (NOT trust_result EQUAL 0)
    message(FATAL_ERROR "GummyGram trust verification failed. Check the signed manifest and Python cryptography installation.")
endif()

target_compile_definitions(Telegram PRIVATE
    GUMMYGRAM_GITHUB_UPDATES
    GUMMYGRAM_BUILD=${GummyBuild}
)
