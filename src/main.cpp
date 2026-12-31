/**
 * @file main.cpp
 * @brief Entry point: the command line, the settings, the window; or the checks without one.
 * @author Rene Weller
 */
#include "Assets.h"
#include "Film.h"
#include "Game.h"
#include "Lang.h"
#include "Platform.h"
#include "Settings.h"
#include "Sim.h"
#include "Texts.h"

#include <raylib.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
// A laptop with two GPUs: the fast one, please (NVIDIA's and AMD's drivers look for these names in the program).
extern "C"
{
__declspec( dllexport ) unsigned long NvOptimusEnablement = 1;
__declspec( dllexport ) int           AmdPowerXpressRequestHighPerformance = 1;
}
#endif

namespace adinfantry
{

std::string assetsDir()
{
    if ( onAndroid() ) return "assets";   // inside the package
    const std::string beside = std::string( GetApplicationDirectory() ) + "assets";
    std::error_code   ec;
    return std::filesystem::is_directory( beside, ec ) ? beside : std::string( ADINFANTRY_ROOT ) + "/assets";
}

} // namespace adinfantry

namespace
{

const char *const Help = R"(Ad Infantry - a gate shooter

  --windowed, --fullscreen, --size WxH, --lang de|en, --graphics 0..3 (3 automatic), --mute, --settings-dir DIR
  --level N, --stage N, --endless, --daily [YYYYMMDD], --grade 0..2, --players 1|2   start at once
  --demo                               the computer plays
  --touch [--inset N]                  fingers instead of keys, as on a phone (the mouse is one; N pixels at the sides belong to a camera)

  Checks:   --sim [--suite NAME]   --par [--level N] [--seeds N]   --tune [--level N] [--seeds N]
            --march-par, --march-tune [--grade G] [--players N] [--seeds N]
  Pictures: --screenshot FILE.png [--shot-at S] [--shot-every S --shots N] [--skip S] [--count N[,N]] [--give 5,6,7]
            [--page levels|march|route|endless|daily|cards|upgrades|deeds|stats|options|help..help4|pause|result] [--view 1..12] [--today YYYYMMDD]
  Film:     --film SOUND.f32 --quit-after S   raw pictures to the standard output, the sound into the file (tools/make_video.py)
  Keys:     --driven --settings-dir DIR   hidden window that takes keys (tools/drive.py)
  Also:     --bench S, --quit-after S, --sounds DIR, --version, --help
)";

} // namespace

int main( int argc, char **argv )
{
    using namespace adinfantry;
    LaunchS     launch;
    bool        sim = false, par = false, tune = false, marchPar = false, marchTune = false;
    std::string suite;
    int         seeds = 6;
    // Android gives no command line; a test leaves its options in a system property.
    std::vector<std::string> words;
    std::vector<char *>      pointers;
    if ( onAndroid() )
    {
        std::istringstream options( testOptions() );
        words.push_back( "AdInfantry" );
        for ( std::string word; options >> word; ) words.push_back( word );
        for ( std::string &word : words ) pointers.push_back( word.data() );
        argc = int( pointers.size() );
        argv = pointers.data();
    }
    for ( int i = 1; i < argc; i++ )
    {
        const std::string a = argv[i];
        auto              next = [&]() -> const char *
        {
            if ( i + 1 < argc ) return argv[++i];
            std::printf( "%s needs a value\n", a.c_str() );
            std::exit( 2 );
        };
        if ( a == "--help" )
        {
            std::printf( "%s", Help );
            return 0;
        }
        else if ( a == "--version" )
        {
            std::printf( "Ad Infantry %s\n", ADINFANTRY_VERSION );
            return 0;
        }
        else if ( a == "--sim" ) sim = true;
        else if ( a == "--suite" ) suite = next();
        else if ( a == "--par" ) par = true;
        else if ( a == "--tune" ) tune = true;
        else if ( a == "--march-tune" ) marchTune = true;
        else if ( a == "--march-par" ) marchPar = true;
        else if ( a == "--seeds" ) seeds = std::atoi( next() );
        else if ( a == "--settings-dir" ) launch.m_settingsDir = next();
        else if ( a == "--level" ) launch.m_level = std::atoi( next() );
        else if ( a == "--endless" ) launch.m_endless = true;
        else if ( a == "--daily" ) launch.m_daily = i + 1 < argc && std::atoi( argv[i + 1] ) > 20000000 ? std::atoi( argv[++i] ) : today();
        else if ( a == "--today" ) launch.m_today = std::atoi( next() );
        else if ( a == "--players" ) launch.m_players = std::min( std::max( std::atoi( next() ), 1 ), MaxPlayers );
        else if ( a == "--give" ) launch.m_give = next();
        else if ( a == "--grade" ) launch.m_grade = std::min( std::max( std::atoi( next() ), 0 ), Grades - 1 );
        else if ( a == "--stage" ) launch.m_stage = std::atoi( next() );
        else if ( a == "--giant" ) launch.m_giant = std::min( std::max( std::atoi( next() ), 0 ), Giants - 1 );
        else if ( a == "--touch" ) launch.m_touch = true;
        else if ( a == "--inset" ) launch.m_inset = std::atoi( next() );
        else if ( a == "--demo" ) launch.m_demo = true;
        else if ( a == "--count" ) std::sscanf( next(), "%d,%d", &launch.m_count, &launch.m_count2 );
        else if ( a == "--skip" ) launch.m_skip = float( std::atof( next() ) );
        else if ( a == "--view" ) launch.m_view = std::atoi( next() );
        else if ( a == "--page" ) launch.m_page = next();
        else if ( a == "--screenshot" ) launch.m_screenshot = next();
        else if ( a == "--shot-at" ) launch.m_shotAt = float( std::atof( next() ) );
        else if ( a == "--shot-every" ) launch.m_shotEvery = float( std::atof( next() ) );
        else if ( a == "--shots" ) launch.m_shots = std::atoi( next() );
        else if ( a == "--bench" ) launch.m_bench = float( std::atof( next() ) );
        else if ( a == "--quit-after" ) launch.m_quitAfter = float( std::atof( next() ) );
        else if ( a == "--sounds" ) launch.m_sounds = next();
        else if ( a == "--film" ) launch.m_film = next();
        else if ( a == "--mute" ) launch.m_mute = true;
        else if ( a == "--driven" ) launch.m_driven = true;
        else if ( a == "--windowed" ) launch.m_fullscreen = 0;
        else if ( a == "--fullscreen" ) launch.m_fullscreen = 1;
        else if ( a == "--graphics" ) launch.m_graphics = std::min( std::max( std::atoi( next() ), 0 ), 3 );
        else if ( a == "--lang" ) launch.m_language = std::strcmp( next(), "en" ) == 0 ? 1 : 0;
        else if ( a == "--size" )
        {
            if ( std::sscanf( next(), "%dx%d", &launch.m_width, &launch.m_height ) != 2 ) return 2;
        }
        else
        {
            std::printf( "unknown option %s (--help)\n", a.c_str() );
            return 2;
        }
    }
    if ( tune ) return printTune( launch.m_level, seeds );
    if ( marchTune ) return tuneMarch( std::max( 1, launch.m_players ), launch.m_grade, seeds );
    if ( marchPar ) return printMarch( std::max( 1, launch.m_players ), seeds );
    if ( par ) return printPar( launch.m_level, seeds );
    if ( sim ) return runChecks( suite, launch.m_settingsDir );

    // Test runs stay hidden: no window over the user's work, no sound, no keys.
    launch.m_hidden = !launch.m_screenshot.empty() || launch.m_bench > 0.0f || launch.m_quitAfter > 0.0f || !launch.m_sounds.empty() || !launch.m_film.empty();
    if ( !launch.m_film.empty() ) filmTakeOutput();
    if ( launch.m_driven && launch.m_settingsDir.empty() )
    {
        std::printf( "--driven needs --settings-dir: it must not touch the player's file\n" );
        return 2;
    }
    if ( launch.m_hidden || launch.m_driven ) launch.m_mute = launch.m_film.empty();   // a film mixes its sound without a device

    SettingsS         settings;
    const std::string file = settingsFolder( launch.m_settingsDir ) + "/settings.ini";
    const bool played = settings.load( file );
    if ( !played ) settings.m_language = systemSpeaksGerman() ? 0 : 1;
    if ( !played && ( onSteamDeck() || onAndroid() ) ) settings.m_auto = onAndroid() ? 0 : 1;   // the automatic level starts lower there
    if ( settings.m_fullscreen < 0 ) settings.m_fullscreen = onSteamDeck() ? 1 : 0;
    if ( launch.m_fullscreen >= 0 ) settings.m_fullscreen = launch.m_fullscreen;
    if ( launch.m_language >= 0 ) settings.m_language = launch.m_language;
    if ( launch.m_graphics >= 0 ) settings.m_graphics = launch.m_graphics;
    if ( ( launch.m_hidden || launch.m_driven ) && settings.m_graphics > 2 ) settings.m_graphics = 2;   // test runs compare

    SetTraceLogLevel( LOG_WARNING );
    SetConfigFlags( FLAG_WINDOW_RESIZABLE | ( onAndroid() ? 0 : FLAG_MSAA_4X_HINT ) | ( launch.m_hidden || launch.m_driven ? FLAG_WINDOW_HIDDEN | FLAG_WINDOW_UNFOCUSED : FLAG_VSYNC_HINT ) );
    if ( onAndroid() ) InitWindow( 0, 0, "Ad Infantry" );   // the whole screen
    else InitWindow( launch.m_width > 0 ? launch.m_width : 1280, launch.m_height > 0 ? launch.m_height : 720, "Ad Infantry" );
    if ( !IsWindowReady() )
    {
        std::fprintf( stderr, "no window: OpenGL 3.3 is needed\n" );
        return 3;
    }
    SetExitKey( KEY_NULL );
    if ( !onAndroid() )
    {
        int                  bytes = 0;
        const unsigned char *png = embeddedAsset( "icon128.png", &bytes );
        const Image          icon = LoadImageFromMemory( ".png", png, bytes );
        SetWindowIcon( icon );
        UnloadImage( icon );
        SetWindowMinSize( 640, 400 );
    }
    if ( launch.m_driven ) SetTargetFPS( 60 );
    else if ( !launch.m_hidden && !onAndroid() )
    {
        // As large as fits comfortably, 16:9.
        if ( launch.m_width == 0 && !settings.m_fullscreen )
        {
            const int m = GetCurrentMonitor(), h = GetMonitorHeight( m ) * 3 / 4;
            if ( h > 720 )
            {
                SetWindowSize( h * 16 / 9, h );
                SetWindowPosition( int( GetMonitorPosition( m ).x ) + ( GetMonitorWidth( m ) - h * 16 / 9 ) / 2, int( GetMonitorPosition( m ).y ) + ( GetMonitorHeight( m ) - h ) / 2 );
            }
        }
        if ( settings.m_fullscreen ) ToggleBorderlessWindowed();
    }
    if ( launch.m_film.empty() && ( !launch.m_mute || launch.m_driven || !launch.m_sounds.empty() ) ) InitAudioDevice();   // driven: with the device, but silent
    int code = 0;
    {
        Game game( launch, settings, file );
        code = game.run();
    }
    if ( IsAudioDeviceReady() ) CloseAudioDevice();
    CloseWindow();
    return code;
}
