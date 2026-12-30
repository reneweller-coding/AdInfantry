/**
 * @file Game.cpp
 * @brief The pages, the input and the course of a level; see Game.h.
 * @author Rene Weller
 */
#include "Game.h"

#include "Assets.h"
#include "Lang.h"
#include "Rumble.h"
#include "Ui.h"

#include <raylib.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace headcount
{

namespace
{

const char *gradeName( int g )
{
    return g == 0 ? L( "Leicht", "Easy" ) : g == 1 ? L( "Normal", "Normal" ) : L( "Schwer", "Hard" );
}

Color gradeColor( int g )
{
    return g == 0 ? Green : g == 1 ? Blue : Red;
}

const char *themeName( ThemeE t )
{
    switch ( t )
    {
    case ThemeE::CANYON: return L( "Schlucht", "Canyon" );
    case ThemeE::DESERT: return L( "Wüste", "Desert" );
    case ThemeE::GLACIER: return L( "Gletscher", "Glacier" );
    default: return L( "Glut", "Embers" );
    }
}

Color themeColor( ThemeE t )
{
    switch ( t )
    {
    case ThemeE::CANYON: return { 128, 134, 150, 255 };
    case ThemeE::DESERT: return { 206, 142, 70, 255 };
    case ThemeE::GLACIER: return { 96, 162, 220, 255 };
    default: return { 176, 60, 40, 255 };
    }
}

std::string clock( int seconds )
{
    char t[16];
    std::snprintf( t, sizeof t, "%d:%02d", seconds / 60, seconds % 60 );
    return t;
}

/// @return the gamepad in use, -1 for none
int pad()
{
    for ( int i = 0; i < 4; i++ )
    {
        if ( IsGamepadAvailable( i ) ) return i;
    }
    return -1;
}

bool padPressed( int button )
{
    for ( int i = 0; i < 4; i++ )
    {
        if ( IsGamepadAvailable( i ) && IsGamepadButtonPressed( i, button ) ) return true;
    }
    return false;
}

bool padDown( int button )
{
    for ( int i = 0; i < 4; i++ )
    {
        if ( IsGamepadAvailable( i ) && IsGamepadButtonDown( i, button ) ) return true;
    }
    return false;
}

/// The left stick of the pad that is pushed the most.
Vector2 padStick()
{
    Vector2 best{ 0.0f, 0.0f };
    for ( int i = 0; i < 4; i++ )
    {
        if ( !IsGamepadAvailable( i ) ) continue;
        const Vector2 v{ GetGamepadAxisMovement( i, GAMEPAD_AXIS_LEFT_X ), GetGamepadAxisMovement( i, GAMEPAD_AXIS_LEFT_Y ) };
        if ( v.x * v.x + v.y * v.y > best.x * best.x + best.y * best.y ) best = v;
    }
    return best;
}

} // namespace

bool onSteamDeck()
{
    const char *deck = std::getenv( "SteamDeck" ), *scope = std::getenv( "GAMESCOPE_WAYLAND_DISPLAY" );
    return ( deck && std::string( deck ) == "1" ) || ( scope && *scope );
}

// -------------------------------------------------------------------------------------------------------------- input

Game::NavS Game::readNav( float dt )
{
    NavS          n;
    const Vector2 stick = padStick();
    const bool    up = IsKeyDown( KEY_UP ) || IsKeyDown( KEY_W ) || padDown( GAMEPAD_BUTTON_LEFT_FACE_UP ) || stick.y < -0.6f;
    const bool    down = IsKeyDown( KEY_DOWN ) || IsKeyDown( KEY_S ) || padDown( GAMEPAD_BUTTON_LEFT_FACE_DOWN ) || stick.y > 0.6f;
    const bool    left = IsKeyDown( KEY_LEFT ) || IsKeyDown( KEY_A ) || padDown( GAMEPAD_BUTTON_LEFT_FACE_LEFT ) || stick.x < -0.6f;
    const bool    right = IsKeyDown( KEY_RIGHT ) || IsKeyDown( KEY_D ) || padDown( GAMEPAD_BUTTON_LEFT_FACE_RIGHT ) || stick.x > 0.6f;
    static bool   held = false;
    if ( up || down || left || right )
    {
        // The first press counts at once, a held one again after a while.
        m_repeat -= dt;
        if ( !held || m_repeat <= 0.0f )
        {
            m_repeat = held ? 0.12f : 0.38f;
            n.m_up = up;
            n.m_down = down;
            n.m_left = left && !up && !down;
            n.m_right = right && !up && !down;
        }
        held = true;
    }
    else held = false;
    n.m_ok = IsKeyPressed( KEY_ENTER ) || IsKeyPressed( KEY_KP_ENTER ) || IsKeyPressed( KEY_SPACE ) || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_DOWN );
    n.m_back = IsKeyPressed( KEY_ESCAPE ) || IsKeyPressed( KEY_BACKSPACE ) || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_RIGHT );
    n.m_prev = IsKeyPressed( KEY_Q ) || padPressed( GAMEPAD_BUTTON_LEFT_TRIGGER_1 );
    n.m_next = IsKeyPressed( KEY_E ) || padPressed( GAMEPAD_BUTTON_RIGHT_TRIGGER_1 );
    n.m_other = IsKeyPressed( KEY_R ) || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_UP );
    if ( pad() >= 0 && ( std::fabs( stick.x ) > 0.5f || std::fabs( stick.y ) > 0.5f || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_DOWN ) || padPressed( GAMEPAD_BUTTON_LEFT_FACE_DOWN )
                         || padPressed( GAMEPAD_BUTTON_LEFT_FACE_UP ) || padPressed( GAMEPAD_BUTTON_LEFT_FACE_LEFT ) || padPressed( GAMEPAD_BUTTON_LEFT_FACE_RIGHT ) ) )
    {
        m_pad = true;
    }
    if ( GetKeyPressed() != 0 || IsKeyDown( KEY_LEFT ) || IsKeyDown( KEY_RIGHT ) || IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) ) m_pad = false;
    return n;
}

InputS Game::readPlay()
{
    InputS in;
    if ( IsKeyDown( KEY_LEFT ) || IsKeyDown( KEY_A ) || padDown( GAMEPAD_BUTTON_LEFT_FACE_LEFT ) ) in.m_move -= 1.0f;
    if ( IsKeyDown( KEY_RIGHT ) || IsKeyDown( KEY_D ) || padDown( GAMEPAD_BUTTON_LEFT_FACE_RIGHT ) ) in.m_move += 1.0f;
    const float x = padStick().x;
    if ( std::fabs( x ) > 0.16f ) in.m_move = std::copysign( std::min( 1.0f, ( std::fabs( x ) - 0.16f ) / 0.72f ), x );
    if ( in.m_move == 0.0f && IsMouseButtonDown( MOUSE_BUTTON_LEFT ) )
    {
        in.m_hasTarget = true;
        in.m_target = m_renderer.laneAt( GetMousePosition().x / float( std::max( 1, GetScreenWidth() ) ) );
    }
    in.m_strike = IsKeyPressed( KEY_SPACE ) || IsKeyPressed( KEY_ENTER ) || IsKeyPressed( KEY_UP ) || IsMouseButtonPressed( MOUSE_BUTTON_RIGHT )
                  || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_DOWN ) || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_LEFT ) || padPressed( GAMEPAD_BUTTON_RIGHT_TRIGGER_1 )
                  || padPressed( GAMEPAD_BUTTON_RIGHT_TRIGGER_2 );
    return in;
}

// ---------------------------------------------------------------------------------------------------- pages and levels

void Game::open( PageE page )
{
    m_page = page;
    m_pageTime = 0.0f;
    m_focus = 0;
    m_click = false;
    if ( page == PageE::LEVELS ) m_focus = std::max( 0, std::min( m_level, m_settings.open( int( campaign().size() ) ) - 1 ) );
    if ( page == PageE::TITLE || page == PageE::LEVELS || page == PageE::ENDLESS )
    {
        if ( !m_scene ) beginScene();
    }
}

void Game::beginScene()
{
    // Behind the menus the computer plays one of the levels the player knows.
    m_scene = true;
    const auto &all = campaign();
    const int   open = m_settings.open( int( all.size() ) );
    const int   pick = open <= 2 ? 1 : int( m_clock * 7.0f ) % open;
    m_world.start( graded( all[size_t( pick )], GradeE::EASY ), {}, unsigned( m_clock * 10.0f ) + 3u );
    m_world.setCount( 24 );
    m_world.events().clear();
    m_effects.clear();
    m_renderer.cut();
}

void Game::begin( const LevelS &level )
{
    m_scene = false;
    m_world.start( level, m_settings.upgrades(), unsigned( m_clock * 1000.0f ) + 1u );
    m_effects.clear();
    m_renderer.cut();
    m_overTime = 0.0f;
    m_slow = 1.0f;
    m_warn = 0.0f;
    m_starsShown = 0;
    m_page = PageE::PLAY;
    m_pageTime = 0.0f;
    if ( m_launch.m_count > 0 ) m_world.setCount( m_launch.m_count );
    m_world.events().clear();
    m_audio.play( SoundE::HORN, 0.7f );
}

void Game::finish()
{
    const LevelS &l = m_world.level();
    const int     g = int( l.m_grade );
    m_settings.m_totalKills += m_world.kills();
    m_starsBefore = m_settings.starsWon();
    m_record = false;
    m_starsNow = 0;
    if ( l.m_endless )
    {
        if ( m_world.kills() > m_settings.m_endlessKills[g] )
        {
            m_record = m_settings.m_endlessKills[g] > 0;
            m_settings.m_endlessKills[g] = m_world.kills();
            m_settings.m_endlessTime[g] = int( m_world.time() );
            m_settings.m_endlessWave[g] = m_world.wave();
        }
    }
    else if ( m_world.state() == StateE::WON )
    {
        const size_t i = size_t( l.m_number - 1 );
        m_starsNow = starsFor( l, m_world.count() );
        m_settings.m_stars[i][g] = std::max( m_settings.m_stars[i][g], m_starsNow );
        m_record = m_settings.m_bestCount[i][g] > 0 && m_world.count() > m_settings.m_bestCount[i][g];
        m_settings.m_bestCount[i][g] = std::max( m_settings.m_bestCount[i][g], m_world.count() );
    }
    save();
    m_page = PageE::RESULT;
    m_pageTime = 0.0f;
    m_focus = 0;
}

void Game::save()
{
    if ( !m_settings.save( m_file ) ) TraceLog( LOG_WARNING, "settings not written: %s", m_file.c_str() );
}

void Game::applyOptions()
{
    g_language = m_settings.m_language;
    m_audio.volumes( m_launch.m_mute ? 0 : m_settings.m_music, m_launch.m_mute ? 0 : m_settings.m_sound );
    rumbleEnable( m_settings.m_rumble != 0 );
}

void Game::toggleFullscreen()
{
    ToggleBorderlessWindowed();
    m_settings.m_fullscreen = IsWindowState( FLAG_BORDERLESS_WINDOWED_MODE ) ? 1 : 0;
    save();
}

void Game::change( int row, int by )
{
    auto turn = [by]( int &v, int low, int high ) { v = std::min( std::max( v + by, low ), high ); };
    auto flip = []( int &v ) { v = v ? 0 : 1; };
    switch ( row )
    {
    case 0: turn( m_settings.m_music, 0, 10 ); break;
    case 1: turn( m_settings.m_sound, 0, 10 ); break;
    case 2: flip( m_settings.m_language ); break;
    case 3: turn( m_settings.m_graphics, 0, 2 ); break;
    case 4: toggleFullscreen(); break;
    case 5: flip( m_settings.m_shake ); break;
    case 6:
        flip( m_settings.m_rumble );
        applyOptions();
        if ( m_settings.m_rumble ) rumble( 0.5f, 0.6f, 0.3f );
        break;
    case 7: flip( m_settings.m_fps ); break;
    default: break;
    }
    applyOptions();
    m_audio.play( SoundE::MOVE, 0.8f, 1.2f );
}

void Game::update( float dt )
{
    m_clock += dt;
    m_pageTime += dt;
    m_nav = readNav( dt );
    if ( m_launch.m_hidden ) m_nav = NavS{};   // a test run does not listen to the user's keys
    if ( IsKeyPressed( KEY_F11 ) && !m_launch.m_hidden ) toggleFullscreen();
    if ( IsKeyPressed( KEY_F3 ) && !m_launch.m_hidden ) m_settings.m_fps = !m_settings.m_fps;

    // The world: the player's, or the scene behind the menus.
    const bool running = m_page == PageE::PLAY || m_page == PageE::RESULT || ( m_scene && m_page != PageE::PAUSE );
    if ( running )
    {
        InputS in;
        if ( m_scene || m_launch.m_demo ) in = m_bot.play( m_world, dt );
        else if ( m_page == PageE::PLAY ) in = readPlay();
        if ( m_launch.m_hidden && !m_launch.m_demo && !m_scene ) in = InputS{};
        const StateE before = m_world.state();
        m_world.step( dt * m_slow, in );
        m_effects.take( m_world );
        if ( !m_scene )
        {
            m_audio.take( m_world );
            for ( const EventS &e : m_world.events() )
            {
                switch ( e.m_type )
                {
                case EventE::BARRIER_BREAK: rumble( 0.7f, 0.6f, 0.35f ); break;
                case EventE::BOSS_STOMP: rumble( 1.0f, 0.5f, 0.4f ); break;
                case EventE::BOSS_DEAD: rumble( 1.0f, 1.0f, 0.8f ); break;
                case EventE::LOSS: rumble( 0.25f, 0.35f, 0.1f ); break;
                case EventE::EXPLOSION:
                    if ( e.m_radius > 2.0f ) rumble( 0.45f, 0.3f, 0.18f );
                    break;
                case EventE::GATE: rumble( 0.0f, e.m_value >= 50 ? 0.5f : 0.22f, 0.08f ); break;
                default: break;
                }
            }
        }
        m_world.events().clear();
        m_effects.update( dt * m_slow );
        if ( m_scene )
        {
            if ( m_world.state() != StateE::RUNNING || m_world.time() > 75.0f )
            {
                m_overTime += dt;
                if ( m_overTime > 3.0f )
                {
                    m_overTime = 0.0f;
                    beginScene();
                }
            }
        }
        else if ( before == StateE::RUNNING && m_world.state() != StateE::RUNNING )
        {
            m_overTime = 0.0f;
            m_slow = 0.35f;
        }
        if ( !m_scene && m_world.state() != StateE::RUNNING )
        {
            m_overTime += dt;
            m_slow = std::min( 1.0f, m_slow + 0.5f * dt );
            if ( m_world.state() == StateE::WON )
            {
                m_confetti -= dt;
                if ( m_confetti <= 0.0f && m_overTime < 9.0f )
                {
                    m_confetti = 0.12f;
                    m_effects.confetti( m_world.squadX() );
                }
            }
            if ( m_page == PageE::PLAY && m_overTime > 1.7f ) finish();
        }
        const bool danger = m_world.state() == StateE::RUNNING && m_world.front() < 5.0f;
        m_warn += ( ( danger && !m_scene ? 1.0f : 0.0f ) - m_warn ) * std::min( 1.0f, 5.0f * dt );
    }

    // Sound around it.
    float crowd = 0.0f;
    if ( !m_scene && m_page == PageE::PLAY && !m_world.enemies().empty() ) crowd = std::min( 1.0f, 0.25f + 8.0f / ( 6.0f + std::max( 0.0f, m_world.front() ) ) );
    bool boss = false;
    for ( const BossS &b : m_world.bosses() ) boss = boss || b.m_s < 75.0f;
    if ( m_scene ) m_audio.mood( MoodE::MENU );
    else if ( m_page == PageE::RESULT || m_world.state() != StateE::RUNNING ) m_audio.mood( MoodE::SILENT );
    else m_audio.mood( boss ? MoodE::BOSS : int( m_world.level().m_theme ) % 2 ? MoodE::BATTLE_B : MoodE::BATTLE_A );
    m_audio.update( dt, crowd );
    rumbleUpdate( dt );
}

// ------------------------------------------------------------------------------------------------------------ drawing

bool Game::button( const std::string &text, float x, float y, float w, float h, int index, float size )
{
    const Vector2 m = uiMouse();
    const bool    over = m.x >= x && m.x < x + w && m.y >= y && m.y < y + h;
    const bool    moved = std::fabs( m.x - m_lastMouse.x ) + std::fabs( m.y - m_lastMouse.y ) > 0.5f;
    if ( over && moved && !m_launch.m_hidden && m_focus != index )
    {
        m_focus = index;
        m_audio.play( SoundE::MOVE, 0.6f );
    }
    const bool on = m_focus == index;
    panel( x, y, w, h, on ? Blue : Fade( Color{ 24, 30, 50, 255 }, 0.86f ), 12.0f, on ? Paper : Fade( Paper, 0.16f ), on ? 2.5f : 1.5f );
    write( text, x + 0.5f * w, y + 0.5f * h - 0.52f * size, size, on ? WHITE : Paper, AlignE::CENTER, on ? 0.8f : 0.4f );
    if ( over && !m_launch.m_hidden && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) ) return true;
    return on && m_nav.m_ok && m_pageTime > 0.12f;
}

void Game::drawHints( const std::string &hints )
{
    write( hints, 0.5f * uiWidth(), 688.0f, 17.0f, Fade( Paper, 0.75f ), AlignE::CENTER, 0.6f );
}

void Game::drawTitle()
{
    const float w = uiWidth();
    DrawRectangleGradientH( 0, 0, int( 0.62f * float( GetScreenWidth() ) ), GetScreenHeight(), Fade( Ink, 0.82f ), Fade( Ink, 0.0f ) );
    const float swing = 3.0f * std::sin( 1.4f * m_clock );
    write( "HEAD", 64.0f, 70.0f + swing, 118.0f, Blue );
    write( "COUNT", 64.0f + textWidth( "HEAD", 118.0f ) + 4.0f, 70.0f - swing, 118.0f, Red );
    write( L( "Einer gegen zwanzigtausend.", "One against twenty thousand." ), 70.0f, 192.0f, 25.0f, Paper, AlignE::LEFT, 0.8f );
    const char *const items[] = { L( "Feldzug", "Campaign" ), L( "Endlos", "Endless" ), L( "Ausrüstung", "Equipment" ), L( "So geht's", "How to play" ), L( "Optionen", "Options" ),
                                  L( "Beenden", "Quit" ) };
    if ( m_nav.m_up ) m_focus = ( m_focus + 5 ) % 6;
    if ( m_nav.m_down ) m_focus = ( m_focus + 1 ) % 6;
    if ( m_nav.m_up || m_nav.m_down ) m_audio.play( SoundE::MOVE );
    int chosen = -1;
    for ( int i = 0; i < 6; i++ )
    {
        if ( button( items[i], 66.0f, 256.0f + 64.0f * float( i ), 330.0f, 54.0f, i ) ) chosen = i;
    }
    if ( chosen >= 0 ) m_audio.play( SoundE::OK );
    m_from = PageE::TITLE;
    if ( chosen == 0 ) open( PageE::LEVELS );
    if ( chosen == 1 ) open( PageE::ENDLESS );
    if ( chosen == 2 ) open( PageE::UPGRADES );
    if ( chosen == 3 ) open( PageE::HELP );
    if ( chosen == 4 ) open( PageE::OPTIONS );
    if ( chosen == 5 ) m_quit = true;
    star( w - 150.0f, 48.0f, 17.0f, true );
    write( std::to_string( m_settings.starsWon() ), w - 124.0f, 31.0f, 34.0f, Gold );
    write( std::string( "Version " ) + HEADCOUNT_VERSION, w - 24.0f, 690.0f, 16.0f, Fade( Paper, 0.6f ), AlignE::RIGHT, 0.5f );
}

void Game::drawGrades( float y )
{
    // Three tabs; Q and E or the shoulder buttons change them from anywhere on the page.
    const float w = uiWidth(), tab = 190.0f, x0 = 0.5f * w - 1.5f * tab - 8.0f;
    if ( m_nav.m_prev || m_nav.m_next )
    {
        m_settings.m_grade = ( m_settings.m_grade + ( m_nav.m_next ? 1 : Grades - 1 ) ) % Grades;
        m_audio.play( SoundE::MOVE, 1.0f, 0.9f + 0.15f * float( m_settings.m_grade ) );
    }
    const Vector2 m = uiMouse();
    for ( int g = 0; g < Grades; g++ )
    {
        const float x = x0 + float( g ) * ( tab + 8.0f );
        const bool  on = g == m_settings.m_grade;
        panel( x, y, tab, 42.0f, on ? gradeColor( g ) : Fade( Color{ 24, 30, 50, 255 }, 0.86f ), 12.0f, on ? Paper : Fade( Paper, 0.16f ), on ? 2.5f : 1.5f );
        write( gradeName( g ), x + 0.5f * tab, y + 8.0f, 25.0f, on ? WHITE : Grey, AlignE::CENTER, on ? 0.8f : 0.3f );
        if ( !m_launch.m_hidden && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) && m.x >= x && m.x < x + tab && m.y >= y && m.y < y + 42.0f && !on )
        {
            m_settings.m_grade = g;
            m_audio.play( SoundE::MOVE );
        }
    }
    write( m_pad ? "LB" : "Q", x0 - 16.0f, y + 11.0f, 20.0f, Grey, AlignE::RIGHT, 0.5f );
    write( m_pad ? "RB" : "E", x0 + 3.0f * tab + 32.0f, y + 11.0f, 20.0f, Grey, AlignE::LEFT, 0.5f );
}

void Game::drawLevels()
{
    const float w = uiWidth();
    DrawRectangle( 0, 0, GetScreenWidth(), GetScreenHeight(), Fade( Ink, 0.66f ) );
    write( L( "Feldzug", "Campaign" ), 0.5f * w, 22.0f, 46.0f, Paper, AlignE::CENTER );
    star( w - 150.0f, 48.0f, 15.0f, true );
    write( std::to_string( m_settings.starsWon() ), w - 126.0f, 32.0f, 30.0f, Gold );
    drawGrades( 80.0f );
    const auto &all = campaign();
    const int   n = int( all.size() ), unlocked = m_settings.open( n ), g = m_settings.m_grade;
    if ( m_nav.m_left ) m_focus = std::max( 0, m_focus - 1 );
    if ( m_nav.m_right ) m_focus = std::min( n - 1, m_focus + 1 );
    if ( m_nav.m_up && m_focus >= 5 ) m_focus -= 5;
    if ( m_nav.m_down && m_focus + 5 < n ) m_focus += 5;
    if ( m_nav.m_left || m_nav.m_right || m_nav.m_up || m_nav.m_down ) m_audio.play( SoundE::MOVE );
    const float   tw = std::min( 214.0f, ( w - 120.0f ) / 5.0f - 12.0f ), th = 112.0f, x0 = 0.5f * w - 2.5f * ( tw + 12.0f ) + 6.0f, y0 = 142.0f;
    const Vector2 m = uiMouse();
    const bool    moved = std::fabs( m.x - m_lastMouse.x ) + std::fabs( m.y - m_lastMouse.y ) > 0.5f;
    int           start = -1;
    for ( int i = 0; i < n; i++ )
    {
        const LevelS &l = all[size_t( i )];
        const float   x = x0 + float( i % 5 ) * ( tw + 12.0f ), y = y0 + float( i / 5 ) * ( th + 12.0f );
        const bool    over = m.x >= x && m.x < x + tw && m.y >= y && m.y < y + th && !m_launch.m_hidden;
        if ( over && moved ) m_focus = i;
        const bool on = m_focus == i, locked = i >= unlocked;
        Color      c = themeColor( l.m_theme );
        if ( locked ) c = Color{ 44, 48, 62, 255 };
        panel( x, y, tw, th, Fade( c, locked ? 0.75f : on ? 1.0f : 0.72f ), 14.0f, on ? Paper : Fade( Paper, 0.14f ), on ? 3.5f : 1.5f );
        write( std::to_string( i + 1 ), x + 12.0f, y + 6.0f, 32.0f, locked ? Grey : Paper );
        const char *name = L( l.m_de, l.m_en );
        write( locked ? L( "gesperrt", "locked" ) : name, x + 13.0f, y + 44.0f, std::min( 21.0f, 21.0f * ( tw - 24.0f ) / textWidth( name, 21.0f ) ), locked ? Grey : Paper, AlignE::LEFT, 0.6f );
        if ( locked ) continue;
        for ( int s = 0; s < 3; s++ ) star( x + 26.0f + 27.0f * float( s ), y + 90.0f, 10.5f, s < m_settings.m_stars[i][g] );
        // Which of the grades are won.
        for ( int k = 0; k < Grades; k++ )
        {
            DrawCircleV( { ( x + tw - 52.0f + 18.0f * float( k ) ) * uiScale(), ( y + 90.0f ) * uiScale() }, 6.0f * uiScale(), m_settings.m_stars[i][k] > 0 ? gradeColor( k ) : Fade( Ink, 0.5f ) );
        }
        if ( over && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) ) start = i;
    }
    if ( m_nav.m_ok && m_pageTime > 0.12f )
    {
        if ( m_focus < unlocked ) start = m_focus;
        else m_audio.play( SoundE::BACK );
    }
    const LevelS &l = all[size_t( m_focus )];
    std::string   info = std::string( themeName( l.m_theme ) ) + "  –  ";
    int           heads = 0;
    for ( const SegmentS &s : l.m_column ) heads += s.m_count + s.m_brutes;
    info += grouped( heads ) + " " + L( "Gegner", "enemies" );
    if ( m_focus < unlocked )
    {
        info += std::string( "  –  " ) + L( "drei Sterne ab ", "three stars from " ) + grouped( l.m_pars[g] ) + L( " Überlebenden", " survivors" );
        if ( m_settings.m_bestCount[m_focus][g] > 0 ) info += std::string( "  –  " ) + L( "Bestwert ", "best " ) + grouped( m_settings.m_bestCount[m_focus][g] );
    }
    write( info, 0.5f * w, 643.0f, 21.0f, Paper, AlignE::CENTER, 0.7f );
    drawHints( m_pad ? L( "A  Los      B  Zurück      LB / RB  Schwierigkeit", "A  Go      B  Back      LB / RB  Difficulty" )
                     : L( "Enter  Los      Esc  Zurück      Q / E  Schwierigkeit", "Enter  Go      Esc  Back      Q / E  Difficulty" ) );
    if ( start >= 0 )
    {
        m_level = start;
        save();
        m_audio.play( SoundE::OK );
        begin( graded( all[size_t( start )], GradeE( g ) ) );
        return;
    }
    if ( m_nav.m_back )
    {
        m_audio.play( SoundE::BACK );
        save();
        open( PageE::TITLE );
    }
}

void Game::drawEndless()
{
    const float w = uiWidth(), x = 0.5f * w - 300.0f;
    DrawRectangle( 0, 0, GetScreenWidth(), GetScreenHeight(), Fade( Ink, 0.6f ) );
    write( L( "Endlos", "Endless" ), 0.5f * w, 60.0f, 54.0f, Paper, AlignE::CENTER );
    drawGrades( 140.0f );
    const int g = m_settings.m_grade;
    panel( x, 210.0f, 600.0f, 250.0f, Fade( Color{ 24, 30, 50, 255 }, 0.86f ), 16.0f, Fade( Paper, 0.16f ) );
    writeWrapped( L( "Die rote Kolonne reißt nie ab und wird mit jeder Welle zäher. Wie viele hältst du auf?",
                     "The red column never ends and grows tougher with every wave. How many can you stop?" ),
                  x + 30.0f, 232.0f, 24.0f, 540.0f, Paper );
    write( L( "Dein Bestwert", "Your best" ), x + 30.0f, 322.0f, 22.0f, Grey, AlignE::LEFT, 0.0f );
    if ( m_settings.m_endlessKills[g] > 0 )
    {
        write( grouped( m_settings.m_endlessKills[g] ) + " " + L( "Gegner", "enemies" ), x + 30.0f, 350.0f, 40.0f, Gold );
        write( std::string( L( "Welle ", "Wave " ) ) + std::to_string( m_settings.m_endlessWave[g] ) + "  –  " + clock( m_settings.m_endlessTime[g] ), x + 30.0f, 404.0f, 24.0f, Paper, AlignE::LEFT, 0.4f );
    }
    else write( L( "noch keiner", "none yet" ), x + 30.0f, 350.0f, 34.0f, Paper );
    if ( m_nav.m_up || m_nav.m_down )
    {
        m_focus = 1 - m_focus;
        m_audio.play( SoundE::MOVE );
    }
    const bool go = button( L( "Los", "Go" ), x, 490.0f, 600.0f, 62.0f, 0, 32.0f );
    const bool back = button( L( "Zurück", "Back" ), x, 564.0f, 600.0f, 50.0f, 1, 25.0f );
    if ( go )
    {
        m_level = -1;
        save();
        m_audio.play( SoundE::OK );
        begin( graded( endlessLevel(), GradeE( g ) ) );
    }
    else if ( back || m_nav.m_back )
    {
        m_level = 0;
        m_audio.play( SoundE::BACK );
        save();
        open( PageE::TITLE );
        m_focus = 1;
    }
}

void Game::drawUpgrades()
{
    const float w = uiWidth(), x = 0.5f * w - 430.0f;
    DrawRectangle( 0, 0, GetScreenWidth(), GetScreenHeight(), Fade( Ink, 0.7f ) );
    write( L( "Ausrüstung", "Equipment" ), 0.5f * w, 24.0f, 46.0f, Paper, AlignE::CENTER );
    const int free = m_settings.starsWon() - m_settings.starsSpent();
    star( 0.5f * w - 74.0f, 102.0f, 15.0f, true );
    write( std::to_string( free ) + L( " frei", " free" ), 0.5f * w - 50.0f, 87.0f, 28.0f, Gold );
    struct RowS
    {
        const char *m_name, *m_text;
    };
    const RowS rows[Upgrades] = {
        { L( "Vorhut", "Vanguard" ), L( "Du startest mit mehr Kameraden.", "You start with more comrades." ) },
        { L( "Feuerrate", "Rate of fire" ), L( "Alle schießen 10 % schneller.", "Everybody shoots 10 % faster." ) },
        { L( "Durchschlag", "Piercing" ), L( "Kugeln fliegen öfter durch den ersten Gegner hindurch.", "Bullets go through the first enemy more often." ) },
        { L( "Funkgerät", "Radio" ), L( "Der Luftschlag ist 25 % eher wieder bereit.", "The air strike is ready 25 % sooner." ) },
        { L( "Brecheisen", "Crowbar" ), L( "Sperren halten 25 % weniger aus.", "Barriers withstand 25 % less." ) } };
    if ( m_nav.m_up ) m_focus = ( m_focus + 6 ) % 7;
    if ( m_nav.m_down ) m_focus = ( m_focus + 1 ) % 7;
    if ( m_nav.m_up || m_nav.m_down ) m_audio.play( SoundE::MOVE );
    int buy = -1;
    for ( int i = 0; i < Upgrades; i++ )
    {
        const float y = 136.0f + 84.0f * float( i );
        if ( button( "", x, y, 860.0f, 74.0f, i ) ) buy = i;
        write( rows[i].m_name, x + 22.0f, y + 10.0f, 28.0f, Paper, AlignE::LEFT, 0.7f );
        write( rows[i].m_text, x + 22.0f, y + 43.0f, 19.0f, m_focus == i ? WHITE : Grey, AlignE::LEFT, 0.3f );
        for ( int k = 0; k < UpgradeMax; k++ )
        {
            panel( x + 560.0f + 38.0f * float( k ), y + 26.0f, 30.0f, 22.0f, k < m_settings.m_upgrade[i] ? Gold : Fade( Ink, 0.55f ), 6.0f, Fade( Paper, 0.3f ), 1.5f );
        }
        const int price = m_settings.price( i );
        if ( price > 0 )
        {
            star( x + 766.0f, y + 37.0f, 13.0f, true );
            write( std::to_string( price ), x + 788.0f, y + 21.0f, 30.0f, price <= free ? Paper : Red );
        }
        else write( L( "fertig", "done" ), x + 750.0f, y + 25.0f, 22.0f, Green, AlignE::LEFT, 0.5f );
    }
    const bool reset = button( L( "Alles zurücknehmen", "Take all back" ), x, 566.0f, 424.0f, 48.0f, 5, 23.0f );
    const bool back = button( L( "Zurück", "Back" ), x + 436.0f, 566.0f, 424.0f, 48.0f, 6, 23.0f );
    write( L( "Sterne sind nur verliehen: Du kannst jederzeit neu verteilen. Ein Sieg auf Schwer bringt einen Stern extra.",
              "Stars are only lent: you can deal them out anew at any time. A victory on hard gives one extra star." ),
           0.5f * w, 634.0f, 18.0f, Grey, AlignE::CENTER, 0.5f );
    if ( buy >= 0 )
    {
        const int price = m_settings.price( buy );
        if ( price > 0 && price <= free )
        {
            m_settings.m_upgrade[buy]++;
            m_audio.play( SoundE::STAR );
            save();
        }
        else m_audio.play( SoundE::BACK );
    }
    if ( reset )
    {
        std::fill( std::begin( m_settings.m_upgrade ), std::end( m_settings.m_upgrade ), 0 );
        m_audio.play( SoundE::OK );
        save();
    }
    if ( back || m_nav.m_back )
    {
        m_audio.play( SoundE::BACK );
        open( PageE::TITLE );
        m_focus = 2;
    }
}

void Game::drawOptions()
{
    const float w = uiWidth(), x = 0.5f * w - 330.0f;
    DrawRectangle( 0, 0, GetScreenWidth(), GetScreenHeight(), Fade( Ink, 0.7f ) );
    write( L( "Optionen", "Options" ), 0.5f * w, 30.0f, 46.0f, Paper, AlignE::CENTER );
    const char *const yes = L( "an", "on" ), *const no = L( "aus", "off" );
    const char *const graphics[] = { L( "niedrig", "low" ), L( "mittel", "medium" ), L( "hoch", "high" ) };
    const std::string values[8] = { std::to_string( m_settings.m_music ), std::to_string( m_settings.m_sound ), L( "Deutsch", "English" ), graphics[m_settings.m_graphics],
                                    IsWindowState( FLAG_BORDERLESS_WINDOWED_MODE ) ? yes : no, m_settings.m_shake ? yes : no, m_settings.m_rumble ? yes : no, m_settings.m_fps ? yes : no };
    const char *const names[8] = { L( "Musik", "Music" ), L( "Geräusche", "Sounds" ), L( "Sprache", "Language" ), L( "Grafik", "Graphics" ), L( "Vollbild (F11)", "Full screen (F11)" ),
                                   L( "Kamera wackelt", "Camera shake" ), L( "Gamepad rüttelt", "Gamepad rumble" ), L( "Bildrate zeigen (F3)", "Show frame rate (F3)" ) };
    if ( m_nav.m_up ) m_focus = ( m_focus + 8 ) % 9;
    if ( m_nav.m_down ) m_focus = ( m_focus + 1 ) % 9;
    if ( m_nav.m_up || m_nav.m_down ) m_audio.play( SoundE::MOVE );
    int row = -1, by = 0;
    for ( int i = 0; i < 8; i++ )
    {
        const float y = 100.0f + 60.0f * float( i );
        if ( button( "", x, y, 660.0f, 52.0f, i ) )
        {
            row = i;
            // The left half of the value turns it down.
            by = !m_nav.m_ok && uiMouse().x < x + 520.0f && uiMouse().x > x + 380.0f ? -1 : 1;
        }
        write( names[i], x + 22.0f, y + 12.0f, 26.0f, Paper, AlignE::LEFT, 0.5f );
        write( "<", x + 400.0f, y + 12.0f, 26.0f, Grey, AlignE::CENTER, 0.4f );
        write( values[i], x + 515.0f, y + 12.0f, 26.0f, Gold, AlignE::CENTER, 0.6f );
        write( ">", x + 630.0f, y + 12.0f, 26.0f, Grey, AlignE::CENTER, 0.4f );
        if ( m_focus == i && ( m_nav.m_left || m_nav.m_right ) )
        {
            row = i;
            by = m_nav.m_right ? 1 : -1;
        }
    }
    const bool back = button( L( "Zurück", "Back" ), x, 590.0f, 660.0f, 52.0f, 8 );
    if ( row >= 0 )
    {
        // Enter on the last step starts over.
        if ( m_nav.m_ok && row == 3 && m_settings.m_graphics == 2 ) m_settings.m_graphics = -1;
        change( row, by );
    }
    if ( back || m_nav.m_back )
    {
        m_audio.play( SoundE::BACK );
        save();
        if ( m_from == PageE::PAUSE )
        {
            m_page = PageE::PAUSE;
            m_focus = 2;
            m_pageTime = 0.0f;
        }
        else
        {
            open( PageE::TITLE );
            m_focus = 4;
        }
    }
}

void Game::drawHelp()
{
    const float w = uiWidth(), x = 0.5f * w - 440.0f;
    DrawRectangle( 0, 0, GetScreenWidth(), GetScreenHeight(), Fade( Ink, 0.74f ) );
    write( L( "So geht's", "How to play" ), 0.5f * w, 26.0f, 46.0f, Paper, AlignE::CENTER );
    struct LineS
    {
        const char *m_sign;
        Color       m_color;
        const char *m_text;
    };
    const LineS lines[] = {
        { "+1", Blue, L( "Links laufen blaue Tore auf dich zu. Jedes bringt neue Kameraden, solange du dort stehst.", "Blue gates run towards you on the left. Each brings new comrades while you stand there." ) },
        { "666", Color{ 120, 126, 140, 255 }, L( "Rechts steht eine Sperre. Schieß sie auf null, dann kommen die großen gelben Tore.", "A barrier stands on the right. Shoot it down to zero and the big yellow gates come." ) },
        { "!", Red, L( "In der Mitte kommt die rote Masse. Wer dich berührt, nimmt so viele Kameraden mit, wie er Leben hat.", "The red crowd comes down the middle. Whoever touches you takes as many comrades as they have hit points." ) },
        { ">>", Color{ 160, 60, 240, 255 }, L( "Lila: Schnellfeuer. Rot mit Minus: lieber ausweichen. Türkis: beschießen, dann steigt der Wert.", "Purple: rapid fire. Red with a minus: better dodge. Turquoise: shoot it and its value climbs." ) },
        { "x10", Gold, L( "Zehn Kameraden werden ein Feldwebel, zehn Feldwebel ein Panzerläufer. Helme: Rot 1, Orange 4, Schwarz 16, Gold 64 Leben.", "Ten comrades become a sergeant, ten sergeants an armoured trooper. Helmets: red 1, orange 4, black 16, gold 64 hit points." ) } };
    float y = 98.0f;
    for ( const LineS &l : lines )
    {
        panel( x, y, 880.0f, 78.0f, Fade( Color{ 24, 30, 50, 255 }, 0.86f ), 14.0f, Fade( Paper, 0.12f ), 1.5f );
        panel( x + 12.0f, y + 12.0f, 104.0f, 54.0f, l.m_color, 10.0f );
        write( l.m_sign, x + 64.0f, y + 20.0f, 36.0f, WHITE, AlignE::CENTER );
        // One line stands in the middle of its box, two fill it.
        writeWrapped( l.m_text, x + 136.0f, textWidth( l.m_text, 21.0f ) <= 730.0f ? y + 27.0f : y + 13.0f, 21.0f, 730.0f, Paper );
        y += 86.0f;
    }
    panel( x, y + 2.0f, 880.0f, 64.0f, Fade( Blue, 0.35f ), 14.0f );
    write( L( "Laufen: Pfeile, A / D, linker Stick oder Maustaste halten", "Move: arrows, A / D, left stick or hold the mouse button" ), 0.5f * w, y + 9.0f, 21.0f, Paper, AlignE::CENTER, 0.4f );
    write( L( "Luftschlag: Leertaste, A oder rechte Maustaste        Geschossen wird von allein.", "Air strike: space, A or the right mouse button        Shooting goes by itself." ), 0.5f * w, y + 35.0f, 21.0f, Paper,
           AlignE::CENTER, 0.4f );
    if ( button( L( "Zurück", "Back" ), 0.5f * w - 160.0f, 612.0f, 320.0f, 52.0f, 0 ) || m_nav.m_back )
    {
        m_audio.play( SoundE::BACK );
        open( PageE::TITLE );
        m_focus = 3;
    }
}

void Game::drawPlay()
{
    const float   w = uiWidth(), s = uiScale();
    const LevelS &l = m_world.level();
    const bool    over = m_world.state() != StateE::RUNNING;

    // Red edges while the crowd is at the squad.
    if ( m_warn > 0.02f )
    {
        const Color edge = Fade( Red, 0.42f * m_warn * ( 0.75f + 0.25f * std::sin( 9.0f * m_clock ) ) );
        const int   d = int( 90.0f * s ), sw = GetScreenWidth(), sh = GetScreenHeight();
        DrawRectangleGradientH( 0, 0, d, sh, edge, Fade( Red, 0.0f ) );
        DrawRectangleGradientH( sw - d, 0, d, sh, Fade( Red, 0.0f ), edge );
        DrawRectangleGradientV( 0, sh - d, sw, d, Fade( Red, 0.0f ), edge );
    }

    // How far the column has melted.
    const float bw = std::min( 440.0f, w - 560.0f ), bx = 0.5f * ( w - bw );
    if ( !l.m_endless )
    {
        const float share = m_world.total() > 0 ? float( m_world.kills() ) / float( m_world.total() ) : 0.0f;
        panel( bx - 4.0f, 14.0f, bw + 8.0f, 30.0f, Fade( Ink, 0.75f ), 14.0f );
        if ( share < 0.995f ) panel( bx + share * bw, 18.0f, ( 1.0f - share ) * bw, 22.0f, Red, 10.0f );
        write( std::string( L( "noch ", "" ) ) + grouped( std::max( 0, m_world.total() - m_world.kills() ) ) + L( "", " left" ), 0.5f * w, 18.5f, 21.0f, WHITE, AlignE::CENTER, 0.8f );
    }
    else
    {
        write( grouped( m_world.kills() ), 0.5f * w, 8.0f, 42.0f, Gold, AlignE::CENTER );
        write( std::string( L( "Welle ", "Wave " ) ) + std::to_string( m_world.wave() ), 0.5f * w, 50.0f, 20.0f, Paper, AlignE::CENTER, 0.6f );
    }
    write( l.m_endless ? L( "Endlos", "Endless" ) : ( std::to_string( l.m_number ) + "  " + L( l.m_de, l.m_en ) ).c_str(), 22.0f, 14.0f, 25.0f, Paper, AlignE::LEFT, 0.8f );
    const float gw = textWidth( gradeName( int( l.m_grade ) ), 18.0f ) + 20.0f;
    panel( 21.0f, 45.0f, gw, 24.0f, gradeColor( int( l.m_grade ) ), 8.0f );
    write( gradeName( int( l.m_grade ) ), 21.0f + 0.5f * gw, 47.5f, 18.0f, WHITE, AlignE::CENTER, 0.5f );
    if ( !l.m_endless )
    {
        // What the squad would be worth now.
        const int stars = starsFor( l, m_world.count() );
        for ( int i = 0; i < 3; i++ ) star( w - 96.0f + 34.0f * float( i ), 34.0f, 14.0f, i < stars );
        write( grouped( l.m_par ), w - 116.0f, 23.0f, 20.0f, m_world.count() >= l.m_par ? Gold : Grey, AlignE::RIGHT, 0.8f );
    }

    // The air strike's dial.
    const Vector2 c{ ( w - 78.0f ) * s, 636.0f * s };
    const float   charge = m_world.strikeCharge();
    const bool    ready = charge >= 1.0f;
    const float   beat = ready ? 1.0f + 0.05f * std::sin( 7.0f * m_clock ) : 1.0f;
    DrawCircleV( c, 50.0f * s * beat, Fade( Ink, 0.75f ) );
    DrawRing( c, 38.0f * s * beat, 47.0f * s * beat, -90.0f, -90.0f + 360.0f * charge, 48, ready ? Gold : Blue );
    // A little bomb.
    DrawEllipse( int( c.x ), int( c.y + 4.0f * s ), 10.0f * s * beat, 17.0f * s * beat, ready ? Gold : Grey );
    DrawRectangleV( { c.x - 11.0f * s, c.y - 24.0f * s }, { 22.0f * s, 8.0f * s }, ready ? Gold : Grey );
    DrawRectangleV( { c.x - 3.0f * s, c.y - 24.0f * s }, { 6.0f * s, 14.0f * s }, ready ? Gold : Grey );
    if ( ready ) write( m_pad ? "A" : L( "Leertaste", "Space" ), w - 78.0f, 690.0f, 18.0f, Gold, AlignE::CENTER, 0.8f );

    if ( m_world.rapid() > 0.0f )
    {
        const float k = m_world.rapid() / 14.0f;
        write( L( "SCHNELLFEUER", "RAPID FIRE" ), 0.5f * w, 60.0f, 28.0f, Color{ 200, 130, 255, 255 }, AlignE::CENTER );
        panel( 0.5f * w - 110.0f, 94.0f, 220.0f, 10.0f, Fade( Ink, 0.7f ), 5.0f );
        panel( 0.5f * w - 110.0f, 94.0f, std::max( 10.0f, 220.0f * k ), 10.0f, Color{ 180, 90, 255, 255 }, 5.0f );
    }

    // The first levels explain themselves, one sentence at a time.
    std::string hint;
    const float t = m_world.time();
    if ( l.m_number == 1 && !over )
    {
        if ( t < 6.0f ) hint = m_pad ? L( "Nach links: Jedes blaue Tor bringt einen Kameraden.", "Go left: every blue gate brings a comrade." ) : L( "Pfeil links: Jedes blaue Tor bringt einen Kameraden.", "Left arrow: every blue gate brings a comrade." );
        else if ( t < 13.0f ) hint = L( "Nach rechts: Zerschieß die Sperre, dahinter warten die großen Tore.", "Go right: shoot the barrier down, the big gates wait behind it." );
        else if ( t < 20.0f ) hint = L( "Zurück in die Mitte, bevor die Roten da sind!", "Back to the middle before the reds are here!" );
        else if ( ready && t < 60.0f ) hint = m_pad ? L( "A: Luftschlag, wenn es eng wird.", "A: air strike when it gets tight." ) : L( "Leertaste: Luftschlag, wenn es eng wird.", "Space: air strike when it gets tight." );
    }
    else if ( l.m_number == 3 && t < 7.0f ) hint = L( "Dicke Brocken: Einer hält 25-mal so viel aus wie ein Kleiner.", "Big lads: one takes 25 times as much as a small one." );
    else if ( l.m_number == 4 && t < 7.0f ) hint = L( "Die Stahltüren lenken die Masse. Kugeln gehen nicht durch.", "The steel doors steer the crowd. Bullets do not pass." );
    else if ( l.m_number == 5 && t < 7.0f ) hint = L( "Zum Schluss kommt ein Riese. Heb dir den Luftschlag auf!", "A giant comes at the end. Save your air strike!" );
    else if ( l.m_number == 7 && t < 7.0f ) hint = L( "Rote Tore ziehen ab: kurz zur Seite treten.", "Red gates subtract: step aside for a moment." );
    else if ( l.m_number == 8 && t < 7.0f ) hint = L( "Lila Tore geben allen ein paar Sekunden Schnellfeuer.", "Purple gates give everybody some seconds of rapid fire." );
    else if ( l.m_number == 12 && t < 8.0f ) hint = L( "Türkise Tore: draufhalten, dann steigt ihr Wert.", "Turquoise gates: keep shooting and their value climbs." );
    if ( !hint.empty() )
    {
        const float hw = textWidth( hint, 25.0f ) + 56.0f;
        panel( 0.5f * ( w - hw ), 58.0f, hw, 46.0f, Fade( Ink, 0.8f ), 16.0f, Fade( Blue, 0.9f ) );
        write( hint, 0.5f * w, 68.0f, 25.0f, WHITE, AlignE::CENTER, 0.5f );
    }
    if ( m_pageTime < 2.4f && !over )
    {
        const float a = std::min( 1.0f, std::min( 4.0f * m_pageTime, 2.0f * ( 2.4f - m_pageTime ) ) );
        write( l.m_endless ? L( "Endlos", "Endless" ) : L( l.m_de, l.m_en ), 0.5f * w, 226.0f, 64.0f, Fade( WHITE, a ), AlignE::CENTER );
        if ( !l.m_endless ) write( grouped( m_world.total() ) + L( " kommen auf dich zu", " are coming for you" ), 0.5f * w, 298.0f, 28.0f, Fade( Gold, a ), AlignE::CENTER );
    }
    if ( over )
    {
        const float k = std::min( 1.0f, 3.0f * m_overTime );
        write( m_world.state() == StateE::WON ? L( "GESCHAFFT!", "DONE!" ) : L( "ÜBERRANNT", "OVERRUN" ), 0.5f * w, 250.0f, 60.0f + 40.0f * k, Fade( m_world.state() == StateE::WON ? Gold : Red, k ), AlignE::CENTER );
    }
    if ( m_page == PageE::PLAY && !over && !m_launch.m_hidden
         && ( IsKeyPressed( KEY_ESCAPE ) || IsKeyPressed( KEY_P ) || padPressed( GAMEPAD_BUTTON_MIDDLE_RIGHT ) || ( !IsWindowFocused() && m_pageTime > 1.0f && !m_launch.m_demo && !m_launch.m_driven ) ) )
    {
        m_page = PageE::PAUSE;
        m_pageTime = 0.0f;
        m_focus = 0;
        m_audio.play( SoundE::BACK );
        m_nav = NavS{};
    }
}

void Game::drawPause()
{
    const float w = uiWidth(), x = 0.5f * w - 190.0f;
    DrawRectangle( 0, 0, GetScreenWidth(), GetScreenHeight(), Fade( Ink, 0.6f ) );
    write( L( "Pause", "Paused" ), 0.5f * w, 170.0f, 64.0f, Paper, AlignE::CENTER );
    if ( m_nav.m_up ) m_focus = ( m_focus + 3 ) % 4;
    if ( m_nav.m_down ) m_focus = ( m_focus + 1 ) % 4;
    if ( m_nav.m_up || m_nav.m_down ) m_audio.play( SoundE::MOVE );
    const char *const items[] = { L( "Weiter", "Resume" ), L( "Neu starten", "Restart" ), L( "Optionen", "Options" ), L( "Aufgeben", "Give up" ) };
    int               chosen = -1;
    for ( int i = 0; i < 4; i++ )
    {
        if ( button( items[i], x, 270.0f + 66.0f * float( i ), 380.0f, 56.0f, i ) ) chosen = i;
    }
    if ( ( m_nav.m_back || ( padPressed( GAMEPAD_BUTTON_MIDDLE_RIGHT ) && !m_launch.m_hidden ) ) && m_pageTime > 0.12f ) chosen = 0;
    if ( chosen >= 0 ) m_audio.play( SoundE::OK );
    if ( chosen == 0 )
    {
        m_page = PageE::PLAY;
        m_pageTime = 3.0f;   // no title again
    }
    if ( chosen == 1 ) begin( LevelS( m_world.level().m_endless ? graded( endlessLevel(), m_world.level().m_grade ) : m_world.level() ) );
    if ( chosen == 2 )
    {
        m_from = PageE::PAUSE;
        m_page = PageE::OPTIONS;
        m_pageTime = 0.0f;
        m_focus = 0;
    }
    if ( chosen == 3 ) open( m_world.level().m_endless ? PageE::ENDLESS : PageE::LEVELS );
}

void Game::drawResult()
{
    const float   w = uiWidth(), x = 0.5f * w - 300.0f;
    const LevelS  l = m_world.level();
    const bool    won = m_world.state() == StateE::WON;
    DrawRectangle( 0, 0, GetScreenWidth(), GetScreenHeight(), Fade( Ink, std::min( 0.5f, 1.5f * m_pageTime ) ) );
    panel( x, 110.0f, 600.0f, 500.0f, Fade( Color{ 22, 28, 48, 255 }, 0.93f ), 22.0f, Fade( won ? Gold : l.m_endless ? Blue : Red, 0.8f ), 3.0f );
    write( won ? L( "Geschafft!", "Done!" ) : l.m_endless ? L( "Das war's", "That's it" ) : L( "Überrannt", "Overrun" ), 0.5f * w, 128.0f, 58.0f, won ? Gold : l.m_endless ? Paper : Red, AlignE::CENTER );
    write( ( l.m_endless ? std::string( L( "Endlos", "Endless" ) ) : std::to_string( l.m_number ) + "  " + L( l.m_de, l.m_en ) ) + "  –  " + gradeName( int( l.m_grade ) ), 0.5f * w, 192.0f, 23.0f, Grey, AlignE::CENTER, 0.4f );
    float y = 240.0f;
    if ( won )
    {
        // The stars land one after the other.
        for ( int i = 0; i < 3; i++ )
        {
            const float t = m_pageTime - 0.45f - 0.4f * float( i );
            const bool  there = i < m_starsNow && t > 0.0f;
            const float size = there ? 40.0f + 34.0f * std::max( 0.0f, 1.0f - 5.0f * t ) : 40.0f;
            star( 0.5f * w + 104.0f * float( i - 1 ), 278.0f - ( i == 1 ? 8.0f : 0.0f ), size, there );
            if ( there && m_starsShown <= i )
            {
                m_starsShown = i + 1;
                m_audio.play( SoundE::STAR, 1.0f, 1.0f + 0.12f * float( i ) );
                rumble( 0.2f, 0.4f, 0.15f );
            }
        }
        y = 336.0f;
    }
    auto line = [&]( const char *name, const std::string &value, Color c )
    {
        write( name, x + 60.0f, y, 25.0f, Paper, AlignE::LEFT, 0.3f );
        write( value, x + 540.0f, y, 25.0f, c, AlignE::RIGHT, 0.5f );
        y += 35.0f;
    };
    if ( won )
    {
        line( L( "Überlebende", "Survivors" ), grouped( m_world.count() ) + " / " + grouped( l.m_par ), Gold );
    }
    line( L( "Besiegte Gegner", "Enemies beaten" ), grouped( m_world.kills() ) + ( l.m_endless ? "" : " / " + grouped( m_world.total() ) ), Paper );
    line( L( "Größter Trupp", "Largest squad" ), grouped( m_world.best() ), Paper );
    line( L( "Zeit", "Time" ), clock( int( m_world.time() ) ), Paper );
    if ( l.m_endless ) line( L( "Welle", "Wave" ), std::to_string( m_world.wave() ), Paper );
    if ( m_record ) write( L( "Neuer Bestwert!", "New record!" ), 0.5f * w, y + 2.0f, 27.0f, Green, AlignE::CENTER );
    else if ( !won && !l.m_endless )
    {
        const char *tip = m_world.kills() < m_world.total() / 5 ? L( "Tipp: Sammle am Anfang links, bis die Roten auf halbem Weg sind.", "Tip: collect on the left until the reds are halfway." )
                          : m_settings.starsWon() > m_settings.starsSpent() ? L( "Tipp: Du hast noch Sterne frei für die Ausrüstung.", "Tip: you still have stars free for equipment." )
                                                                            : L( "Tipp: Die Sperre rechts lohnt sich, sobald sie in wenigen Sekunden fällt.", "Tip: the barrier pays as soon as it falls within a few seconds." );
        writeWrapped( tip, x + 60.0f, y + 8.0f, 21.0f, 480.0f, Gold );
    }
    const bool next = won && l.m_number < int( campaign().size() );
    const int  n = next ? 3 : 2;
    if ( m_nav.m_left || m_nav.m_up ) m_focus = ( m_focus + n - 1 ) % n;
    if ( m_nav.m_right || m_nav.m_down ) m_focus = ( m_focus + 1 ) % n;
    if ( m_nav.m_left || m_nav.m_right || m_nav.m_up || m_nav.m_down ) m_audio.play( SoundE::MOVE );
    const float bw = ( 540.0f - 12.0f * float( n - 1 ) ) / float( n );
    int         chosen = -1;
    for ( int i = 0; i < n; i++ )
    {
        const int   what = next ? i : i + 1;
        const char *text = what == 0 ? L( "Weiter", "Next" ) : what == 1 ? L( "Nochmal", "Again" ) : L( "Auswahl", "Levels" );
        if ( button( text, x + 30.0f + float( i ) * ( bw + 12.0f ), 536.0f, bw, 54.0f, i, 26.0f ) && m_pageTime > 0.4f ) chosen = what;
    }
    if ( m_nav.m_back && m_pageTime > 0.4f ) chosen = 2;
    if ( m_nav.m_other && m_pageTime > 0.4f ) chosen = 1;
    if ( chosen < 0 ) return;
    m_audio.play( SoundE::OK );
    if ( chosen == 0 )
    {
        m_level = l.m_number;
        begin( graded( campaign()[size_t( m_level )], l.m_grade ) );
    }
    else if ( chosen == 1 ) begin( graded( l.m_endless ? endlessLevel() : campaign()[size_t( l.m_number - 1 )], l.m_grade ) );
    else open( l.m_endless ? PageE::ENDLESS : PageE::LEVELS );
}

void Game::draw( float dt )
{
    uiFrame();
    ViewS v;
    v.m_width = GetRenderWidth();
    v.m_height = GetRenderHeight();
    v.m_time = m_clock;
    v.m_graphics = m_settings.m_graphics;
    v.m_shake = m_settings.m_shake != 0 && !m_scene;
    v.m_numbers = !m_scene;
    v.m_dt = dt;
    v.m_shot = m_launch.m_view ? m_launch.m_view : m_scene ? 1 : 0;
    m_renderer.draw( m_world, m_effects, v );
    if ( m_launch.m_view ) return;

    switch ( m_page )
    {
    case PageE::TITLE: drawTitle(); break;
    case PageE::LEVELS: drawLevels(); break;
    case PageE::ENDLESS: drawEndless(); break;
    case PageE::UPGRADES: drawUpgrades(); break;
    case PageE::OPTIONS: drawOptions(); break;
    case PageE::HELP: drawHelp(); break;
    case PageE::PLAY: drawPlay(); break;
    case PageE::PAUSE: drawPause(); break;
    case PageE::RESULT: drawResult(); break;
    }
    m_lastMouse = uiMouse();
    if ( m_settings.m_fps ) write( std::to_string( GetFPS() ) + " fps   " + std::to_string( m_world.enemies().size() ) + "   " + std::to_string( m_renderer.triangles() / 1000 ) + "k", 22.0f, 694.0f, 16.0f, Green );
}

// ------------------------------------------------------------------------------------------------------------ the loop

int Game::bench()
{
    // The computer plays; every frame waits for the graphics card, so the times are whole.
    std::vector<double> all, simulated;
    const double        begin = GetTime();
    size_t              crowd = 0;
    while ( GetTime() - begin < double( m_launch.m_bench ) && !WindowShouldClose() )
    {
        const double t0 = GetTime();
        update( 1.0f / 60.0f );
        const double t1 = GetTime();
        BeginDrawing();
        draw( 1.0f / 60.0f );
        rlDrawRenderBatchActive();
        unsigned char *pixel = rlReadScreenPixels( 1, 1 );   // waits until everything is drawn
        RL_FREE( pixel );
        EndDrawing();
        const double t2 = GetTime();
        crowd = std::max( crowd, m_world.enemies().size() );
        if ( t2 - begin < 0.5 ) continue;
        all.push_back( 1000.0 * ( t2 - t0 ) );
        simulated.push_back( 1000.0 * ( t1 - t0 ) );
        if ( m_page == PageE::RESULT ) break;
    }
    if ( all.empty() ) return 1;
    double sum = 0.0, sim = 0.0;
    for ( double v : all ) sum += v;
    for ( double v : simulated ) sim += v;
    std::sort( all.begin(), all.end() );
    std::printf( "bench level %d graphics %d %dx%d: %zu frames, mean %.2f ms (rules %.2f), p95 %.2f, p99 %.2f, worst %.2f, crowd up to %zu, %d k triangles at the end\n", m_launch.m_level, m_settings.m_graphics,
                 GetRenderWidth(), GetRenderHeight(), all.size(), sum / double( all.size() ), sim / double( all.size() ), all[all.size() * 95 / 100], all[all.size() * 99 / 100], all.back(), crowd,
                 m_renderer.triangles() / 1000 );
    return 0;
}

int Game::run()
{
    int                  bytes = 0;
    const unsigned char *font = embeddedAsset( "Barlow-SemiBold.ttf", &bytes );
    uiInit( font, bytes );
    if ( !m_renderer.init( font, bytes ) ) return 3;
    m_audio.init( assetsDir() + "/music" );
    if ( !m_launch.m_sounds.empty() )
    {
        m_audio.write( m_launch.m_sounds );
        return 0;
    }
    rumbleInit();
    if ( m_launch.m_grade >= 0 ) m_settings.m_grade = m_launch.m_grade;
    applyOptions();
    m_level = m_settings.open( int( campaign().size() ) ) - 1;
    beginScene();

    const GradeE grade = GradeE( m_settings.m_grade );
    if ( m_launch.m_endless || m_launch.m_level > 0 )
    {
        m_level = m_launch.m_endless ? -1 : std::min( m_launch.m_level, int( campaign().size() ) ) - 1;
        begin( graded( m_launch.m_endless ? endlessLevel() : campaign()[size_t( m_level )], grade ) );
        for ( float t = 0.0f; t < m_launch.m_skip; t += 1.0f / 60.0f )
        {
            m_world.step( 1.0f / 60.0f, m_bot.play( m_world, 1.0f / 60.0f ) );
            if ( t > m_launch.m_skip - 1.5f )
            {
                m_effects.take( m_world );
                m_effects.update( 1.0f / 60.0f );
            }
            m_world.events().clear();
        }
        m_pageTime = m_launch.m_skip;
    }
    const std::string &p = m_launch.m_page;
    if ( p == "levels" ) open( PageE::LEVELS );
    if ( p == "endless" ) open( PageE::ENDLESS );
    if ( p == "upgrades" ) open( PageE::UPGRADES );
    if ( p == "options" ) open( PageE::OPTIONS );
    if ( p == "help" ) open( PageE::HELP );
    if ( p == "pause" ) m_page = PageE::PAUSE;
    if ( p == "result" ) finish();
    if ( m_launch.m_bench > 0.0f )
    {
        const int code = bench();
        m_audio.shutdown();
        rumbleShutdown();
        return code;
    }

    int   shot = 0;
    float told = -1.0f;
    PageE toldPage = PageE::HELP;
    float nextShot = m_launch.m_shotAt;
    while ( !m_quit && !WindowShouldClose() )
    {
        // A test run takes even steps, so the same call gives the same picture.
        const float dt = m_launch.m_hidden ? 1.0f / 60.0f : std::min( GetFrameTime(), 0.1f );
        update( dt );
        if ( m_launch.m_driven && ( m_clock - told > 0.2f || toldPage != m_page ) )
        {
            // What tools/drive.py goes by.
            static const char *const Pages[] = { "title", "levels", "endless", "upgrades", "options", "help", "play", "pause", "result" };
            std::printf( "%.2f page=%s focus=%d grade=%d level=%d x=%.2f count=%d kills=%d state=%d charge=%.2f stars=%d time=%.2f lanes=%.1f/%.1f/%.1f music=%s\n", m_clock, Pages[int( m_page )], m_focus, m_settings.m_grade,
                         m_scene ? 0 : m_world.level().m_number, m_world.squadX(), m_world.count(), m_world.kills(), int( m_world.state() ), m_world.strikeCharge(), m_settings.starsWon(), m_world.time(),
                         m_renderer.laneAt( 0.2f ), m_renderer.laneAt( 0.5f ), m_renderer.laneAt( 0.8f ), m_audio.playing() );
            std::fflush( stdout );
            told = m_clock;
            toldPage = m_page;
        }
        BeginDrawing();
        draw( dt );
        if ( !m_launch.m_screenshot.empty() && m_clock >= nextShot )
        {
            rlDrawRenderBatchActive();
            std::string name = m_launch.m_screenshot;
            if ( m_launch.m_shots > 1 )
            {
                char number[16];
                std::snprintf( number, sizeof number, "_%02d", shot );
                name.insert( name.rfind( '.' ), number );
            }
            unsigned char *pixels = rlReadScreenPixels( GetRenderWidth(), GetRenderHeight() );
            const Image    image{ pixels, GetRenderWidth(), GetRenderHeight(), 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
            ExportImage( image, name.c_str() );
            RL_FREE( pixels );
            nextShot += m_launch.m_shotEvery;
            if ( ++shot >= m_launch.m_shots ) m_quit = true;
        }
        EndDrawing();
        if ( m_launch.m_quitAfter > 0.0f && m_clock > m_launch.m_quitAfter ) m_quit = true;
    }
    if ( !m_launch.m_hidden ) save();
    m_audio.shutdown();
    rumbleShutdown();
    uiShutdown();
    return 0;
}

} // namespace headcount
