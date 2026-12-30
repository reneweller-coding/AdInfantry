# HEADCOUNT -- a gate shooter: a handful of blue toy soldiers, a red crowd of thousands, gates that multiply the squad.
# C++20 on raylib, for Windows and Linux (Steam Deck). Scaffold taken over from Evergreen Open.
cmake_minimum_required( VERSION 3.22 )   # 3.22: Ubuntu 22.04, the Steam Deck's build box

# raylib 5.5 and its GLFW still ask for old CMake versions; CMake 4 refuses those without this floor. The static
# runtime must reach raylib too, whose cmake_minimum_required leaves CMP0091 unset.
set( CMAKE_POLICY_VERSION_MINIMUM 3.5 )
set( CMAKE_POLICY_DEFAULT_CMP0091 NEW )
set( CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" )

project( Headcount VERSION 0.2.0 LANGUAGES C CXX )

set( CMAKE_CXX_STANDARD 20 )
set( CMAKE_CXX_STANDARD_REQUIRED ON )
set( CMAKE_CXX_EXTENSIONS OFF )

set( HEADCOUNT_BIN_DIR "" CACHE PATH "where the game is copied after each build (bin/<preset>)" )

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
set( HEADCOUNT_ASSETS ${CMAKE_SOURCE_DIR}/assets/fonts/Barlow-SemiBold.ttf ${CMAKE_SOURCE_DIR}/assets/icon/icon128.png )
set( HEADCOUNT_EMBEDDED ${CMAKE_BINARY_DIR}/generated/EmbeddedAssets.cpp )
add_custom_command( OUTPUT ${HEADCOUNT_EMBEDDED}
    COMMAND ${CMAKE_COMMAND} -DOUT=${HEADCOUNT_EMBEDDED} "-DFILES=${HEADCOUNT_ASSETS}" -P ${CMAKE_SOURCE_DIR}/cmake/Embed.cmake
    DEPENDS ${HEADCOUNT_ASSETS} ${CMAKE_SOURCE_DIR}/cmake/Embed.cmake
    COMMENT "Embedding assets" VERBATIM )

file( GLOB HEADCOUNT_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp ${CMAKE_SOURCE_DIR}/src/*.h )
add_executable( Headcount WIN32 ${HEADCOUNT_SOURCES} ${HEADCOUNT_EMBEDDED} )
target_include_directories( Headcount PRIVATE ${CMAKE_SOURCE_DIR}/src )
target_link_libraries( Headcount PRIVATE raylib )
target_compile_definitions( Headcount PRIVATE HEADCOUNT_VERSION="${PROJECT_VERSION}" HEADCOUNT_ROOT="${CMAKE_SOURCE_DIR}" )
if( MSVC )
    target_compile_options( Headcount PRIVATE /W4 /permissive- /utf-8 /wd4244 /wd4267 /wd4305 /MP )
    target_compile_definitions( Headcount PRIVATE _CRT_SECURE_NO_WARNINGS )
    # A window program without a console that still starts in main().
    target_link_options( Headcount PRIVATE /ENTRY:mainCRTStartup )
else()
    target_compile_options( Headcount PRIVATE -Wall -Wextra -Wno-missing-field-initializers )
    # The C++ runtime inside, so the binary runs on SteamOS and other distributions without matching libstdc++.
    target_link_options( Headcount PRIVATE -static-libstdc++ -static-libgcc )
endif()
if( WIN32 AND EXISTS ${CMAKE_SOURCE_DIR}/res/headcount.ico )
    target_sources( Headcount PRIVATE ${CMAKE_SOURCE_DIR}/res/headcount.rc )   # tools/make_icon.py draws it
endif()

if( HEADCOUNT_BIN_DIR )
    set( HEADCOUNT_OUT "${HEADCOUNT_BIN_DIR}$<$<CONFIG:Debug>:-debug>" )
    add_custom_command( TARGET Headcount POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${HEADCOUNT_OUT}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:Headcount> "${HEADCOUNT_OUT}" )
endif()

enable_testing()
# The checks without a window (src/Sim.cpp), one test per suite, each with a scratch settings folder.
foreach( suite rules news crowd governor rates campaign1 campaign2 campaign3 campaign4 campaign5 endless settings )
    add_test( NAME ${suite} COMMAND Headcount --sim --suite ${suite} --settings-dir ${CMAKE_BINARY_DIR}/test-settings/${suite} )
endforeach()
