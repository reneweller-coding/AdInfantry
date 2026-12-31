/**
 * @file Game.cpp
 * @brief The pages, the input and the course of a level; see Game.h.
 * @author Rene Weller
 */
#include "Game.h"

#include "Assets.h"
#include "Deeds.h"
#include "Film.h"
#include "Lang.h"
#include "Platform.h"
#include "Rumble.h"
#include "Texts.h"
#include "Ui.h"

#include <raylib.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace adinfantry
{

namespace
{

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

/// @return what a stick says after its dead zone, -1..1
float bent( float x )
{
    return std::fabs( x ) > 0.16f ? std::copysign( std::min( 1.0f, ( std::fabs( x ) - 0.16f ) / 0.72f ), x ) : 0.0f;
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
    n.m_back = IsKeyPressed( KEY_ESCAPE ) || IsKeyPressed( KEY_BACK ) || IsKeyPressed( KEY_BACKSPACE ) || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_RIGHT );
    n.m_prev = IsKeyPressed( KEY_Q ) || padPressed( GAMEPAD_BUTTON_LEFT_TRIGGER_1 );
    n.m_next = IsKeyPressed( KEY_E ) || padPressed( GAMEPAD_BUTTON_RIGHT_TRIGGER_1 );
    n.m_other = IsKeyPressed( KEY_R ) || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_UP );
    n.m_team = IsKeyPressed( KEY_T ) || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_LEFT );
    if ( pad() >= 0 && ( std::fabs( stick.x ) > 0.5f || std::fabs( stick.y ) > 0.5f || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_DOWN ) || padPressed( GAMEPAD_BUTTON_LEFT_FACE_DOWN )
                         || padPressed( GAMEPAD_BUTTON_LEFT_FACE_UP ) || padPressed( GAMEPAD_BUTTON_LEFT_FACE_LEFT ) || padPressed( GAMEPAD_BUTTON_LEFT_FACE_RIGHT ) ) )
    {
        m_pad = true;
    }
    if ( GetKeyPressed() != 0 || IsKeyDown( KEY_LEFT ) || IsKeyDown( KEY_RIGHT ) || IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) ) m_pad = false;
    return n;
}

Rectangle Game::strikeSpot( int player ) const
{
    // The dial's middle and radius in units; for fingers it is larger, and of two players each has one.
    if ( !m_touch ) return { uiWidth() - 78.0f, 636.0f, 50.0f, 50.0f };
    const float r = 66.0f;
    return { m_world.players() > 1 && player == 0 ? r + 34.0f : uiWidth() - r - 34.0f, 720.0f - r - 32.0f, r, r };
}

void Game::readFingers()
{
    // Everything that touches the screen now; a computer's mouse is one finger.
    struct TouchS
    {
        int     m_id;
        Vector2 m_at;
    };
    std::vector<TouchS> now;
    if ( onAndroid() )
    {
        for ( int i = 0; i < GetTouchPointCount(); i++ ) now.push_back( { GetTouchPointId( i ), GetTouchPosition( i ) } );
    }
    else if ( IsMouseButtonDown( MOUSE_BUTTON_LEFT ) ) now.push_back( { 0, GetMousePosition() } );

    m_pauseTap = false;
    for ( bool &tap : m_strikeTap ) tap = false;
    std::erase_if( m_fingers, [&]( const FingerS &f ) { return std::none_of( now.begin(), now.end(), [&]( const TouchS &t ) { return t.m_id == f.m_id; } ); } );
    const bool plays = m_page == PageE::PLAY && !m_scene;
    if ( !plays ) for ( bool &going : m_going ) going = false;
    const int   players = m_world.players();
    const float mm = screenDpi() / 25.4f;   // pixels
    for ( const TouchS &t : now )
    {
        auto       f = std::find_if( m_fingers.begin(), m_fingers.end(), [&]( const FingerS &a ) { return a.m_id == t.m_id; } );
        const bool fresh = f == m_fingers.end();
        if ( fresh ) f = m_fingers.insert( m_fingers.end(), FingerS{ t.m_id } );
        f->m_at = t.m_at;
        if ( !plays )
        {
            f->m_player = -1;
            continue;
        }
        if ( fresh )
        {
            // The buttons take a finger for themselves, and they are easy to hit.
            const Vector2 u{ ( t.m_at.x - uiLeft() ) / uiScale(), t.m_at.y / uiScale() };
            if ( u.x < 100.0f && u.y < 92.0f )
            {
                m_pauseTap = f->m_taken = true;
                continue;
            }
            for ( int p = 0; p < players && !f->m_taken; p++ )
            {
                const Rectangle c = strikeSpot( p );
                if ( std::hypot( u.x - c.x, u.y - c.y ) > 1.4f * c.width ) continue;
                m_strikeTap[p] = f->m_taken = true;
            }
        }
        if ( f->m_taken ) continue;
        if ( f->m_player < 0 )
        {
            // A new hand on the squad: where the finger lands does not matter, only where it goes.
            f->m_player = players > 1 && t.m_at.x > 0.5f * float( GetScreenWidth() ) ? 1 : 0;
            f->m_from = t.m_at.x;
            f->m_lane = m_world.squad( f->m_player ).m_x;
            for ( FingerS &o : m_fingers ) if ( &o != &*f && o.m_player == f->m_player ) o.m_taken = true;
        }
        // 24 millimetres lead from the middle to the wall; beyond it the finger takes the squad along at once when it turns.
        const float way = ( t.m_at.x - f->m_from ) / mm * ( SquadReach / 24.0f ), to = std::min( std::max( f->m_lane + way, -SquadReach ), SquadReach );
        f->m_lane = to - way;
        if ( std::fabs( to - m_goal[f->m_player] ) > 0.01f || fresh ) m_going[f->m_player] = std::fabs( way ) > 0.05f || m_going[f->m_player];
        m_goal[f->m_player] = to;
    }
    // Lifted, the finger lets the squad finish its way.
    for ( int p = 0; p < players; p++ ) if ( m_going[p] && std::fabs( m_world.squad( p ).m_x - m_goal[p] ) < 0.04f && now.empty() ) m_going[p] = false;
}

void Game::readPlay( InputS out[MaxPlayers] )
{
    readKeys( out );
    if ( !m_touch ) return;
    for ( int p = 0; p < m_world.players(); p++ )
    {
        out[p].m_strike = out[p].m_strike || m_strikeTap[p];
        if ( out[p].m_move != 0.0f || !m_going[p] ) continue;
        out[p].m_hasTarget = true;
        out[p].m_target = m_goal[p];
    }
}

void Game::readKeys( InputS out[MaxPlayers] )
{
    auto key = []( int a, int b ) { return ( IsKeyDown( b ) ? 1.0f : 0.0f ) - ( IsKeyDown( a ) ? 1.0f : 0.0f ); };
    if ( m_world.players() == 1 )
    {
        InputS &in = out[0];
        in.m_move = std::min( std::max( key( KEY_LEFT, KEY_RIGHT ) + key( KEY_A, KEY_D ), -1.0f ), 1.0f );
        if ( padDown( GAMEPAD_BUTTON_LEFT_FACE_LEFT ) ) in.m_move = -1.0f;
        if ( padDown( GAMEPAD_BUTTON_LEFT_FACE_RIGHT ) ) in.m_move = 1.0f;
        const float x = bent( padStick().x );
        if ( x != 0.0f ) in.m_move = x;
        if ( !m_touch && in.m_move == 0.0f && IsMouseButtonDown( MOUSE_BUTTON_LEFT ) )
        {
            in.m_hasTarget = true;
            in.m_target = m_renderer.laneAt( GetMousePosition().x / float( std::max( 1, GetScreenWidth() ) ) );
        }
        in.m_strike = IsKeyPressed( KEY_SPACE ) || IsKeyPressed( KEY_ENTER ) || IsKeyPressed( KEY_UP ) || ( !m_touch && IsMouseButtonPressed( MOUSE_BUTTON_RIGHT ) )   // a second finger is raylib's right button
                      || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_DOWN ) || padPressed( GAMEPAD_BUTTON_RIGHT_FACE_LEFT ) || padPressed( GAMEPAD_BUTTON_RIGHT_TRIGGER_1 )
                      || padPressed( GAMEPAD_BUTTON_RIGHT_TRIGGER_2 );
        return;
    }

    // Two at one device: A / D and the arrows; a single gamepad is shared, one stick each; two pads: one each.
    out[0].m_move = key( KEY_A, KEY_D );
    out[1].m_move = key( KEY_LEFT, KEY_RIGHT );
    out[0].m_strike = IsKeyPressed( KEY_SPACE ) || IsKeyPressed( KEY_W );
    out[1].m_strike = IsKeyPressed( KEY_ENTER ) || IsKeyPressed( KEY_UP ) || IsKeyPressed( KEY_KP_ENTER );
    int pads[4], n = 0;
    for ( int i = 0; i < 4; i++ ) if ( IsGamepadAvailable( i ) ) pads[n++] = i;
    for ( int p = 0; p < MaxPlayers && n > 0; p++ )
    {
        const bool  own = n > 1;
        const int   g = own ? pads[p] : pads[0];
        const float x = bent( GetGamepadAxisMovement( g, own || p == 0 ? GAMEPAD_AXIS_LEFT_X : GAMEPAD_AXIS_RIGHT_X ) );
        if ( x != 0.0f ) out[p].m_move = x;
        if ( own || p == 0 )
        {
            if ( IsGamepadButtonDown( g, GAMEPAD_BUTTON_LEFT_FACE_LEFT ) ) out[p].m_move = -1.0f;
            if ( IsGamepadButtonDown( g, GAMEPAD_BUTTON_LEFT_FACE_RIGHT ) ) out[p].m_move = 1.0f;
            if ( IsGamepadButtonPressed( g, GAMEPAD_BUTTON_LEFT_TRIGGER_1 ) || IsGamepadButtonPressed( g, GAMEPAD_BUTTON_LEFT_TRIGGER_2 ) ) out[p].m_strike = true;
        }
        if ( own || p == 1 )
        {
            if ( IsGamepadButtonPressed( g, GAMEPAD_BUTTON_RIGHT_TRIGGER_1 ) || IsGamepadButtonPressed( g, GAMEPAD_BUTTON_RIGHT_TRIGGER_2 )
                 || IsGamepadButtonPressed( g, GAMEPAD_BUTTON_RIGHT_FACE_DOWN ) ) out[p].m_strike = true;
        }
    }
}

int Game::day() const
{
    return m_launch.m_today ? m_launch.m_today : today();
}

// ---------------------------------------------------------------------------------------------------- pages and levels

void Game::open( PageE page )
{
    m_page = page;
    m_pageTime = 0.0f;
    m_focus = 0;
    m_click = false;
    if ( page == PageE::LEVELS ) m_focus = std::max( 0, std::min( m_level, m_settings.open( int( campaign().size() ) ) - 1 ) );
    if ( page == PageE::ROUTE ) m_focus = 1;
    if ( page == PageE::TITLE || page == PageE::LEVELS || page == PageE::ENDLESS || page == PageE::DAILY || page == PageE::MARCH )
    {
        countGame();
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
    // The daily run is the same for everybody: seed and world from the date, no equipment.
    // A march's stage that is begun again is the same one, too.
    countGame();
    m_scene = false;
    m_counted = false;
    m_base = level;
    const unsigned seed = level.m_day ? unsigned( level.m_day ) : level.m_stage ? m_settings.m_march.m_seed * 11u + unsigned( level.m_stage ) : unsigned( m_clock * 1000.0f ) + 1u;
    m_world.start( level, level.m_day ? UpgradesS{} : m_settings.upgrades(), seed, m_settings.m_players );
    m_met = 0;
    m_metTime = 0.0f;
    for ( int p = 0; p < MaxPlayers; p++ ) m_bots[p] = Bot( SkillE::GOOD, 7u + unsigned( p ), p );
    m_effects.clear();
    m_renderer.cut();
    m_overTime = 0.0f;
    m_slow = 1.0f;
    m_warn = 0.0f;
    m_wave = 0.0f;
    m_starsShown = 0;
    m_page = PageE::PLAY;
    m_pageTime = 0.0f;
    if ( m_launch.m_count > 0 ) for ( int p = 0; p < m_world.players(); p++ ) m_world.setCount( p && m_launch.m_count2 ? m_launch.m_count2 : m_launch.m_count, p );
    for ( size_t i = 0; i < m_launch.m_give.size(); i++ )
    {
        const int card = std::atoi( m_launch.m_give.c_str() + i );
        if ( card >= 0 && card < Cards ) m_world.take( CardE( card ) );
        while ( i < m_launch.m_give.size() && m_launch.m_give[i] != ',' ) i++;
    }
    m_world.events().clear();
    m_audio.play( SoundE::HORN, 0.7f );
}

void Game::beginDaily( int day )
{
    m_level = -2;
    begin( graded( dailyLevel( day ), GradeE::NORMAL, m_settings.m_players ) );
}

void Game::again()
{
    begin( LevelS( m_base ) );
}

void Game::finish()
{
    const LevelS &l = m_world.level();
    const int     g = int( l.m_grade ), p = m_world.players() - 1;
    countGame();
    m_record = false;
    m_starsNow = m_starsHad = 0;
    PageE next = PageE::RESULT;
    if ( l.m_stage )
    {
        // The survivors go on, or the march is over.
        MarchS &m = m_settings.m_march;
        arrive( m, m_world );
        if ( m_world.state() == StateE::WON && m.m_stage <= Stages )
        {
            m_settings.keepMarch( m );
            next = PageE::ROUTE;
        }
        else
        {
            if ( m_world.state() != StateE::WON ) for ( PackS &pack : m.m_pack ) pack.m_soldiers = 0;
            m_record = m_settings.m_marches[p][g].m_kills > 0;
            m_record = m_settings.keepMarch( m ) && m_record;
            m_marched = m;
            m = MarchS{};
        }
    }
    else if ( l.m_endless )
    {
        RunS run;
        run.m_kills = m_world.kills();
        run.m_time = int( m_world.time() );
        run.m_wave = m_world.wave();
        RunS &best = m_settings.m_endless[p][g];
        if ( l.m_day )
        {
            const int before = m_settings.day( l.m_day, p + 1 ).m_kills;
            if ( own() && m_world.kills() > 0 && m_settings.day( l.m_day, 1 ).m_kills + m_settings.day( l.m_day, 2 ).m_kills == 0 ) m_settings.m_stat[int( StatE::DAYS )] = std::max( m_settings.m_stat[int( StatE::DAYS )], (long long)m_settings.m_days.size() ) + 1;
            m_record = m_settings.keepDay( l.m_day, p + 1, run ) && before > 0;
        }
        else if ( run.m_kills > best.m_kills )
        {
            m_record = best.m_kills > 0;
            best = run;
        }
    }
    else if ( m_world.state() == StateE::WON )
    {
        const size_t i = size_t( l.m_number - 1 );
        m_starsNow = m_world.stars();
        m_starsHad = m_settings.m_stars[i][g];
        m_settings.m_stars[i][g] |= m_starsNow;
        m_record = m_settings.m_bestCount[i][g] > 0 && m_world.count() > m_settings.m_bestCount[i][g];
        m_settings.m_bestCount[i][g] = std::max( m_settings.m_bestCount[i][g], m_world.count() );
    }
    if ( own() ) tellDeeds( m_settings );
    save();
    m_page = next;
    m_pageTime = 0.0f;
    m_focus = next == PageE::ROUTE ? 1 : 0;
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
    case 3:
        turn( m_settings.m_graphics, 0, 3 );
        m_governor.start( m_settings.m_auto );
        break;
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
    else if ( m_touch ) readFingers();
    if ( IsKeyPressed( KEY_F11 ) && !m_launch.m_hidden && !onAndroid() ) toggleFullscreen();
    if ( IsKeyPressed( KEY_F3 ) && !m_launch.m_hidden ) m_settings.m_fps = !m_settings.m_fps;

    // The world: the player's, or the scene behind the menus.
    // An endless game given up stands still behind its result.
    const bool over = m_world.state() != StateE::RUNNING;
    const bool running = m_page == PageE::PLAY || m_page == PageE::CARDS || ( ( m_page == PageE::RESULT || m_page == PageE::ROUTE ) && over ) || ( m_scene && m_page != PageE::PAUSE );
    m_wave = std::max( 0.0f, m_wave - dt );
    if ( running )
    {
        InputS     in[MaxPlayers];
        const bool plays = m_scene || m_launch.m_demo;   // the computer
        if ( plays )
        {
            for ( int p = 0; p < m_world.players(); p++ ) in[p] = m_bots[p].play( m_world, dt );
            if ( !m_world.offer().empty() && ( m_scene || m_launch.m_page != "cards" ) ) m_world.choose( m_bots[0].pick( m_world ) );
        }
        else if ( m_page == PageE::PLAY && !m_launch.m_hidden ) readPlay( in );
        const StateE before = m_world.state();
        m_world.step( dt * m_slow, in[0], in[1] );
        m_effects.take( m_world );
        if ( !m_scene )
        {
            m_audio.take( m_world );
            m_audio.warn( m_world );
            for ( const EventS &e : m_world.events() )
            {
                switch ( e.m_type )
                {
                case EventE::BARRIER_BREAK: rumble( 0.7f, 0.6f, 0.35f ); break;
                case EventE::BOSS_STOMP: rumble( 1.0f, 0.5f, 0.4f ); break;
                case EventE::BOSS_DEAD: rumble( 1.0f, 1.0f, 0.8f ); break;
                case EventE::LOSS: rumble( 0.25f, 0.35f, 0.1f ); break;
                case EventE::ROCK: rumble( 0.9f, 0.4f, 0.3f ); break;
                case EventE::WAVE: m_wave = 2.2f; break;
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
                    for ( int p = 0; p < m_world.players(); p++ ) m_effects.confetti( m_world.squad( p ).m_x );
                }
            }
            if ( m_page == PageE::PLAY && m_overTime > 1.7f ) finish();
        }
        if ( !m_scene && m_page == PageE::PLAY && !m_world.offer().empty() )
        {
            m_page = PageE::CARDS;
            m_pageTime = 0.0f;
            m_focus = 1;
            m_audio.play( SoundE::CARD );
        }
        const bool danger = m_world.state() == StateE::RUNNING && m_world.front() < 5.0f;
        m_warn += ( ( danger && !m_scene ? 1.0f : 0.0f ) - m_warn ) * std::min( 1.0f, 5.0f * dt );
    }

    lookForDeeds( dt );

    // The first giant of every kind introduces himself.
    if ( !m_scene && m_page == PageE::PLAY && m_world.state() == StateE::RUNNING )
    {
        m_metTime -= dt;
        for ( const BossS &b : m_world.bosses() )
        {
            if ( b.m_s > 72.0f || m_metTime > 0.0f || m_met >> int( b.m_kind ) & 1u ) continue;
            m_met |= 1u << int( b.m_kind );
            m_metKind = b.m_kind;
            m_metTime = 6.0f;
        }
    }

    // Sound around it.
    float crowd = 0.0f;
    if ( !m_scene && ( m_page == PageE::PLAY || m_page == PageE::CARDS ) && !m_world.enemies().empty() ) crowd = std::min( 1.0f, 0.25f + 8.0f / ( 6.0f + std::max( 0.0f, m_world.front() ) ) );
    bool boss = false;
    for ( const BossS &b : m_world.bosses() ) boss = boss || b.m_s < 75.0f;
    if ( m_scene ) m_audio.mood( MoodE::MENU );
    else if ( m_page == PageE::RESULT || m_page == PageE::ROUTE || m_world.state() != StateE::RUNNING ) m_audio.mood( MoodE::SILENT );
    else m_audio.mood( boss ? MoodE::BOSS : int( m_world.level().m_theme ) % 2 ? MoodE::BATTLE_B : MoodE::BATTLE_A );
    m_audio.update( dt, crowd );
    rumbleUpdate( dt );
}

// ------------------------------------------------------------------------------------------------------------ drawing

bool Game::button( const std::string &text, float x, float y, float w, float h, int index, float size )
{
    const Vector2 m = uiMouse();
    const float   more = m_touch ? 4.0f : 0.0f;   // a finger may miss a little
    const bool    over = m.x >= x - more && m.x < x + w + more && m.y >= y - more && m.y < y + h + more;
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

bool Game::backTap( const std::string &text )
{
    if ( !m_touch ) return false;
    const float   w = std::max( 150.0f, textWidth( text, 24.0f ) + 44.0f );
    const Vector2 m = uiMouse();
    panel( 24.0f, 652.0f, w, 54.0f, Fade( Color{ 24, 30, 50, 255 }, 0.9f ), 12.0f, Fade( Paper, 0.3f ), 1.5f );
    write( text, 24.0f + 0.5f * w, 667.0f, 24.0f, Paper, AlignE::CENTER, 0.4f );
    return !m_launch.m_hidden && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) && m.x < 34.0f + w && m.y > 644.0f;
}

void Game::drawTitle()
{
    const float w = uiWidth();
    DrawRectangleGradientH( -int( uiLeft() ), 0, int( 0.62f * float( GetScreenWidth() ) ), GetScreenHeight(), Fade( Ink, 0.82f ), Fade( Ink, 0.0f ) );
    const float swing = 3.0f * std::sin( 1.4f * m_clock );
    // AD on a yellow label like the ones on advertisements (tools/art.py draws the same for the shops).
    const float label = textWidth( "AD", 100.0f ) + 36.0f;
    panel( 64.0f, 78.0f + swing, label, 102.0f, Color{ 255, 200, 40, 255 }, 20.0f, Ink, 7.0f );
    write( "AD", 64.0f + 0.5f * label, 78.0f + swing, 100.0f, Ink, AlignE::CENTER, 0.0f );
    write( "INFANTRY", 64.0f + label + 14.0f, 70.0f - swing, 118.0f, Blue );
    write( L( "Du kennst die Werbung. Das hier ist das Spiel.", "You've seen the ad. This is the game." ), 70.0f, 192.0f, 25.0f, Paper, AlignE::LEFT, 0.8f );
    const char *const items[] = { L( "Feldzug", "Campaign" ), L( "Durchmarsch", "The march" ), L( "Endlos", "Endless" ), L( "Tageslauf", "Daily run" ), L( "Ausrüstung", "Equipment" ), L( "Erfolge", "Achievements" ),
                                  L( "So geht's", "How to play" ), L( "Optionen", "Options" ), L( "Beenden", "Quit" ) };
    const int         n = m_touch ? 8 : 9;   // a phone's app is left by the system's own button
    // For fingers two columns of large buttons.
    const float bw = m_touch ? 300.0f : 330.0f, bh = m_touch ? 84.0f : 42.0f, step = m_touch ? 94.0f : 47.5f;
    if ( m_nav.m_up ) m_focus = ( m_focus + n - 1 ) % n;
    if ( m_nav.m_down ) m_focus = ( m_focus + 1 ) % n;
    if ( m_nav.m_up || m_nav.m_down ) m_audio.play( SoundE::MOVE );
    int chosen = -1;
    for ( int i = 0; i < n; i++ )
    {
        const float x = 66.0f + ( m_touch ? ( bw + 14.0f ) * float( i / 4 ) : 0.0f ), y = ( m_touch ? 266.0f : 240.0f ) + step * float( m_touch ? i % 4 : i );
        if ( button( items[i], x, y, bw, bh, i, m_touch ? 31.0f : 26.0f ) ) chosen = i;
        // What waits there.
        std::string note;
        bool        news = false;
        if ( i == 1 && m_settings.m_march.m_stage > 0 )
        {
            note = std::string( L( "Etappe ", "stage " ) ) + std::to_string( m_settings.m_march.m_stage ) + L( " wartet", " waits" );
            news = true;
        }
        if ( i == 3 )
        {
            const RunS done = m_settings.day( day(), m_settings.m_players );
            note = done.m_kills ? L( "Welle ", "Wave " ) + std::to_string( done.m_wave ) : std::string( L( "heute offen", "open today" ) );
            news = !done.m_kills;
        }
        if ( i == 5 )
        {
            int won = 0;
            for ( int d = 0; d < Deeds; d++ ) won += deedDone( DeedE( d ), m_settings ) ? 1 : 0;
            note = std::to_string( won ) + " / " + std::to_string( Deeds );
        }
        if ( note.empty() ) continue;
        if ( m_touch ) write( note, x + 0.5f * bw, y + bh - 21.0f, 17.0f, news ? Gold : Paper, AlignE::CENTER, 0.5f );
        else write( note, x + bw + 16.0f, y + 10.0f, 20.0f, news ? Gold : Paper, AlignE::LEFT, 0.7f );
    }
    if ( chosen >= 0 ) m_audio.play( SoundE::OK );
    m_from = PageE::TITLE;
    static const PageE Pages[] = { PageE::LEVELS, PageE::MARCH, PageE::ENDLESS, PageE::DAILY, PageE::UPGRADES, PageE::DEEDS, PageE::HELP, PageE::OPTIONS };
    if ( chosen == 6 ) m_helpPage = 0;
    if ( chosen >= 0 && chosen < 8 ) open( Pages[chosen] );
    if ( chosen == 8 ) m_quit = true;
    if ( onAndroid() && m_nav.m_back && m_pageTime > 0.3f )
    {
        save();
        toBackground();
    }
    star( w - 150.0f, 48.0f, 17.0f, true );
    write( std::to_string( m_settings.starsWon() ), w - 124.0f, 31.0f, 34.0f, Gold );
    write( std::string( "Version " ) + ADINFANTRY_VERSION, w - 24.0f, 690.0f, 16.0f, Fade( Paper, 0.6f ), AlignE::RIGHT, 0.5f );
}

void Game::drawGrades( float y )
{
    // Three tabs; Q and E or the shoulder buttons change them from anywhere on the page.
    const float w = uiWidth(), tab = 190.0f, x0 = 0.5f * w - 1.5f * tab - 8.0f, more = m_touch ? 10.0f : 0.0f;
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
        if ( !m_launch.m_hidden && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) && m.x >= x && m.x < x + tab && m.y >= y - more && m.y < y + 42.0f + more && !on )
        {
            m_settings.m_grade = g;
            m_audio.play( SoundE::MOVE );
        }
    }
    if ( m_touch && !m_pad ) return;
    write( m_pad ? "LB" : "Q", x0 - 16.0f, y + 11.0f, 20.0f, Grey, AlignE::RIGHT, 0.5f );
    write( m_pad ? "RB" : "E", x0 + 3.0f * tab + 32.0f, y + 11.0f, 20.0f, Grey, AlignE::LEFT, 0.5f );
}

void Game::drawTeam()
{
    // Alone or with two: T, the X button or a click.
    const std::string text = m_settings.m_players > 1 ? L( "zu zweit", "two players" ) : L( "allein", "one player" );
    const float       x = 24.0f, y = 28.0f, tw = 184.0f, more = m_touch ? 20.0f : 0.0f;
    const Vector2     m = uiMouse();
    const bool        over = !m_launch.m_hidden && m.x >= x - more && m.x < x + tw + more && m.y >= y - more && m.y < y + 40.0f + more;
    panel( x, y, tw, 40.0f, m_settings.m_players > 1 ? Green : Fade( Color{ 24, 30, 50, 255 }, 0.86f ), 12.0f, over ? Paper : Fade( Paper, 0.25f ), over ? 2.5f : 1.5f );
    for ( int p = 0; p < m_settings.m_players; p++ )
    {
        const Vector2 c{ ( x + 20.0f + 13.0f * float( p ) ) * uiScale(), ( y + 21.0f ) * uiScale() };
        DrawCircleV( c, 9.0f * uiScale(), Color{ 250, 200, 160, 255 } );
        DrawCircleSector( { c.x, c.y - uiScale() }, 11.0f * uiScale(), 180.0f, 360.0f, 20, p ? Color{ 24, 120, 50, 255 } : Blue );
    }
    write( text, x + 0.5f * ( tw + 14.0f ), y + 9.0f, 21.0f, WHITE, AlignE::CENTER, 0.5f );
    if ( m_pad || !m_touch ) write( m_pad ? "X" : "T", x + tw + 10.0f, y + 10.0f, 20.0f, Grey, AlignE::LEFT, 0.5f );
    if ( m_nav.m_team || ( over && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) ) )
    {
        m_settings.m_players = 3 - m_settings.m_players;
        m_audio.play( SoundE::MOVE, 1.0f, m_settings.m_players > 1 ? 1.3f : 0.9f );
    }
}

void Game::drawLevels()
{
    const float w = uiWidth();
    veil( Fade( Ink, 0.66f ) );
    write( L( "Feldzug", "Campaign" ), 0.5f * w, 22.0f, 46.0f, Paper, AlignE::CENTER );
    star( w - 150.0f, 48.0f, 15.0f, true );
    write( std::to_string( m_settings.starsWon() ), w - 126.0f, 32.0f, 30.0f, Gold );
    drawGrades( 80.0f );
    drawTeam();
    const auto &all = campaign();
    const int   n = int( all.size() ), unlocked = m_settings.open( n ), g = m_settings.m_grade;
    if ( m_nav.m_left ) m_focus = std::max( 0, m_focus - 1 );
    if ( m_nav.m_right ) m_focus = std::min( n - 1, m_focus + 1 );
    if ( m_nav.m_up && m_focus >= 5 ) m_focus -= 5;
    if ( m_nav.m_down && m_focus + 5 < n ) m_focus += 5;
    if ( m_nav.m_left || m_nav.m_right || m_nav.m_up || m_nav.m_down ) m_audio.play( SoundE::MOVE );
    const float   tw = std::min( 214.0f, ( w - 120.0f ) / 5.0f - 12.0f ), th = 104.0f, x0 = 0.5f * w - 2.5f * ( tw + 12.0f ) + 6.0f, y0 = 142.0f;
    const Vector2 m = uiMouse();
    const bool    moved = std::fabs( m.x - m_lastMouse.x ) + std::fabs( m.y - m_lastMouse.y ) > 0.5f;
    int           start = -1;
    for ( int i = 0; i < n; i++ )
    {
        const LevelS &l = all[size_t( i )];
        const float   x = x0 + float( i % 5 ) * ( tw + 12.0f ), y = y0 + float( i / 5 ) * ( th + 11.0f );
        const bool    over = m.x >= x && m.x < x + tw && m.y >= y && m.y < y + th && !m_launch.m_hidden;
        if ( over && moved ) m_focus = i;
        const bool on = m_focus == i, locked = i >= unlocked;
        Color      c = themeColor( l.m_theme );
        if ( locked ) c = Color{ 44, 48, 62, 255 };
        panel( x, y, tw, th, Fade( c, locked ? 0.75f : on ? 1.0f : 0.72f ), 14.0f, on ? Paper : Fade( Paper, 0.14f ), on ? 3.5f : 1.5f );
        write( std::to_string( i + 1 ), x + 12.0f, y + 6.0f, 32.0f, locked ? Grey : Paper );
        const char *name = L( l.m_de, l.m_en );
        write( locked ? L( "gesperrt", "locked" ) : name, x + 13.0f, y + 41.0f, std::min( 21.0f, 21.0f * ( tw - 24.0f ) / textWidth( name, 21.0f ) ), locked ? Grey : Paper, AlignE::LEFT, 0.6f );
        if ( locked ) continue;
        for ( int s = 0; s < 3; s++ ) star( x + 26.0f + 27.0f * float( s ), y + 83.0f, 10.5f, m_settings.m_stars[i][g] >> s & 1 );
        // Which of the grades are won.
        for ( int k = 0; k < Grades; k++ )
        {
            DrawCircleV( { ( x + tw - 52.0f + 18.0f * float( k ) ) * uiScale(), ( y + 83.0f ) * uiScale() }, 6.0f * uiScale(), m_settings.m_stars[i][k] > 0 ? gradeColor( k ) : Fade( Ink, 0.5f ) );
        }
        if ( over && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) ) start = i;
    }
    if ( m_nav.m_ok && m_pageTime > 0.12f )
    {
        if ( m_focus < unlocked ) start = m_focus;
        else m_audio.play( SoundE::BACK );
    }
    const LevelS l = graded( all[size_t( m_focus )], GradeE( g ), m_settings.m_players );
    std::string  info = std::string( themeName( l.m_theme ) ) + "  –  ";
    int          heads = 0;
    for ( const SegmentS &s : l.m_column ) heads += s.m_count + s.m_brutes + s.m_shields + s.m_runners + s.m_barrels + ( s.m_boss ? 1 : 0 );
    info += grouped( heads ) + " " + L( "Gegner", "enemies" );
    if ( m_focus < unlocked )
    {
        if ( m_settings.m_bestCount[m_focus][g] > 0 ) info += std::string( "  –  " ) + L( "Bestwert ", "best " ) + grouped( m_settings.m_bestCount[m_focus][g] ) + L( " Überlebende", " survivors" );
        // What the three stars ask for.
        const std::string tasks[3] = { L( "Sieg", "victory" ), lossText( l ), taskText( l ) };
        float             width = 0.0f;
        for ( const std::string &t : tasks ) width += textWidth( t, 21.0f ) + 58.0f;
        float x = 0.5f * ( w - width ) + 14.0f;
        for ( int s = 0; s < 3; s++ )
        {
            const bool have = m_settings.m_stars[m_focus][g] >> s & 1;
            star( x + 8.0f, 654.0f, 10.0f, have );
            write( tasks[s], x + 25.0f, 643.0f, 21.0f, have ? Gold : Paper, AlignE::LEFT, 0.6f );
            x += textWidth( tasks[s], 21.0f ) + 58.0f;
        }
    }
    write( info, 0.5f * w, 611.0f, 21.0f, Paper, AlignE::CENTER, 0.7f );
    if ( m_pad || !m_touch )
        drawHints( m_pad ? L( "A  Los      B  Zurück      LB / RB  Schwierigkeit      X  Zu zweit", "A  Go      B  Back      LB / RB  Difficulty      X  Two players" )
                         : L( "Enter  Los      Esc  Zurück      Q / E  Schwierigkeit      T  Zu zweit", "Enter  Go      Esc  Back      Q / E  Difficulty      T  Two players" ) );
    if ( start >= 0 )
    {
        m_level = start;
        save();
        m_audio.play( SoundE::OK );
        begin( graded( all[size_t( start )], GradeE( g ), m_settings.m_players ) );
        return;
    }
    if ( backTap( L( "Zurück", "Back" ) ) || m_nav.m_back )
    {
        m_audio.play( SoundE::BACK );
        save();
        open( PageE::TITLE );
    }
}

void Game::drawEndless()
{
    const float w = uiWidth(), x = 0.5f * w - 330.0f;
    veil( Fade( Ink, 0.6f ) );
    write( L( "Endlos", "Endless" ), 0.5f * w, 48.0f, 54.0f, Paper, AlignE::CENTER );
    drawGrades( 124.0f );
    drawTeam();
    const int g = m_settings.m_grade;
    panel( x, 190.0f, 660.0f, 300.0f, Fade( Color{ 24, 30, 50, 255 }, 0.86f ), 16.0f, Fade( Paper, 0.16f ) );
    writeWrapped( L( "Welle auf Welle, jede zäher als die vorige. Nach jeder besiegten Welle wählst du eine von drei Karten und baust dir deinen Trupp.",
                     "Wave after wave, each tougher than the last. After every beaten wave you choose one of three cards and build your squad." ),
                  x + 30.0f, 210.0f, 23.0f, 600.0f, Paper );
    write( m_settings.m_players > 1 ? L( "Euer Bestwert", "Your best together" ) : L( "Dein Bestwert", "Your best" ), x + 30.0f, 318.0f, 22.0f, Grey, AlignE::LEFT, 0.0f );
    const RunS &best = m_settings.m_endless[m_settings.m_players - 1][g];
    if ( best.m_kills > 0 )
    {
        write( grouped( best.m_kills ) + " " + L( "Gegner", "enemies" ), x + 30.0f, 344.0f, 40.0f, Gold );
        write( std::string( L( "Welle ", "Wave " ) ) + std::to_string( best.m_wave ) + "  –  " + clockText( best.m_time ), x + 30.0f, 396.0f, 24.0f, Paper, AlignE::LEFT, 0.4f );
    }
    else write( L( "noch keiner", "none yet" ), x + 30.0f, 346.0f, 34.0f, Paper );
    if ( m_settings.m_old[g].m_kills > 0 && m_settings.m_players == 1 )
    {
        write( std::string( L( "In Version 0.1, ohne Karten: ", "In version 0.1, without cards: " ) ) + grouped( m_settings.m_old[g].m_kills ) + L( " Gegner, Welle ", " enemies, wave " ) + std::to_string( m_settings.m_old[g].m_wave ), x + 30.0f,
               446.0f, 19.0f, Grey, AlignE::LEFT, 0.0f );
    }
    if ( m_nav.m_up || m_nav.m_down )
    {
        m_focus = 1 - m_focus;
        m_audio.play( SoundE::MOVE );
    }
    const bool go = button( L( "Los", "Go" ), x, 512.0f, 660.0f, 62.0f, 0, 32.0f );
    const bool back = button( L( "Zurück", "Back" ), x, 586.0f, 660.0f, 50.0f, 1, 25.0f );
    if ( go )
    {
        m_level = -1;
        save();
        m_audio.play( SoundE::OK );
        begin( graded( endlessLevel(), GradeE( g ), m_settings.m_players ) );
    }
    else if ( back || m_nav.m_back )
    {
        m_level = 0;
        m_audio.play( SoundE::BACK );
        save();
        open( PageE::TITLE );
        m_focus = 2;
    }
}

void Game::drawDaily()
{
    const float  w = uiWidth(), x = 0.5f * w - 440.0f;
    const int    now = day(), p = m_settings.m_players;
    const LevelS l = dailyLevel( now );
    veil( Fade( Ink, 0.66f ) );
    write( L( "Tageslauf", "Daily run" ), 0.5f * w, 34.0f, 54.0f, Paper, AlignE::CENTER );
    write( dayText( now ) + "  –  " + themeName( l.m_theme ) + ( l.m_doors ? L( " mit Stahltüren", " with steel doors" ) : "" ), 0.5f * w, 100.0f, 25.0f, Gold, AlignE::CENTER, 0.6f );
    drawTeam();

    // Today's special rules on the left, the last days on the right.
    const float hw = 520.0f;
    panel( x, 146.0f, hw, 378.0f, Fade( Color{ 24, 30, 50, 255 }, 0.86f ), 16.0f, Fade( Paper, 0.16f ) );
    writeWrapped( L( "Jeden Tag eine neue Strecke, für alle dieselbe: gleiche Wellen, gleiche Tore, gleiche Karten, ohne Ausrüstung.",
                     "A new course every day, the same for everybody: same waves, same gates, same cards, no equipment." ),
                  x + 26.0f, 164.0f, 21.0f, hw - 52.0f, Paper );
    float y = 262.0f;
    for ( int m = 0; m < Mods; m++ )
    {
        if ( !( l.m_mods >> m & 1u ) ) continue;
        panel( x + 26.0f, y, hw - 52.0f, 68.0f, Fade( Color{ 150, 70, 230, 255 }, 0.4f ), 12.0f );
        write( modName( m ), x + 42.0f, y + 8.0f, 24.0f, Gold, AlignE::LEFT, 0.6f );
        write( modText( m ), x + 42.0f, y + 38.0f, std::min( 18.0f, 18.0f * ( hw - 84.0f ) / textWidth( modText( m ), 18.0f ) ), Paper, AlignE::LEFT, 0.2f );
        y += 78.0f;
    }
    const RunS best = m_settings.day( now, p );
    write( p > 1 ? L( "Heute zu zweit", "Together today" ) : L( "Heute", "Today" ), x + 26.0f, 428.0f, 21.0f, Grey, AlignE::LEFT, 0.0f );
    if ( best.m_kills )
    {
        write( std::string( L( "Welle ", "Wave " ) ) + std::to_string( best.m_wave ), x + 26.0f, 452.0f, 38.0f, Gold );
        write( grouped( best.m_kills ) + L( " Gegner  –  ", " enemies  –  " ) + clockText( best.m_time ), x + 210.0f, 465.0f, 22.0f, Paper, AlignE::LEFT, 0.4f );
    }
    else write( L( "noch nicht gelaufen", "not run yet" ), x + 26.0f, 454.0f, 32.0f, Paper );

    const float rx = x + hw + 16.0f, rw = 880.0f - hw - 16.0f;
    panel( rx, 146.0f, rw, 378.0f, Fade( Color{ 24, 30, 50, 255 }, 0.86f ), 16.0f, Fade( Paper, 0.16f ) );
    write( L( "Die letzten Tage", "The last days" ), rx + 24.0f, 162.0f, 23.0f, Paper, AlignE::LEFT, 0.4f );
    int rows = 0;
    for ( const DayS &d : m_settings.m_days )
    {
        const RunS &r = d.m_best[p - 1];
        if ( d.m_day == now || r.m_kills == 0 || rows >= 8 ) continue;
        const float ry = 204.0f + 38.0f * float( rows++ );
        write( dayText( d.m_day ), rx + 24.0f, ry, 19.0f, Grey, AlignE::LEFT, 0.0f );
        write( std::to_string( r.m_wave ), rx + 186.0f, ry - 2.0f, 23.0f, Gold, AlignE::RIGHT, 0.4f );
        write( grouped( r.m_kills ), rx + rw - 24.0f, ry, 19.0f, Paper, AlignE::RIGHT, 0.0f );
    }
    if ( rows == 0 ) writeWrapped( L( "Hier stehen bald deine Läufe der letzten Tage.", "Your runs of the last days will stand here." ), rx + 24.0f, 208.0f, 19.0f, rw - 48.0f, Grey );

    // With a result there is something to pass on.
    const int n = best.m_kills ? 3 : 2;
    if ( m_nav.m_up || m_nav.m_left ) m_focus = ( m_focus + n - 1 ) % n;
    if ( m_nav.m_down || m_nav.m_right ) m_focus = ( m_focus + 1 ) % n;
    if ( m_nav.m_up || m_nav.m_down || m_nav.m_left || m_nav.m_right ) m_audio.play( SoundE::MOVE );
    const bool go = button( L( "Los", "Go" ), x, 542.0f, 880.0f, 60.0f, 0, 32.0f );
    if ( n == 3 && button( L( "Ergebnis kopieren", "Copy the result" ), x, 612.0f, 435.0f, 50.0f, 1, 25.0f ) ) copyDay( now );
    const bool back = button( L( "Zurück", "Back" ), n == 3 ? x + 445.0f : x, 612.0f, n == 3 ? 435.0f : 880.0f, 50.0f, n - 1, 25.0f );
    if ( go )
    {
        save();
        m_audio.play( SoundE::OK );
        beginDaily( now );
    }
    else if ( back || m_nav.m_back )
    {
        m_level = 0;
        m_audio.play( SoundE::BACK );
        save();
        open( PageE::TITLE );
        m_focus = 3;
    }
}

void Game::drawCards()
{
    const float w = uiWidth(), cw = 270.0f, ch = 372.0f, gap = 26.0f, x0 = 0.5f * w - 1.5f * cw - gap, y0 = 196.0f;
    veil( Fade( Ink, std::min( 0.62f, 2.5f * m_pageTime ) ) );
    write( std::string( L( "Welle ", "Wave " ) ) + std::to_string( m_world.wave() - 1 ) + L( " geschafft!", " beaten!" ), 0.5f * w, 66.0f, 54.0f, Gold, AlignE::CENTER );
    write( L( "Wähle eine Karte", "Choose a card" ), 0.5f * w, 132.0f, 27.0f, Paper, AlignE::CENTER, 0.6f );
    const std::vector<CardE> offer = m_world.offer();
    const int                n = int( offer.size() );
    if ( n == 0 )
    {
        m_page = PageE::PLAY;
        m_pageTime = 3.0f;
        return;
    }
    if ( m_nav.m_left || m_nav.m_up ) m_focus = ( m_focus + n - 1 ) % n;
    if ( m_nav.m_right || m_nav.m_down ) m_focus = ( m_focus + 1 ) % n;
    if ( m_nav.m_left || m_nav.m_right || m_nav.m_up || m_nav.m_down ) m_audio.play( SoundE::MOVE );
    const Vector2 m = uiMouse();
    const bool    moved = std::fabs( m.x - m_lastMouse.x ) + std::fabs( m.y - m_lastMouse.y ) > 0.5f;
    // A moment's pause, so a thumb still on the air strike does not choose.
    const bool ready = m_pageTime > 0.55f;
    int        chosen = m_nav.m_ok && ready ? m_focus : -1;
    for ( int i = 0; i < n; i++ )
    {
        const CardE card = offer[size_t( i )];
        // They fly in one after the other.
        const float t = std::min( 1.0f, std::max( 0.0f, ( m_pageTime - 0.08f * float( i ) ) * 4.0f ) ), in = 1.0f - ( 1.0f - t ) * ( 1.0f - t );
        const float x = x0 + float( i ) * ( cw + gap );
        const bool  over = !m_launch.m_hidden && m.x >= x && m.x < x + cw && m.y >= y0 && m.y < y0 + ch;
        if ( over && moved && m_focus != i )
        {
            m_focus = i;
            m_audio.play( SoundE::MOVE, 0.6f );
        }
        const bool  on = m_focus == i;
        const float y = y0 + 500.0f * ( 1.0f - in ) - ( on ? 12.0f + 2.0f * std::sin( 4.0f * m_clock ) : 0.0f );
        panel( x, y, cw, ch, Color{ 30, 36, 58, 255 }, 20.0f, on ? Gold : Fade( Paper, 0.3f ), on ? 5.0f : 2.0f );
        panel( x + 14.0f, y + 14.0f, cw - 28.0f, 150.0f, cardColor( card ), 14.0f );
        cardIcon( card, x + 0.5f * cw, y + 89.0f, 58.0f );
        const float size = std::min( 29.0f, 29.0f * ( cw - 36.0f ) / textWidth( cardName( card ), 29.0f ) );
        write( cardName( card ), x + 0.5f * cw, y + 176.0f, size, on ? Gold : Paper, AlignE::CENTER, 0.6f );
        writeWrapped( cardText( card ), x + 22.0f, y + 220.0f, 20.0f, cw - 44.0f, Paper );
        // How many of them are taken and possible.
        const int most = cardMax( card ), have = m_world.card( card );
        if ( most <= 8 )
        {
            for ( int k = 0; k < most; k++ ) DrawCircleV( { ( x + 0.5f * cw + ( float( k ) - 0.5f * float( most - 1 ) ) * 20.0f ) * uiScale(), ( y + 335.0f ) * uiScale() }, 6.5f * uiScale(), k < have ? Gold : k == have ? Fade( Gold, 0.45f ) : Fade( Paper, 0.18f ) );
        }
        if ( !m_pad && !m_touch ) write( std::to_string( i + 1 ), x + 0.5f * cw, y0 + ch + 16.0f, 24.0f, on ? Gold : Grey, AlignE::CENTER, 0.6f );
        if ( !m_launch.m_hidden && ready )
        {
            if ( over && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) ) chosen = i;
            if ( IsKeyPressed( KEY_ONE + i ) || IsKeyPressed( KEY_KP_1 + i ) ) chosen = i;
        }
    }
    if ( m_nav.m_back && ready && !m_launch.m_hidden )
    {
        // The choice waits behind the pause.
        m_page = PageE::PAUSE;
        m_pageTime = 0.0f;
        m_focus = 0;
        m_nav = NavS{};
        return;
    }
    drawHints( m_pad ? L( "Steuerkreuz  Wählen      A  Nehmen", "D-pad  Choose      A  Take" ) : m_touch ? L( "Tippe auf eine Karte", "Tap a card" ) : L( "Pfeile  Wählen      Enter oder 1, 2, 3  Nehmen", "Arrows  Choose      Enter or 1, 2, 3  Take" ) );
    if ( chosen < 0 ) return;
    m_world.choose( chosen );
    m_effects.take( m_world );
    m_world.events().clear();
    m_audio.play( SoundE::STAR );
    m_page = PageE::PLAY;
    m_pageTime = 3.0f;
    m_nav = NavS{};
}

void Game::drawUpgrades()
{
    const float w = uiWidth(), x = 0.5f * w - 430.0f;
    veil( Fade( Ink, 0.7f ) );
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
        m_focus = 4;
    }
}

void Game::drawOptions()
{
    const float w = uiWidth(), x = 0.5f * w - 330.0f;
    veil( Fade( Ink, 0.7f ) );
    write( L( "Optionen", "Options" ), 0.5f * w, 30.0f, 46.0f, Paper, AlignE::CENTER );
    const char *const yes = L( "an", "on" ), *const no = L( "aus", "off" );
    const char *const graphics[] = { L( "niedrig", "low" ), L( "mittel", "medium" ), L( "hoch", "high" ), L( "automatisch", "automatic" ) };
    const std::string values[8] = { std::to_string( m_settings.m_music ), std::to_string( m_settings.m_sound ), L( "Deutsch", "English" ), graphics[m_settings.m_graphics],
                                    IsWindowState( FLAG_BORDERLESS_WINDOWED_MODE ) ? yes : no, m_settings.m_shake ? yes : no, m_settings.m_rumble ? yes : no, m_settings.m_fps ? yes : no };
    const char *const names[8] = { L( "Musik", "Music" ), L( "Geräusche", "Sounds" ), L( "Sprache", "Language" ), L( "Grafik", "Graphics" ), L( "Vollbild (F11)", "Full screen (F11)" ),
                                   L( "Kamera wackelt", "Camera shake" ), m_touch ? L( "Vibrieren", "Vibration" ) : L( "Gamepad rüttelt", "Gamepad rumble" ),
                                   m_touch ? L( "Bildrate zeigen", "Show frame rate" ) : L( "Bildrate zeigen (F3)", "Show frame rate (F3)" ) };
    const int gone = m_touch ? 4 : -1;   // a phone's app always fills the screen
    if ( m_nav.m_up ) m_focus = ( m_focus + ( m_focus - 1 == gone ? 7 : 8 ) ) % 9;
    if ( m_nav.m_down ) m_focus = ( m_focus + ( m_focus + 1 == gone ? 2 : 1 ) ) % 9;
    if ( m_nav.m_up || m_nav.m_down ) m_audio.play( SoundE::MOVE );
    int         row = -1, by = 0;
    float       y = 100.0f;
    const float step = m_touch ? 69.0f : 60.0f, high = step - 8.0f, in = 0.5f * high - 14.0f;
    for ( int i = 0; i < 8; i++ )
    {
        if ( i == gone ) continue;
        if ( button( "", x, y, 660.0f, high, i ) )
        {
            row = i;
            // The left half of the value turns it down.
            by = !m_nav.m_ok && uiMouse().x < x + 520.0f && uiMouse().x > x + 380.0f ? -1 : 1;
        }
        write( names[i], x + 22.0f, y + in, 26.0f, Paper, AlignE::LEFT, 0.5f );
        write( "<", x + 400.0f, y + in, 26.0f, Grey, AlignE::CENTER, 0.4f );
        write( values[i], x + 515.0f, y + in, 26.0f, Gold, AlignE::CENTER, 0.6f );
        write( ">", x + 630.0f, y + in, 26.0f, Grey, AlignE::CENTER, 0.4f );
        if ( m_focus == i && ( m_nav.m_left || m_nav.m_right ) )
        {
            row = i;
            by = m_nav.m_right ? 1 : -1;
        }
        y += step;
    }
    const bool back = button( L( "Zurück", "Back" ), x, y + 10.0f, 660.0f, high, 8 );
    if ( row >= 0 )
    {
        // Enter on the last step starts over.
        if ( m_nav.m_ok && row == 3 && m_settings.m_graphics == 3 ) m_settings.m_graphics = -1;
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
            m_focus = 7;
        }
    }
}

void Game::drawHelp()
{
    const float w = uiWidth(), x = 0.5f * w - 440.0f;
    veil( Fade( Ink, 0.74f ) );
    constexpr int     Sheets = 4;
    const char *const titles[Sheets] = { L( "So geht's", "How to play" ), L( "Besondere Gegner", "Special enemies" ), L( "Tore, Sterne, zu zweit", "Gates, stars, two players" ), L( "Riesen und Durchmarsch", "Giants and the march" ) };
    write( titles[m_helpPage], 0.5f * w, 26.0f, 46.0f, Paper, AlignE::CENTER );
    struct LineS
    {
        const char *m_sign;
        Color       m_color;
        const char *m_text;
        int         m_card = -1;   ///< its picture instead of a sign
    };
    const Color  steel{ 120, 126, 140, 255 }, purple{ 160, 60, 240, 255 }, orange{ 226, 96, 30, 255 };
    const LineS pages[Sheets][5] = {
        { { "+1", Blue, L( "Links laufen blaue Tore auf dich zu. Jedes bringt neue Kameraden, solange du dort stehst.", "Blue gates run towards you on the left. Each brings new comrades while you stand there." ) },
          { "666", steel, L( "Rechts steht eine Sperre. Schieß sie auf null, dann kommen die großen gelben Tore.", "A barrier stands on the right. Shoot it down to zero and the big yellow gates come." ) },
          { "!", Red, L( "In der Mitte kommt die rote Masse. Wer dich berührt, nimmt so viele Kameraden mit, wie er Leben hat.", "The red crowd comes down the middle. Whoever touches you takes as many comrades as they have hit points." ) },
          { ">>", purple, L( "Lila: Schnellfeuer. Rot mit Minus: lieber ausweichen. Türkis: beschießen, dann steigt der Wert.", "Purple: rapid fire. Red with a minus: better dodge. Turquoise: shoot it and its value climbs." ) },
          { "x10", Gold, L( "Zehn Kameraden werden ein Feldwebel, zehn Feldwebel ein Panzerläufer. Helme: Rot 1, Orange 4, Schwarz 16, Gold 64, Kristall 256 Leben.",
                            "Ten comrades become a sergeant, ten sergeants an armoured trooper. Helmets: red 1, orange 4, black 16, gold 64, crystal 256 hit points." ) } },
        { { "10x", steel, L( "Schildträger: Der Schild hält zehnmal so viel aus wie sein Träger. Bomben, Fässer, Flammen und Scharfschützen gehen daran vorbei.",
                             "Shield bearers: the shield withstands ten times as much as its bearer. Bombs, barrels, flames and sharpshooters ignore it." ) },
          { "!!!", Color{ 230, 180, 20, 255 }, L( "Ausbrecher mit gelbem Hemd rennen durch die Seitenkanäle und packen dich von der Seite. Stell dich ihnen kurz entgegen.",
                                                  "Runners in yellow shirts dash down the side channels and grab you from the flank. Turn to face them for a moment." ) },
          { "", orange, L( "Fassträger: Schießt du einen im Gedränge ab, reißt sein Pulver ein großes Loch. Kommt er bei dir an, trifft es dich.",
                           "Barrel carriers: shoot one down in the thick of it and its powder tears a big hole. If it reaches you, it hits you." ), int( CardE::POWDER ) },
          { "O", Red, L( "Riesen sind die zähesten Gegner, und jeder kämpft anders. Mehr dazu auf der letzten Seite.", "Giants are the toughest enemies, and each fights in his own way. More on the last page." ) },
          { "x25", Color{ 110, 30, 30, 255 }, L( "Dicke Brocken halten 25-mal so viel aus wie ein Kleiner. Heb dir für sie und für Riesen den Luftschlag auf.",
                                                 "Big lads take 25 times as much as a small one. Save the air strike for them and for giants." ) } },
        { { "1|2", Blue, L( "Doppeltore: Nur eines von beiden zählt. Außen an der Wand oder innen am Rand – du entscheidest.", "Double gates: only one of the two counts. Outside at the wall or inside at the edge – you decide." ) },
          { "", Color{ 30, 150, 160, 255 }, L( "Scharfschütze: durchschlägt ganze Reihen und trifft zuerst die Großen. Flammenwerfer: verbrennt, was nah ist.",
                                               "Sharpshooter: goes through whole rows, the big ones first. Flamethrower: burns what is close." ), int( CardE::SNIPER ) },
          { "", Green, L( "Sanitäter: holt Gefallene nach und nach zurück. Von jeder Sorte passen vier in den Trupp.", "Medic: brings the fallen back bit by bit. A squad has room for four of each kind." ), int( CardE::MEDIC ) },
          { "*", Gold, L( "Drei Sterne je Level: für den Sieg, für wenige Gefallene und für die Aufgabe des Levels. Sie zählen auch einzeln.",
                          "Three stars per level: for the victory, for few fallen and for the level's own task. Each counts on its own." ) },
          { "2", Color{ 40, 160, 70, 255 }, m_touch ? L( "Zu zweit (Knopf oben links in der Auswahl): Blau steuert auf der linken Bildhälfte, Grün auf der rechten. Jeder hat seinen Knopf für den Luftschlag.",
                                                         "Two players (button at the top left of the level page): blue steers on the left half of the screen, green on the right. Each has a button for the air strike." )
                                              : L( "Zu zweit (Taste T in der Auswahl): Blau hat A / D und Leertaste, Grün die Pfeile und Enter. Am Gamepad jeder einen Stick.",
                                               "Two players (key T on the level page): blue has A / D and space, green the arrows and enter. On a gamepad one stick each." ) } },
        { { "1", Color{ 128, 116, 104, 255 }, L( "Steinriese: wirft Felsen auf deinen Trupp. Der rote Kreis am Boden zeigt, wo der Stein einschlägt: weg da!", "Stone giant: throws rocks at your squad. The red circle on the ground shows where one will land: get away!" ) },
          { "2", Color{ 206, 142, 70, 255 }, L( "Sandriese: taucht ab, dann trifft ihn nichts. Der wandernde Hügel zeigt, wo er wieder hochkommt.", "Sand giant: dives, and nothing hits him then. The moving mound shows where he will come up." ) },
          { "3", Color{ 96, 162, 220, 255 }, L( "Eisriese: friert die Tore einer Seite ein. Schieß das Eis herunter, bevor du hindurchläufst, sonst bringen sie nichts.",
                                                "Ice giant: freezes the gates of one side. Shoot the ice off before you go through or they bring nothing." ) },
          { "4", Color{ 200, 70, 30, 255 }, L( "Feuerriese: legt eine brennende Spur über die Bahn. Geh zur Seite – und lass die Roten hindurchlaufen, sie verbrennen auch.",
                                               "Fire giant: lays a burning trail along the lane. Step aside – and let the reds walk through it, they burn as well." ) },
          { "1-5", Green, L( "Durchmarsch: fünf Etappen mit demselben Trupp. Wer fällt, fehlt in der nächsten. Dazwischen wählst du einen von drei Wegen.",
                             "The march: five stages with the same squad. Whoever falls is missing in the next. In between you choose one of three ways." ) } } };
    float y = 98.0f;
    for ( const LineS &l : pages[m_helpPage] )
    {
        panel( x, y, 880.0f, 78.0f, Fade( Color{ 24, 30, 50, 255 }, 0.86f ), 14.0f, Fade( Paper, 0.12f ), 1.5f );
        panel( x + 12.0f, y + 12.0f, 104.0f, 54.0f, l.m_color, 10.0f );
        if ( l.m_card >= 0 ) cardIcon( CardE( l.m_card ), x + 64.0f, y + 40.0f, 21.0f );
        else if ( l.m_sign[0] == '*' ) for ( int i = 0; i < 3; i++ ) star( x + 34.0f + 30.0f * float( i ), y + 40.0f, 13.0f, true );
        else write( l.m_sign, x + 64.0f, y + 20.0f, 36.0f, WHITE, AlignE::CENTER );
        // One line stands in the middle of its box, two fill it.
        writeWrapped( l.m_text, x + 136.0f, textWidth( l.m_text, 21.0f ) <= 726.0f ? y + 27.0f : y + 13.0f, 21.0f, 726.0f, Paper );
        y += 86.0f;
    }
    panel( x, y + 2.0f, 880.0f, 64.0f, Fade( Blue, 0.35f ), 14.0f );
    write( m_touch ? L( "Laufen: mit dem Finger irgendwo auf dem Bild nach links oder rechts ziehen", "Move: drag a finger left or right anywhere on the screen" )
                   : L( "Laufen: Pfeile, A / D, linker Stick oder Maustaste halten", "Move: arrows, A / D, left stick or hold the mouse button" ), 0.5f * w, y + 9.0f, 21.0f, Paper, AlignE::CENTER, 0.4f );
    write( m_touch ? L( "Luftschlag: auf die Bombe tippen        Geschossen wird von allein.", "Air strike: tap the bomb        Shooting goes by itself." )
                   : L( "Luftschlag: Leertaste, A oder rechte Maustaste        Geschossen wird von allein.", "Air strike: space, A or the right mouse button        Shooting goes by itself." ), 0.5f * w, y + 35.0f, 21.0f, Paper,
           AlignE::CENTER, 0.4f );
    int turn = 0;
    if ( m_nav.m_left && m_helpPage > 0 ) turn = -1;
    if ( m_nav.m_right && m_helpPage < Sheets - 1 ) turn = 1;
    if ( m_nav.m_up || m_nav.m_down ) m_focus = 1 - m_focus;
    const std::string more = m_helpPage < Sheets - 1 ? L( "Weiter", "More" ) : L( "Von vorn", "From the start" );
    if ( button( more + "  " + std::to_string( m_helpPage + 1 ) + " / " + std::to_string( Sheets ), 0.5f * w - 330.0f, 612.0f, 320.0f, 52.0f, 0 ) ) turn = m_helpPage < Sheets - 1 ? 1 : 1 - Sheets;
    if ( button( L( "Zurück", "Back" ), 0.5f * w + 10.0f, 612.0f, 320.0f, 52.0f, 1 ) || m_nav.m_back )
    {
        m_audio.play( SoundE::BACK );
        open( PageE::TITLE );
        m_focus = 6;
        return;
    }
    if ( turn )
    {
        m_helpPage += turn;
        m_pageTime = 0.0f;
        m_audio.play( SoundE::MOVE );
    }
}

void Game::drawTasks( float x, float y, float size, bool right )
{
    // The stars' tasks and how they stand: right-aligned in the display, left-aligned on the result page.
    const LevelS &l = m_world.level();
    const TallyS &t = m_world.tally();
    const int     stars = m_world.stars(), have = m_world.progress();
    const bool    over = m_world.state() != StateE::RUNNING;
    std::string   task;
    switch ( l.m_task.m_type )
    {
    case TaskE::NO_STRIKE: task = have ? L( "Luftschlag benutzt", "air strike used" ) : L( "ohne Luftschlag", "no air strike" ); break;
    case TaskE::RUNNERS: task = std::string( L( "durchgelassen ", "let through " ) ) + taskValue( l, have ) + " / " + taskValue( l, l.m_goal ); break;
    default:
    {
        static const char *const De[] = { "Zeit ", "Trupp ", "Sperren ", "Pulver ", "Riese ", "", "", "Ein Fass " };
        static const char *const En[] = { "time ", "squad ", "barriers ", "powder ", "giant ", "", "", "one barrel " };
        task = std::string( L( De[int( l.m_task.m_type )], En[int( l.m_task.m_type )] ) ) + taskValue( l, have ) + " / " + taskValue( l, l.m_goal );
    }
    }
    const std::string lines[2] = { std::string( L( "gefallen ", "fallen " ) ) + grouped( t.m_fallen ) + " / " + grouped( l.m_lossLimit ), task };
    for ( int i = 0; i < 2; i++ )
    {
        const bool good = stars & ( i ? STAR_TASK : STAR_LOSSES );
        const bool limit = i == 0 || taskIsLimit( l.m_task.m_type );   // gone for good once it is passed
        const float at = y + 1.32f * size * float( i );
        star( right ? x - 0.45f * size : x + 0.45f * size, at + 0.5f * size, 0.5f * size, good );
        write( lines[i], right ? x - 1.25f * size : x + 1.25f * size, at - 0.02f * size, size, good ? Gold : limit || over ? Color{ 255, 130, 110, 255 } : Paper, right ? AlignE::RIGHT : AlignE::LEFT, 0.8f );
    }
}

void Game::drawRunners()
{
    // Runners in a side channel: a sign at that edge of the picture until they are gone.
    float nearest[2] = { 200.0f, 200.0f };
    for ( const EnemyS &e : m_world.enemies() )
    {
        if ( e.m_kind == EnemyE::RUNNER && e.m_s > 0.0f ) nearest[e.m_side > 0 ? 1 : 0] = std::min( nearest[e.m_side > 0 ? 1 : 0], e.m_s );
    }
    for ( int side = 0; side < 2; side++ )
    {
        if ( nearest[side] > 52.0f ) continue;
        const float beat = 0.5f + 0.5f * std::sin( 11.0f * m_clock ), x = side ? uiWidth() - 74.0f : 74.0f, y = 318.0f, r = 38.0f + 3.0f * beat, k = uiScale();
        const Color c = Fade( Color{ 255, 206, 30, 255 }, 0.72f + 0.28f * beat );
        DrawTriangle( { x * k, ( y - r ) * k }, { ( x - r ) * k, ( y + 0.8f * r ) * k }, { ( x + r ) * k, ( y + 0.8f * r ) * k }, c );
        write( "!", x, y - 0.62f * r, 1.4f * r, Ink, AlignE::CENTER, 0.0f );
        write( L( "Ausbrecher", "Runners" ), x, y + 0.95f * r, 19.0f, c, AlignE::CENTER, 0.9f );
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
        const int   d = int( 90.0f * s ), sw = GetScreenWidth(), sh = GetScreenHeight(), x0 = -int( uiLeft() );
        DrawRectangleGradientH( x0, 0, d, sh, edge, Fade( Red, 0.0f ) );
        DrawRectangleGradientH( x0 + sw - d, 0, d, sh, Fade( Red, 0.0f ), edge );
        DrawRectangleGradientV( x0, sh - d, sw, d, Fade( Red, 0.0f ), edge );
    }

    // How far the column has melted.
    const float bw = std::min( 440.0f, w - 560.0f ), bx = 0.5f * ( w - bw );
    const bool  cards = m_page == PageE::CARDS;   // they have a headline of their own
    if ( !l.m_endless )
    {
        const float share = m_world.total() > 0 ? float( m_world.kills() ) / float( m_world.total() ) : 0.0f;
        panel( bx - 4.0f, 14.0f, bw + 8.0f, 30.0f, Fade( Ink, 0.75f ), 14.0f );
        if ( share < 0.995f ) panel( bx + share * bw, 18.0f, ( 1.0f - share ) * bw, 22.0f, Red, 10.0f );
        write( std::string( L( "noch ", "" ) ) + grouped( std::max( 0, m_world.total() - m_world.kills() ) ) + L( "", " left" ), 0.5f * w, 18.5f, 21.0f, WHITE, AlignE::CENTER, 0.8f );
    }
    else if ( !cards )
    {
        write( grouped( m_world.kills() ), 0.5f * w, 8.0f, 42.0f, Gold, AlignE::CENTER );
        write( std::string( L( "Welle ", "Wave " ) ) + std::to_string( m_world.wave() ), 0.5f * w, 50.0f, 20.0f, Paper, AlignE::CENTER, 0.6f );
    }
    const std::string title = l.m_day ? L( "Tageslauf", "Daily run" ) : l.m_endless ? std::string( L( "Endlos", "Endless" ) )
                              : l.m_stage ? L( "Etappe ", "Stage " ) + std::to_string( l.m_stage ) + "  " + L( l.m_de, l.m_en ) : std::to_string( l.m_number ) + "  " + L( l.m_de, l.m_en );
    const float       tx = m_touch ? 104.0f : 22.0f;
    if ( m_touch )
    {
        panel( 22.0f, 14.0f, 66.0f, 58.0f, Fade( Ink, 0.7f ), 12.0f, Fade( Paper, 0.4f ), 1.5f );
        for ( float bar : { 42.0f, 58.0f } ) panel( bar, 28.0f, 10.0f, 30.0f, Paper, 3.0f );
    }
    write( title, tx, 14.0f, 25.0f, Paper, AlignE::LEFT, 0.8f );
    const std::string tag = l.m_day ? dayText( l.m_day ) : gradeName( int( l.m_grade ) );
    const float       gw = textWidth( tag, 18.0f ) + 20.0f;
    panel( tx - 1.0f, 45.0f, gw, 24.0f, l.m_day ? Color{ 150, 70, 230, 255 } : gradeColor( int( l.m_grade ) ), 8.0f );
    write( tag, tx - 1.0f + 0.5f * gw, 47.5f, 18.0f, WHITE, AlignE::CENTER, 0.5f );
    if ( l.m_stage )
    {
        // Every one of them is missing in the next stage.
        write( std::string( L( "gefallen ", "fallen " ) ) + grouped( m_world.tally().m_fallen ), w - 22.0f, 18.0f, 22.0f, m_world.tally().m_fallen ? Color{ 255, 130, 110, 255 } : Paper, AlignE::RIGHT, 0.8f );
        if ( m_world.tally().m_saved ) write( std::string( L( "gerettet ", "saved " ) ) + grouped( m_world.tally().m_saved ), w - 22.0f, 46.0f, 20.0f, Green, AlignE::RIGHT, 0.8f );
    }
    else if ( !l.m_endless ) drawTasks( w - 22.0f, 18.0f, 20.0f, true );
    else
    {
        // The cards taken so far.
        float cx = w - 38.0f, cy = 34.0f;
        for ( int c = 0; c < Cards; c++ )
        {
            const int n = m_world.card( CardE( c ) );
            if ( n == 0 ) continue;
            panel( cx - 19.0f, cy - 19.0f, 38.0f, 38.0f, Fade( cardColor( CardE( c ) ), 0.9f ), 8.0f, Fade( Paper, 0.35f ), 1.5f );
            cardIcon( CardE( c ), cx, cy, 13.5f );
            if ( n > 1 ) write( std::to_string( n ), cx + 17.0f, cy + 4.0f, 18.0f, WHITE, AlignE::RIGHT );
            cx -= 44.0f;
            if ( cx < w - 230.0f )
            {
                cx = w - 38.0f;
                cy += 44.0f;
            }
        }
    }
    if ( !over && !cards ) drawRunners();

    // The air strike's dial.
    const float charge = m_world.strikeCharge();
    const bool  ready = charge >= 1.0f;
    const float beat = ready ? 1.0f + 0.05f * std::sin( 7.0f * m_clock ) : 1.0f;
    for ( int p = 0; p < ( m_touch ? m_world.players() : 1 ); p++ )
    {
        const Rectangle at = strikeSpot( p );
        const Vector2   c{ at.x * s, at.y * s };
        const float     k = s * at.width / 50.0f;
        DrawCircleV( c, 50.0f * k * beat, Fade( Ink, 0.75f ) );
        DrawRing( c, 38.0f * k * beat, 47.0f * k * beat, -90.0f, -90.0f + 360.0f * charge, 48, ready ? Gold : m_touch && p == 0 && m_world.players() > 1 ? Blue : m_touch && p == 1 ? Green : Blue );
        // A little bomb.
        DrawEllipse( int( c.x ), int( c.y + 4.0f * k ), 10.0f * k * beat, 17.0f * k * beat, ready ? Gold : Grey );
        DrawRectangleV( { c.x - 11.0f * k, c.y - 24.0f * k }, { 22.0f * k, 8.0f * k }, ready ? Gold : Grey );
        DrawRectangleV( { c.x - 3.0f * k, c.y - 24.0f * k }, { 6.0f * k, 14.0f * k }, ready ? Gold : Grey );
    }
    if ( ready && ( m_pad || !m_touch ) )
    {
        const bool two = m_world.players() > 1;
        write( m_pad ? ( two ? "L1 / R1" : "A" ) : two ? L( "Leer / Enter", "Space / Enter" ) : L( "Leertaste", "Space" ), w - 78.0f, 690.0f, 18.0f, Gold, AlignE::CENTER, 0.8f );
    }

    if ( m_world.rapid() > 0.0f && !cards )
    {
        const float k = std::min( 1.0f, m_world.rapid() / 14.0f );
        write( L( "SCHNELLFEUER", "RAPID FIRE" ), 0.5f * w, 60.0f, 28.0f, Color{ 200, 130, 255, 255 }, AlignE::CENTER );
        panel( 0.5f * w - 110.0f, 94.0f, 220.0f, 10.0f, Fade( Ink, 0.7f ), 5.0f );
        panel( 0.5f * w - 110.0f, 94.0f, std::max( 10.0f, 220.0f * k ), 10.0f, Color{ 180, 90, 255, 255 }, 5.0f );
    }

    // A beaten wave.
    if ( m_wave > 0.0f && !over && !cards )
    {
        const float a = std::min( 1.0f, 2.0f * m_wave );
        write( std::string( L( "Welle ", "Wave " ) ) + std::to_string( m_world.wave() ), 0.5f * w, 236.0f, 54.0f, Fade( WHITE, a ), AlignE::CENTER );
    }

    // The first levels explain themselves, one sentence at a time.
    std::string hint;
    const float t = m_world.time();
    if ( l.m_number == 1 && !over )
    {
        const bool two = m_world.players() > 1;
        if ( t < 6.0f ) hint = m_touch && !m_pad ? L( "Zieh den Finger nach links: Jedes blaue Tor bringt einen Kameraden.", "Drag your finger left: every blue gate brings a comrade." ) : m_pad || two ? L( "Nach links: Jedes blaue Tor bringt einen Kameraden.", "Go left: every blue gate brings a comrade." ) : L( "Pfeil links: Jedes blaue Tor bringt einen Kameraden.", "Left arrow: every blue gate brings a comrade." );
        else if ( t < 13.0f ) hint = L( "Nach rechts: Zerschieß die Sperre, dahinter warten die großen Tore.", "Go right: shoot the barrier down, the big gates wait behind it." );
        else if ( t < 20.0f ) hint = L( "Zurück in die Mitte, bevor die Roten da sind!", "Back to the middle before the reds are here!" );
        else if ( ready && t < 60.0f ) hint = two ? L( "Luftschlag, wenn es eng wird: Einer von euch ruft ihn.", "Air strike when it gets tight: either of you calls it." ) : m_touch && !m_pad ? L( "Tippe auf die Bombe: Luftschlag, wenn es eng wird.", "Tap the bomb: air strike when it gets tight." ) : m_pad ? L( "A: Luftschlag, wenn es eng wird.", "A: air strike when it gets tight." ) : L( "Leertaste: Luftschlag, wenn es eng wird.", "Space: air strike when it gets tight." );
    }
    else if ( l.m_number > 0 && !over )
    {
        // What is new in a level; two sentences follow each other.
        struct NewS
        {
            int         m_level;
            const char *m_text;
        };
        const NewS news[] = {
            { 2, L( "Gelbe Fässer: Schieß den Träger im Gedränge ab, das Pulver räumt auf.", "Yellow barrels: shoot the carrier in the crowd and the powder clears it." ) },
            { 3, L( "Dicke Brocken: Einer hält 25-mal so viel aus wie ein Kleiner.", "Big lads: one takes 25 times as much as a small one." ) },
            { 4, L( "Die Stahltüren lenken die Masse. Kugeln gehen nicht durch.", "The steel doors steer the crowd. Bullets do not pass." ) },
            { 5, L( "Zum Schluss kommt ein Riese. Heb dir den Luftschlag auf!", "A giant comes at the end. Save your air strike!" ) },
            { 6, L( "Ausbrecher in Gelb kommen durch die Seitenkanäle. Stell dich ihnen!", "Runners in yellow come down the side channels. Face them!" ) },
            { 7, L( "Rote Tore ziehen ab: kurz zur Seite treten.", "Red gates subtract: step aside for a moment." ) },
            { 7, L( "Doppeltore: Nur eines zählt, außen oder innen.", "Double gates: only one counts, outside or inside." ) },
            { 8, L( "Lila Tore geben allen ein paar Sekunden Schnellfeuer.", "Purple gates give everybody some seconds of rapid fire." ) },
            { 8, L( "Weiße Tore: Scharfschütze oder Flammenwerfer für deinen Trupp.", "White gates: a sharpshooter or a flamethrower for your squad." ) },
            { 9, L( "Schilde halten Kugeln auf. Bomben, Fässer und Flammen nicht.", "Shields stop bullets. Not bombs, barrels or flames." ) },
            { 10, L( "Sanitäter holen Gefallene nach und nach zurück.", "Medics bring the fallen back bit by bit." ) },
            { 12, L( "Türkise Tore: draufhalten, dann steigt ihr Wert.", "Turquoise gates: keep shooting and their value climbs." ) } };
        int turn = 0;
        for ( const NewS &n : news )
        {
            if ( n.m_level != l.m_number ) continue;
            if ( t > 6.5f * float( turn ) && t < 6.5f * float( turn + 1 ) ) hint = n.m_text;
            turn++;
        }
    }
    else if ( l.m_endless && !over && t < 7.0f ) hint = L( "Nach jeder besiegten Welle wählst du eine von drei Karten.", "After every beaten wave you choose one of three cards." );
    else if ( l.m_stage && !over && t < 7.0f && l.m_stage < Stages ) hint = L( "Wer hier fällt, fehlt in der nächsten Etappe.", "Whoever falls here is missing in the next stage." );
    if ( m_metTime > 0.0f && !over ) hint = giantText( m_metKind );
    if ( m_world.players() > 1 && !over && t < 5.0f )
    {
        hint = m_pad ? ( IsGamepadAvailable( 1 ) ? L( "Jeder hat sein Gamepad. Luftschlag: L1 oder R1", "One gamepad each. Air strike: L1 or R1" ) : L( "Blau: linker Stick, L1      Grün: rechter Stick, R1", "Blue: left stick, L1      Green: right stick, R1" ) )
               : m_touch ? L( "Blau: linke Bildhälfte      Grün: rechte Bildhälfte", "Blue: left half of the screen      Green: right half" )
                         : L( "Blau: A / D, Leertaste      Grün: Pfeile, Enter", "Blue: A / D, space      Green: arrows, Enter" );
    }
    if ( !hint.empty() )
    {
        const float hw = textWidth( hint, 25.0f ) + 56.0f;
        panel( 0.5f * ( w - hw ), 58.0f, hw, 46.0f, Fade( Ink, 0.8f ), 16.0f, Fade( Blue, 0.9f ) );
        write( hint, 0.5f * w, 68.0f, 25.0f, WHITE, AlignE::CENTER, 0.5f );
    }
    if ( m_pageTime < 2.4f && !over )
    {
        const float a = std::min( 1.0f, std::min( 4.0f * m_pageTime, 2.0f * ( 2.4f - m_pageTime ) ) );
        if ( l.m_stage ) write( std::string( L( "Etappe ", "Stage " ) ) + std::to_string( l.m_stage ) + L( " von ", " of " ) + std::to_string( Stages ), 0.5f * w, 190.0f, 30.0f, Fade( Paper, a ), AlignE::CENTER );
        write( l.m_day ? L( "Tageslauf", "Daily run" ) : l.m_endless ? L( "Endlos", "Endless" ) : L( l.m_de, l.m_en ), 0.5f * w, 226.0f, 64.0f, Fade( WHITE, a ), AlignE::CENTER );
        if ( l.m_day ) write( modNames( l.m_mods ), 0.5f * w, 298.0f, 28.0f, Fade( Gold, a ), AlignE::CENTER );
        if ( !l.m_endless ) write( grouped( m_world.total() ) + L( " kommen auf dich zu", " are coming for you" ), 0.5f * w, 298.0f, 28.0f, Fade( Gold, a ), AlignE::CENTER );
    }
    if ( over )
    {
        const float k = std::min( 1.0f, 3.0f * m_overTime );
        write( m_world.state() == StateE::WON ? L( "GESCHAFFT!", "DONE!" ) : L( "ÜBERRANNT", "OVERRUN" ), 0.5f * w, 250.0f, 60.0f + 40.0f * k, Fade( m_world.state() == StateE::WON ? Gold : Red, k ), AlignE::CENTER );
    }
    if ( m_page == PageE::PLAY && !over && !m_launch.m_hidden
         && ( m_pauseTap || IsKeyPressed( KEY_ESCAPE ) || IsKeyPressed( KEY_BACK ) || IsKeyPressed( KEY_P ) || padPressed( GAMEPAD_BUTTON_MIDDLE_RIGHT ) || ( ( !IsWindowFocused() || m_away ) && m_pageTime > 1.0f && !m_launch.m_demo && !m_launch.m_driven ) ) )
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
    veil( Fade( Ink, 0.6f ) );
    write( L( "Pause", "Paused" ), 0.5f * w, 170.0f, 64.0f, Paper, AlignE::CENTER );
    if ( m_nav.m_up ) m_focus = ( m_focus + 3 ) % 4;
    if ( m_nav.m_down ) m_focus = ( m_focus + 1 ) % 4;
    if ( m_nav.m_up || m_nav.m_down ) m_audio.play( SoundE::MOVE );
    const bool        stage = m_world.level().m_stage > 0;   // a march waits where it was left
    const char *const items[] = { L( "Weiter", "Resume" ), stage ? L( "Etappe von vorn", "Stage from the start" ) : L( "Neu starten", "Restart" ), L( "Optionen", "Options" ), stage ? L( "Später weiter", "Go on later" ) : L( "Aufgeben", "Give up" ) };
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
    if ( chosen == 1 ) again();
    if ( chosen == 2 )
    {
        m_from = PageE::PAUSE;
        m_page = PageE::OPTIONS;
        m_pageTime = 0.0f;
        m_focus = 0;
    }
    if ( chosen == 3 )
    {
        // An endless game given up still counts.
        if ( m_world.level().m_endless ) finish();
        else open( stage ? PageE::MARCH : PageE::LEVELS );
        save();
    }
}

void Game::drawResult()
{
    if ( m_world.level().m_stage )
    {
        drawMarchEnd();
        return;
    }
    const float   w = uiWidth(), x = 0.5f * w - 300.0f;
    const LevelS  l = m_world.level();
    const bool    won = m_world.state() == StateE::WON;
    veil( Fade( Ink, std::min( 0.5f, 1.5f * m_pageTime ) ) );
    const float   top = won ? 60.0f : 110.0f, bottom = 626.0f;
    panel( x, top, 600.0f, bottom - top, Fade( Color{ 22, 28, 48, 255 }, 0.93f ), 22.0f, Fade( won ? Gold : l.m_endless ? Blue : Red, 0.8f ), 3.0f );
    write( won ? L( "Geschafft!", "Done!" ) : l.m_endless ? L( "Das war's", "That's it" ) : L( "Überrannt", "Overrun" ), 0.5f * w, top + 16.0f, 58.0f, won ? Gold : l.m_endless ? Paper : Red, AlignE::CENTER );
    std::string what = l.m_day ? L( "Tageslauf  –  ", "Daily run  –  " ) + dayText( l.m_day )
                               : ( l.m_endless ? std::string( L( "Endlos", "Endless" ) ) : std::to_string( l.m_number ) + "  " + L( l.m_de, l.m_en ) ) + "  –  " + gradeName( int( l.m_grade ) );
    if ( m_world.players() > 1 ) what += L( "  –  zu zweit", "  –  two players" );
    write( what, 0.5f * w, top + 80.0f, 23.0f, Grey, AlignE::CENTER, 0.4f );
    float y = top + 128.0f;
    if ( won )
    {
        // The stars land one after the other, each with its task; one won before shows pale until it is won again.
        const std::string tasks[3] = { L( "Sieg", "Victory" ), std::string( L( "Gefallene ", "Fallen " ) ) + grouped( m_world.tally().m_fallen ) + "  (" + lossText( l ) + ")", taskText( l ) };
        int               before = 0;
        for ( int i = 0; i < 3; i++ )
        {
            const bool  mine = m_starsNow >> i & 1, had = m_starsHad >> i & 1;
            const float t = m_pageTime - 0.45f - 0.4f * float( before );
            const bool  there = mine && t > 0.0f;
            const float ry = y + 46.0f * float( i );
            panel( x + 40.0f, ry, 520.0f, 40.0f, Fade( there ? Gold : Paper, there ? 0.2f : 0.06f ), 10.0f );
            star( x + 66.0f, ry + 20.0f, there ? 15.0f + 26.0f * std::max( 0.0f, 1.0f - 5.0f * t ) : 15.0f, there );
            const float size = std::min( 22.0f, 22.0f * ( had && !mine ? 330.0f : 440.0f ) / textWidth( tasks[i], 22.0f ) );
            write( tasks[i], x + 96.0f, ry + 21.0f - 0.52f * size, size, there ? Paper : Grey, AlignE::LEFT, 0.3f );
            if ( had && !mine ) write( L( "schon gewonnen", "won before" ), x + 548.0f, ry + 11.0f, 17.0f, Gold, AlignE::RIGHT, 0.2f );
            if ( mine ) before++;
            if ( there && m_starsShown < before )
            {
                m_starsShown = before;
                m_audio.play( SoundE::STAR, 1.0f, 1.0f + 0.12f * float( before - 1 ) );
                rumble( 0.2f, 0.4f, 0.15f );
            }
        }
        y += 148.0f;
    }
    auto line = [&]( const char *name, const std::string &value, Color c )
    {
        write( name, x + 60.0f, y, 25.0f, Paper, AlignE::LEFT, 0.3f );
        write( value, x + 540.0f, y, 25.0f, c, AlignE::RIGHT, 0.5f );
        y += 33.0f;
    };
    if ( won ) line( L( "Überlebende", "Survivors" ), grouped( m_world.count() ), Gold );
    if ( l.m_endless ) line( L( "Welle", "Wave" ), std::to_string( m_world.wave() ), Gold );
    line( L( "Besiegte Gegner", "Enemies beaten" ), grouped( m_world.kills() ) + ( l.m_endless ? "" : " / " + grouped( m_world.total() ) ), Paper );
    line( L( "Größter Trupp", "Largest squad" ), grouped( m_world.best() ), Paper );
    line( L( "Zeit", "Time" ), clockText( int( m_world.time() ) ), Paper );
    const TallyS &tally = m_world.tally();
    if ( tally.m_powdered > 0 ) line( L( "Mit Pulverfässern", "With powder barrels" ), grouped( tally.m_powdered ), Paper );
    if ( tally.m_saved > 0 && !won ) line( L( "Von Sanitätern gerettet", "Saved by medics" ), grouped( tally.m_saved ), Paper );
    if ( l.m_endless )
    {
        // The hand of cards.
        int kinds = 0;
        for ( int c = 0; c < Cards; c++ ) kinds += m_world.card( CardE( c ) ) ? 1 : 0;
        const float step = std::min( 46.0f, 520.0f / float( std::max( 1, kinds ) ) );
        float       cx = 0.5f * w - 0.5f * step * float( kinds - 1 );
        for ( int c = 0; c < Cards; c++ )
        {
            const int n = m_world.card( CardE( c ) );
            if ( n == 0 ) continue;
            panel( cx - 18.0f, y + 6.0f, 36.0f, 36.0f, cardColor( CardE( c ) ), 8.0f, Fade( Paper, 0.35f ), 1.5f );
            cardIcon( CardE( c ), cx, y + 24.0f, 12.5f );
            if ( n > 1 ) write( std::to_string( n ), cx + 17.0f, y + 26.0f, 17.0f, WHITE, AlignE::RIGHT );
            cx += step;
        }
        if ( kinds ) y += 48.0f;
    }
    if ( m_record ) write( L( "Neuer Bestwert!", "New record!" ), 0.5f * w, y + 3.0f, 26.0f, Green, AlignE::CENTER );
    else if ( !won && !l.m_endless )
    {
        const char *tip = m_world.kills() < m_world.total() / 5 ? L( "Tipp: Sammle am Anfang links, bis die Roten auf halbem Weg sind.", "Tip: collect on the left until the reds are halfway." )
                          : m_settings.starsWon() > m_settings.starsSpent() ? L( "Tipp: Du hast noch Sterne frei für die Ausrüstung.", "Tip: you still have stars free for equipment." )
                                                                            : L( "Tipp: Die Sperre rechts lohnt sich, sobald sie in wenigen Sekunden fällt.", "Tip: the barrier pays as soon as it falls within a few seconds." );
        writeWrapped( tip, x + 60.0f, y + 8.0f, 21.0f, 480.0f, Gold );
    }
    const bool next = won && l.m_number < int( campaign().size() );
    const int  n = next || l.m_day ? 3 : 2;
    if ( m_nav.m_left || m_nav.m_up ) m_focus = ( m_focus + n - 1 ) % n;
    if ( m_nav.m_right || m_nav.m_down ) m_focus = ( m_focus + 1 ) % n;
    if ( m_nav.m_left || m_nav.m_right || m_nav.m_up || m_nav.m_down ) m_audio.play( SoundE::MOVE );
    const float bw = ( 540.0f - 12.0f * float( n - 1 ) ) / float( n );
    int         chosen = -1;
    for ( int i = 0; i < n; i++ )
    {
        // On the daily run the text to pass on stands between the two others.
        const int   which = l.m_day ? ( i == 0 ? 1 : i == 1 ? 3 : 2 ) : next ? i : i + 1;
        const char *text = which == 0 ? L( "Weiter", "Next" ) : which == 3 ? L( "Kopieren", "Copy" ) : which == 1 ? L( "Nochmal", "Again" ) : l.m_endless ? L( "Zurück", "Back" ) : L( "Auswahl", "Levels" );
        if ( button( text, x + 30.0f + float( i ) * ( bw + 12.0f ), bottom - 68.0f, bw, 52.0f, i, 26.0f ) && m_pageTime > 0.4f ) chosen = which;
    }
    if ( m_nav.m_back && m_pageTime > 0.4f ) chosen = 2;
    if ( m_nav.m_other && m_pageTime > 0.4f ) chosen = 1;
    if ( chosen < 0 ) return;
    m_audio.play( SoundE::OK );
    if ( chosen == 3 ) copyDay( l.m_day );
    else if ( chosen == 0 )
    {
        m_level = l.m_number;
        begin( graded( campaign()[size_t( m_level )], l.m_grade, m_settings.m_players ) );
    }
    else if ( chosen == 1 ) again();
    else open( l.m_day ? PageE::DAILY : l.m_endless ? PageE::ENDLESS : PageE::LEVELS );
}

void Game::draw( float dt )
{
    SafeAreaS safe = safeArea();
    if ( m_launch.m_inset > 0 ) safe.m_left = safe.m_right = float( m_launch.m_inset );
    uiFrame( safe.m_left, safe.m_right );
    ViewS v;
    v.m_width = GetRenderWidth();
    v.m_height = GetRenderHeight();
    v.m_time = m_clock;
    v.m_graphics = m_settings.m_graphics > 2 ? m_governor.level() : m_settings.m_graphics;
    v.m_shake = m_settings.m_shake != 0 && !m_scene;
    v.m_numbers = !m_scene;
    v.m_dt = dt;
    v.m_shot = m_launch.m_view ? m_launch.m_view : m_scene ? 1 : 0;
    m_renderer.draw( m_world, m_effects, v );
    if ( m_launch.m_view ) return;

    uiBegin();
    switch ( m_page )
    {
    case PageE::TITLE: drawTitle(); break;
    case PageE::LEVELS: drawLevels(); break;
    case PageE::ENDLESS: drawEndless(); break;
    case PageE::DAILY: drawDaily(); break;
    case PageE::UPGRADES: drawUpgrades(); break;
    case PageE::OPTIONS: drawOptions(); break;
    case PageE::HELP: drawHelp(); break;
    case PageE::PLAY: drawPlay(); break;
    case PageE::CARDS:
        drawPlay();
        drawCards();
        break;
    case PageE::PAUSE: drawPause(); break;
    case PageE::RESULT: drawResult(); break;
    case PageE::MARCH: drawMarch(); break;
    case PageE::ROUTE: drawRoute(); break;
    case PageE::DEEDS: drawDeeds(); break;
    }
    drawNotes( dt );
    m_lastMouse = uiMouse();
    if ( m_settings.m_fps )
    {
        char t[96];
        std::snprintf( t, sizeof t, "%d fps   %.1f ms   %s%s   %d   %dk", GetFPS(), 1000.0f * m_renderer.gpuTime(), L( "Stufe ", "level " ), v.m_graphics == 2 ? L( "hoch", "high" ) : v.m_graphics == 1 ? L( "mittel", "medium" ) : L( "niedrig", "low" ),
                       int( m_world.enemies().size() ), m_renderer.triangles() / 1000 );
        write( t, 22.0f, 694.0f, 16.0f, Green );
    }
    uiEnd();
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
    std::printf( "bench level %d players %d graphics %d %dx%d: %zu frames, mean %.2f ms (rules %.2f), p95 %.2f, p99 %.2f, worst %.2f, crowd up to %zu, %d k triangles at the end\n", m_launch.m_level, m_world.players(), m_settings.m_graphics,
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
    Film film;
    if ( m_launch.m_film.empty() ) m_audio.init( assetsDir() + "/music" );
    else
    {
        if ( !film.open( m_launch.m_film ) ) return 4;
        m_audio.initOffline();
    }
    if ( !m_launch.m_sounds.empty() )
    {
        m_audio.write( m_launch.m_sounds );
        return 0;
    }
    rumbleInit();
    if ( m_launch.m_grade >= 0 ) m_settings.m_grade = m_launch.m_grade;
    if ( m_launch.m_players > 0 ) m_settings.m_players = m_launch.m_players;
    applyOptions();
    m_governor.start( m_settings.m_auto );
    m_level = m_settings.open( int( campaign().size() ) ) - 1;
    m_touch = m_launch.m_touch || onAndroid();
    beginScene();

    const GradeE grade = GradeE( m_settings.m_grade );
    newDeeds( m_settings, m_settings );   // what an older version's progress is worth already
    if ( m_launch.m_endless || m_launch.m_level > 0 || m_launch.m_daily > 0 || m_launch.m_stage > 0 || m_launch.m_giant >= 0 )
    {
        m_level = m_launch.m_endless ? -1 : std::min( m_launch.m_level, int( campaign().size() ) ) - 1;
        if ( m_launch.m_daily > 0 ) beginDaily( m_launch.m_daily );
        else if ( m_launch.m_giant >= 0 )
        {
            LevelS l = campaign()[size_t( 5 * m_launch.m_giant + 4 )];
            l.m_column.resize( 2 );
            l.m_column[0].m_boss = 600000;
            l.m_column[0].m_giant = m_launch.m_giant;
            l.m_distance = 56.0f;
            begin( graded( l, grade, m_settings.m_players ) );
        }
        else if ( m_launch.m_stage > 0 )
        {
            // Straight into a stage, with a squad as large as usual there.
            static const int Usual[Stages] = { 0, 400, 800, 1800, 3500 };
            MarchS          &m = m_settings.m_march = newMarch( grade, m_settings.m_players, 1234u );
            m.m_stage = std::min( m_launch.m_stage, Stages );
            m.m_fallen = 40 * ( m.m_stage - 1 );
            m.m_back = m.m_stage > 1 ? 30 : 0;
            m.m_kills = 5000 * ( m.m_stage - 1 );
            for ( PackS &pack : m.m_pack ) pack.m_soldiers = Usual[m.m_stage - 1] / m.m_players;
            if ( m.m_stage > 1 ) m.m_pack[0].m_trade[1] = 1;
            if ( m_launch.m_page != "route" && m_launch.m_page != "march" )
            {
                if ( m.m_stage > 1 ) m.m_route = routesOf( m )[0];
                beginStage();
            }
        }
        else begin( graded( m_launch.m_endless ? endlessLevel() : campaign()[size_t( m_level )], grade, m_settings.m_players ) );
        for ( float t = 0.0f; t < m_launch.m_skip && !m_scene; t += 1.0f / 60.0f )
        {
            InputS in[MaxPlayers];
            for ( int p = 0; p < m_world.players(); p++ ) in[p] = m_bots[p].play( m_world, 1.0f / 60.0f );
            if ( !m_world.offer().empty() )
            {
                // For a picture of the cards the first offer after the skipped time stays.
                if ( m_launch.m_page == "cards" && t > m_launch.m_skip - 40.0f ) break;
                m_world.choose( m_bots[0].pick( m_world ) );
            }
            m_world.step( 1.0f / 60.0f, in[0], in[1] );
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
    if ( p == "march" ) open( PageE::MARCH );
    if ( p == "route" ) open( PageE::ROUTE );
    if ( p == "deeds" || p == "stats" ) open( PageE::DEEDS );
    if ( p == "stats" ) m_sheet = 1;
    if ( p == "endless" ) open( PageE::ENDLESS );
    if ( p == "daily" ) open( PageE::DAILY );
    if ( p == "upgrades" ) open( PageE::UPGRADES );
    if ( p == "options" ) open( PageE::OPTIONS );
    if ( p.rfind( "help", 0 ) == 0 )
    {
        open( PageE::HELP );
        m_helpPage = p == "help2" ? 1 : p == "help3" ? 2 : p == "help4" ? 3 : 0;
    }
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
        // Android stops the whole loop while another app is in front, and may end the game there without a word.
        m_away = onAndroid() && GetFrameTime() > 1.0f;
        if ( onAndroid() && m_clock > m_saved + 5.0f )
        {
            m_saved = m_clock;
            save();
        }
        const double begun = GetTime();
        update( dt );
        if ( m_launch.m_driven && ( m_clock - told > 0.2f || toldPage != m_page ) )
        {
            // What tools/drive.py goes by.
            static const char *const Pages[] = { "title", "levels", "endless", "daily", "upgrades", "options", "help", "play", "cards", "pause", "result", "march", "route", "deeds" };
            std::printf( "%.2f page=%s focus=%d grade=%d level=%d players=%d wave=%d x=%.2f x2=%.2f count=%d kills=%d state=%d charge=%.2f stars=%d time=%.2f lanes=%.1f/%.1f/%.1f music=%s stage=%d deeds=%d\n", m_clock, Pages[int( m_page )], m_focus, m_settings.m_grade,
                         m_scene ? 0 : m_world.level().m_number, m_scene ? m_settings.m_players : m_world.players(), m_world.wave(), m_world.squad().m_x,
                         m_world.squad( m_world.players() - 1 ).m_x, m_world.count(), m_world.kills(), int( m_world.state() ), m_world.strikeCharge(), m_settings.starsWon(), m_world.time(),
                         m_renderer.laneAt( 0.2f ), m_renderer.laneAt( 0.5f ), m_renderer.laneAt( 0.8f ), m_audio.playing(), m_settings.m_march.m_stage, int( std::count( std::begin( m_settings.m_deeds ), std::end( m_settings.m_deeds ), 1 ) ) );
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
        // As high as the frame rate allows: judged by the picture's time and by the work in it.
        rlDrawRenderBatchActive();
        if ( film.active() ) film.frame( m_audio );
        const float work = std::max( float( GetTime() - begun ), m_renderer.gpuTime() );
        EndDrawing();
        if ( m_settings.m_graphics > 2 && !m_launch.m_hidden && !m_launch.m_driven )
        {
            const int   hertz = onAndroid() ? 60 : GetMonitorRefreshRate( GetCurrentMonitor() );
            const float budget = 1.0f / float( hertz > 20 ? std::min( hertz, 60 ) : 60 );
            // A window nobody sees or a computer at work elsewhere says nothing about the card.
            if ( IsWindowFocused() ) m_settings.m_auto = m_governor.frame( GetFrameTime(), work, budget );
        }
        if ( m_launch.m_quitAfter > 0.0f && m_clock > m_launch.m_quitAfter ) m_quit = true;
    }
    if ( !m_launch.m_hidden ) save();
    m_audio.shutdown();
    rumbleShutdown();
    uiShutdown();
    return 0;
}

} // namespace adinfantry
