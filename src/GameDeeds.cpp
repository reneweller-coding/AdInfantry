/**
 * @file GameDeeds.cpp
 * @brief The pages of achievements and statistics, the notes that pop up, and the daily run's text to pass on; see Game.h.
 * @author Rene Weller
 */
#include "Game.h"

#include "Deeds.h"
#include "Lang.h"
#include "Platform.h"
#include "Texts.h"
#include "Ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace adinfantry
{

bool Game::own() const
{
    return !m_scene && !m_launch.m_demo && !m_launch.m_count && !m_launch.m_skip && m_launch.m_give.empty();
}

void Game::countGame()
{
    if ( m_counted || m_scene ) return;
    m_counted = true;
    if ( own() ) addGame( m_settings, m_world );
}

void Game::lookForDeeds( float dt )
{
    // What a running game would add is looked at twice a second.
    m_look -= dt;
    if ( m_look > 0.0f || !own() || m_page != PageE::PLAY ) return;
    m_look = 0.5f;
    SettingsS now = m_settings;
    if ( !m_counted ) addGame( now, m_world );
    tellDeeds( now );
}

void Game::tellDeeds( const SettingsS &now )
{
    const std::vector<DeedE> all = newDeeds( m_settings, now );
    for ( DeedE d : all ) m_notes.push_back( { deedName( d ), deedText( d ), true } );
    if ( !all.empty() ) save();
}

void Game::drawNotes( float dt )
{
    if ( m_notes.empty() ) return;
    const NoteS &n = m_notes.front();
    if ( m_noteTime == 0.0f ) m_audio.play( n.m_deed ? SoundE::WAVE : SoundE::OK, 0.8f, n.m_deed ? 1.25f : 1.0f );
    m_noteTime += dt;
    const float length = 4.2f, in = std::min( 1.0f, std::min( 5.0f * m_noteTime, 4.0f * ( length - m_noteTime ) ) );
    if ( m_noteTime > length )
    {
        m_notes.erase( m_notes.begin() );
        m_noteTime = 0.0f;
        return;
    }
    const float tw = std::max( textWidth( n.m_name, 24.0f ), textWidth( n.m_text, 18.0f ) ), w = tw + ( n.m_deed ? 92.0f : 44.0f ), x = 0.5f * ( uiWidth() - w ), y = 726.0f - 92.0f * std::max( 0.0f, in );
    panel( x, y, w, 72.0f, Fade( Color{ 24, 30, 50, 255 }, 0.95f ), 16.0f, n.m_deed ? Gold : Blue, 3.0f );
    if ( n.m_deed ) star( x + 40.0f, y + 37.0f, 19.0f + 10.0f * std::max( 0.0f, 1.0f - 3.0f * m_noteTime ), true );
    write( n.m_name, x + ( n.m_deed ? 74.0f : 22.0f ), y + 11.0f, 24.0f, n.m_deed ? Gold : Paper, AlignE::LEFT, 0.6f );
    write( n.m_text, x + ( n.m_deed ? 74.0f : 22.0f ), y + 42.0f, 18.0f, Paper, AlignE::LEFT, 0.2f );
}

void Game::copyDay( int day )
{
    const RunS run = m_settings.day( day, m_settings.m_players );
    if ( run.m_kills == 0 ) return;
    const std::string text = dailyText( day, run, m_settings.m_players );
    if ( m_launch.m_driven || m_launch.m_hidden ) std::printf( "copied: %s\n", text.c_str() );   // a test leaves the user's clipboard alone
    else copyText( text );
    const size_t end = text.find( '\n' );
    m_notes.push_back( { L( "Kopiert – jetzt irgendwo einfügen:", "Copied – now paste it somewhere:" ), text.substr( 0, end ), false } );
}

void Game::drawDeeds()
{
    const float w = uiWidth();
    veil( Fade( Ink, 0.76f ) );
    int won = 0;
    for ( int d = 0; d < Deeds; d++ ) won += deedDone( DeedE( d ), m_settings ) ? 1 : 0;

    // Two sheets; the arrows, Q and E or a click change them.
    const char *const names[2] = { L( "Erfolge", "Achievements" ), L( "Statistik", "Statistics" ) };
    const Vector2     m = uiMouse();
    int               sheet = m_sheet;
    if ( m_nav.m_left || m_nav.m_right || m_nav.m_prev || m_nav.m_next ) sheet = 1 - sheet;
    for ( int i = 0; i < 2; i++ )
    {
        const float x = 0.5f * w - 236.0f + 240.0f * float( i );
        const bool  on = i == m_sheet;
        panel( x, 18.0f, 232.0f, 46.0f, on ? Blue : Fade( Color{ 24, 30, 50, 255 }, 0.86f ), 12.0f, on ? Paper : Fade( Paper, 0.16f ), on ? 2.5f : 1.5f );
        write( i == 0 ? names[0] + ( "  " + std::to_string( won ) ) + " / " + std::to_string( Deeds ) : std::string( names[1] ), x + 116.0f, 28.0f, 24.0f, on ? WHITE : Grey, AlignE::CENTER, on ? 0.7f : 0.3f );
        if ( !m_launch.m_hidden && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) && m.x >= x && m.x < x + 232.0f && m.y >= 18.0f && m.y < 64.0f ) sheet = i;
    }
    if ( sheet != m_sheet )
    {
        m_sheet = sheet;
        m_audio.play( SoundE::MOVE );
    }
    if ( m_sheet == 0 )
    {
        const int   columns = 3, rows = ( Deeds + columns - 1 ) / columns;
        const float cw = std::min( 400.0f, ( w - 60.0f ) / float( columns ) ), ch = 71.0f, x0 = 0.5f * ( w - cw * float( columns ) );
        for ( int d = 0; d < Deeds; d++ )
        {
            const DeedE     deed = DeedE( d );
            const float     x = x0 + cw * float( d / rows ) + 5.0f, y = 80.0f + ch * float( d % rows ), pw = cw - 10.0f, tw = pw - 72.0f;
            const bool      done = deedDone( deed, m_settings );
            const long long goal = deedGoal( deed ), have = deedValue( deed, m_settings );
            panel( x, y, pw, ch - 7.0f, Fade( done ? Color{ 74, 62, 24, 255 } : Color{ 24, 30, 50, 255 }, 0.9f ), 12.0f, Fade( done ? Gold : Paper, done ? 0.55f : 0.12f ), 1.5f );
            star( x + 32.0f, y + 32.0f, 17.0f, done );
            write( deedName( deed ), x + 62.0f, y + 5.0f, 20.0f, done ? Gold : Paper, AlignE::LEFT, 0.4f );
            // One line; it gets smaller letters in a narrow window.
            const float size = std::min( 18.0f, 18.0f * tw / textWidth( deedText( deed ), 18.0f ) );
            write( deedText( deed ), x + 62.0f, y + 31.0f, size, done ? Paper : Color{ 190, 198, 214, 255 }, AlignE::LEFT, 0.0f );
            if ( done || goal <= 1 ) continue;
            write( grouped( have ) + " / " + grouped( goal ), x + pw - 12.0f, y + 7.0f, 15.0f, Grey, AlignE::RIGHT, 0.0f );
            if ( have > 0 )
            {
                panel( x + 10.0f, y + ch - 13.0f, pw - 20.0f, 3.0f, Fade( Paper, 0.12f ), 1.5f );
                panel( x + 10.0f, y + ch - 13.0f, std::max( 4.0f, ( pw - 20.0f ) * float( double( have ) / double( goal ) ) ), 3.0f, Gold, 1.5f );
            }
        }
    }
    else
    {
        const std::vector<StatLineS> lines = statLines( m_settings );
        const size_t                 rows = ( lines.size() + 1 ) / 2;
        const float                  cw = std::min( 520.0f, 0.5f * ( w - 60.0f ) );
        for ( size_t i = 0; i < lines.size(); i++ )
        {
            const float x = 0.5f * w + ( i < rows ? -cw : 0.0f ) + 8.0f, y = 92.0f + 54.0f * float( i % rows );
            panel( x, y, cw - 16.0f, 46.0f, Fade( Color{ 24, 30, 50, 255 }, 0.9f ), 10.0f );
            write( lines[i].m_name, x + 18.0f, y + 12.0f, 21.0f, Paper, AlignE::LEFT, 0.2f );
            write( lines[i].m_value, x + cw - 34.0f, y + 10.0f, 24.0f, Gold, AlignE::RIGHT, 0.4f );
        }
    }
    m_focus = 0;
    if ( button( L( "Zurück", "Back" ), 0.5f * w - 150.0f, 655.0f, 300.0f, 46.0f, 0, 24.0f ) || m_nav.m_back )
    {
        m_audio.play( SoundE::BACK );
        open( PageE::TITLE );
        m_focus = 5;
    }
}

} // namespace adinfantry
