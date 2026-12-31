# AD INFANTRY -- a gate shooter: a handful of blue toy soldiers, a red crowd of thousands, gates that multiply the squad.
# C++20 on raylib, for Windows and Linux (Steam Deck). Scaffold taken over from Evergreen Open.
cmake_minimum_required( VERSION 3.22 )   # 3.22: Ubuntu 22.04, the Steam Deck's build box

# raylib 5.5 and its GLFW still ask for old CMake versions; CMake 4 refuses those without this floor. The static
# runtime must reach raylib too, whose cmake_minimum_required leaves CMP0091 unset.
set( CMAKE_POLICY_VERSION_MINIMUM 3.5 )
set( CMAKE_POLICY_DEFAULT_CMP0091 NEW )
set( CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" )

project( AdInfantry VERSION 1.0.0 LANGUAGES C CXX )

set( CMAKE_CXX_STANDARD 20 )
set( CMAKE_CXX_STANDARD_REQUIRED ON )
set( CMAKE_CXX_EXTENSIONS OFF )

set( ADINFANTRY_BIN_DIR "" CACHE PATH "where the game is copied after each build (bin/<preset>)" )

# OpenGL ES 3.0 instead of OpenGL 3.3: always on Android, on Linux to test that path on a computer (preset linux-gles).
option( ADINFANTRY_GLES "Draw with OpenGL ES 3.0" OFF )
if( ANDROID )
    set( PLATFORM "Android" CACHE STRING "" FORCE )
    set( ADINFANTRY_GLES ON )
endif()
if( ADINFANTRY_GLES )
    set( OPENGL_VERSION "ES 3.0" CACHE STRING "" FORCE )
endif()

include( FetchContent )
set( BUILD_EXAMPLES OFF CACHE BOOL "" FORCE )
set( BUILD_GAMES OFF CACHE BOOL "" FORCE )
set( BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE )
# raylib 5.5's sources travel with the game in third_party/raylib, so a build needs no network.
if( NOT EXISTS ${CMAKE_SOURCE_DIR}/third_party/raylib/CMakeLists.txt )
    message( FATAL_ERROR "third_party/raylib is missing (raylib 5.5 sources)" )
endif()
set( FETCHCONTENT_SOURCE_DIR_RAYLIB ${CMAKE_SOURCE_DIR}/third_party/raylib )
FetchContent_Declare( raylib URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz )
FetchContent_MakeAvailable( raylib )

# The font and the window's icon are built into the program as a byte array, so the game runs from one file (only the music lies beside it).
set( ADINFANTRY_ASSETS ${CMAKE_SOURCE_DIR}/assets/fonts/Barlow-SemiBold.ttf ${CMAKE_SOURCE_DIR}/assets/icon/icon128.png )
set( ADINFANTRY_EMBEDDED ${CMAKE_BINARY_DIR}/generated/EmbeddedAssets.cpp )
add_custom_command( OUTPUT ${ADINFANTRY_EMBEDDED}
    COMMAND ${CMAKE_COMMAND} -DOUT=${ADINFANTRY_EMBEDDED} "-DFILES=${ADINFANTRY_ASSETS}" -P ${CMAKE_SOURCE_DIR}/cmake/Embed.cmake
    DEPENDS ${ADINFANTRY_ASSETS} ${CMAKE_SOURCE_DIR}/cmake/Embed.cmake
    COMMENT "Embedding assets" VERBATIM )

file( GLOB ADINFANTRY_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp ${CMAKE_SOURCE_DIR}/src/*.h )
if( ANDROID )
    # NativeActivity loads libmain.so; raylib's android_main (kept by -u) calls main(). 16 KB pages: Android 15.
    add_library( AdInfantry SHARED ${ADINFANTRY_SOURCES} ${ADINFANTRY_EMBEDDED} )
    set_target_properties( AdInfantry PROPERTIES OUTPUT_NAME main )
    target_include_directories( AdInfantry PRIVATE ${ANDROID_NDK}/sources/android/native_app_glue )
    target_link_libraries( AdInfantry PRIVATE android log EGL GLESv3 GLESv2 OpenSLES m )
    target_link_options( AdInfantry PRIVATE "-Wl,-u,ANativeActivity_onCreate" "-Wl,-u,android_main" "-Wl,-z,max-page-size=16384" )
else()
    add_executable( AdInfantry WIN32 ${ADINFANTRY_SOURCES} ${ADINFANTRY_EMBEDDED} )
endif()
if( ADINFANTRY_GLES )
    target_compile_definitions( AdInfantry PRIVATE ADINFANTRY_GLES )
    if( NOT ANDROID )
        target_link_libraries( AdInfantry PRIVATE GLESv2 EGL )
    endif()
endif()
target_include_directories( AdInfantry PRIVATE ${CMAKE_SOURCE_DIR}/src )
target_link_libraries( AdInfantry PRIVATE raylib )
target_compile_definitions( AdInfantry PRIVATE ADINFANTRY_VERSION="${PROJECT_VERSION}" ADINFANTRY_ROOT="${CMAKE_SOURCE_DIR}" )
if( MSVC )
    target_compile_options( AdInfantry PRIVATE /W4 /permissive- /utf-8 /wd4244 /wd4267 /wd4305 /MP )
    target_compile_definitions( AdInfantry PRIVATE _CRT_SECURE_NO_WARNINGS )
    # A window program without a console that still starts in main().
    target_link_options( AdInfantry PRIVATE /ENTRY:mainCRTStartup )
else()
    target_compile_options( AdInfantry PRIVATE -Wall -Wextra -Wno-missing-field-initializers )
    if( NOT ANDROID )
        # The C++ runtime inside, so the binary runs on SteamOS and other distributions without matching libstdc++.
        target_link_options( AdInfantry PRIVATE -static-libstdc++ -static-libgcc )
    endif()
endif()
if( WIN32 AND EXISTS ${CMAKE_SOURCE_DIR}/res/adinfantry.ico )
    target_sources( AdInfantry PRIVATE ${CMAKE_SOURCE_DIR}/res/adinfantry.rc )
    set_source_files_properties( ${CMAKE_SOURCE_DIR}/res/adinfantry.rc PROPERTIES COMPILE_DEFINITIONS
        "ADINFANTRY_MAJOR=${PROJECT_VERSION_MAJOR};ADINFANTRY_MINOR=${PROJECT_VERSION_MINOR};ADINFANTRY_PATCH=${PROJECT_VERSION_PATCH}" )
endif()

if( ADINFANTRY_BIN_DIR )
    set( ADINFANTRY_OUT "${ADINFANTRY_BIN_DIR}$<$<CONFIG:Debug>:-debug>" )
    add_custom_command( TARGET AdInfantry POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${ADINFANTRY_OUT}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:AdInfantry> "${ADINFANTRY_OUT}" )
endif()

if( ANDROID )
    return()   # no checks on the phone
endif()
enable_testing()
# The checks without a window (src/Sim.cpp), one test per suite, each with a scratch settings folder.
foreach( suite rules news giants march deeds crowd governor rates campaign1 campaign2 campaign3 campaign4 campaign5 endless settings )
    add_test( NAME ${suite} COMMAND AdInfantry --sim --suite ${suite} --settings-dir ${CMAKE_BINARY_DIR}/test-settings/${suite} )
endforeach()
