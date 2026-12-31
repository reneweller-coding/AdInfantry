/**
 * @file GameMarch.cpp
 * @brief The march's pages: before it, between two stages, after it; see Game.h and March.h.
 * @author Rene Weller
 */
#include "Game.h"

#include "Lang.h"
#include "Texts.h"
#include "Ui.h"

#include <algorithm>
#include <cmath>

namespace adinfantry
{

void Game::beginMarch()
{
    m_settings.m_march = newMarch( GradeE( m_settings.m_grade ), m_settings.m_players, unsigned( day() ) * 31u + unsigned( m_clock * 1000.0f ) );
    save();
    beginStage();
}

void Game::beginStage()
{
    const MarchS &m = m_settings.m_march;
    m_settings.m_players = m.m_players;
    m_settings.m_grade = int( m.m_grade );
    m_level = -3;
    begin( marchLevel( m, m.m_route ) );
}

void Game::goOn()
{
    // The way is chosen before a stage; the first one has none.
    const MarchS &m = m_settings.m_march;
    if ( m.m_stage == 1 || m.m_route != RouteE::COUNT ) beginStage();
    else open( PageE::ROUTE );
}

void Game::drawMarch()
{
    const float w = uiWidth(), x = 0.5f * w - 400.0f;
    veil( Fade( Ink, 0.62f ) );
    write( L( "Durchmarsch", "The march" ), 0.5f * w, 30.0f, 54.0f, Paper, AlignE::CENTER );
    drawGrades( 104.0f );
    drawTeam();
    const MarchS &m = m_settings.m_march;
    const bool    waits = m.m_stage > 0;

    // The five stages with their worlds; a mark where the squad stands.
    panel( x, 164.0f, 800.0f, 306.0f, Fade( Color{ 24, 30, 50, 255 }, 0.86f ), 16.0f, Fade( Paper, 0.16f ) );
    writeWrapped( L( "Fünf Etappen am Stück, immer mit demselben Trupp: Wer fällt, fehlt in der nächsten. Dazwischen wählst du den Weg.",
                     "Five stages in a row, always with the same squad: whoever falls is missing in the next one. In between you choose the way." ),
                  x + 28.0f, 180.0f, 22.0f, 744.0f, Paper );
    const float k = uiScale(), y = 288.0f;
    DrawLineEx( { ( x + 90.0f ) * k, y * k }, { ( x + 710.0f ) * k, y * k }, 5.0f * k, Fade( Paper, 0.25f ) );
    for ( int i = 1; i <= Stages; i++ )
    {
        const LevelS l = marchStage( i, 1 );
        const float  at = x + 90.0f + 155.0f * float( i - 1 );
        const bool   here = waits && i == m.m_stage, done = waits && i < m.m_stage;
        DrawCircleV( { at * k, y * k }, ( here ? 31.0f + 2.0f * std::sin( 4.0f * m_clock ) : 27.0f ) * k, here ? Gold : Fade( Paper, 0.5f ) );
        DrawCircleV( { at * k, y * k }, 24.0f * k, done ? Green : themeColor( l.m_theme ) );
        write( std::to_string( i ), at, y - 18.0f, 34.0f, WHITE, AlignE::CENTER, 0.8f );
        write( L( l.m_de, l.m_en ), at, y + 38.0f, 19.0f, here ? Gold : Paper, AlignE::CENTER, 0.4f );
    }
    const MarchBestS &best = m_settings.m_marches[m_settings.m_players - 1][m_settings.m_grade];
    write( m_settings.m_players > 1 ? L( "Euer weitester Marsch", "Your farthest together" ) : L( "Dein weitester Marsch", "Your farthest march" ), x + 28.0f, 362.0f, 21.0f, Grey );
    if ( best.m_kills > 0 )
    {
        write( best.m_stages >= Stages ? L( "alle fünf Etappen", "all five stages" ) : best.m_stages == 1 ? L( "eine Etappe", "one stage" ) : ( std::to_string( best.m_stages ) + L( " Etappen", " stages" ) ).c_str(), x + 28.0f, 386.0f, 36.0f, Gold );
        write( ( best.m_soldiers > 0 ? grouped( best.m_soldiers ) + L( " Überlebende  –  ", " survivors  –  " ) : std::string() ) + grouped( best.m_kills ) + L( " Gegner", " enemies" ), x + 28.0f, 430.0f, 22.0f, Paper, AlignE::LEFT, 0.4f );
    }
    else write( L( "noch keiner", "none yet" ), x + 28.0f, 388.0f, 32.0f, Paper );

    const int n = waits ? 3 : 2;
    if ( m_nav.m_up ) m_focus = ( m_focus + n - 1 ) % n;
    if ( m_nav.m_down ) m_focus = ( m_focus + 1 ) % n;
    if ( m_nav.m_up || m_nav.m_down ) m_audio.play( SoundE::MOVE );
    bool go = false, fresh = false;
    if ( waits )
    {
        std::string text = std::string( L( "Weiter mit Etappe ", "Go on with stage " ) ) + std::to_string( m.m_stage );
        if ( m.soldiers() > 0 ) text += "  –  " + grouped( m.soldiers() ) + L( " Kameraden", " comrades" );
        text += std::string( "  –  " ) + gradeName( int( m.m_grade ) ) + ( m.m_players > 1 ? L( ", zu zweit", ", two players" ) : "" );
        go = button( text, x, 488.0f, 800.0f, 60.0f, 0, 27.0f );
        fresh = button( std::string( L( "Neuer Marsch  –  ", "New march  –  " ) ) + gradeName( m_settings.m_grade ), x, 556.0f, 800.0f, 50.0f, 1, 24.0f );
    }
    else fresh = button( L( "Los", "Go" ), x, 498.0f, 800.0f, 62.0f, 0, 32.0f );
    const bool back = button( L( "Zurück", "Back" ), x, waits ? 614.0f : 572.0f, 800.0f, 50.0f, n - 1, 24.0f );
    if ( go )
    {
        m_audio.play( SoundE::OK );
        goOn();
    }
    else if ( fresh )
    {
        m_audio.play( SoundE::OK );
        beginMarch();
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

void Game::drawRoute()
{
    const float               w = uiWidth(), cw = 290.0f, ch = 366.0f, gap = 24.0f, x0 = 0.5f * w - 1.5f * cw - gap, y0 = 182.0f;
    MarchS                   &march = m_settings.m_march;
    const std::vector<RouteE> ways = routesOf( march );
    const int                 n = int( ways.size() );
    if ( n == 0 )
    {
        open( PageE::MARCH );
        return;
    }
    veil( Fade( Ink, std::min( 0.62f, 2.5f * m_pageTime ) ) );
    write( std::string( L( "Etappe ", "Stage " ) ) + std::to_string( march.m_stage - 1 ) + L( " geschafft!", " done!" ), 0.5f * w, 30.0f, 54.0f, Gold, AlignE::CENTER );
    const LevelS next = marchStage( march.m_stage, march.m_seed );
    write( grouped( march.soldiers() ) + L( " Kameraden gehen weiter, ", " comrades go on, " ) + grouped( march.m_fallen ) + L( " sind bisher gefallen.", " have fallen so far." ), 0.5f * w, 92.0f, 24.0f, Paper, AlignE::CENTER, 0.6f );
    write( std::string( L( "Welcher Weg führt zu Etappe ", "Which way to stage " ) ) + std::to_string( march.m_stage ) + L( ", „", ", “" ) + L( next.m_de, next.m_en ) + L( "“?", "”?" ), 0.5f * w, 126.0f, 24.0f, Paper, AlignE::CENTER, 0.6f );
    if ( m_nav.m_left || m_nav.m_up ) m_focus = ( m_focus + n - 1 ) % n;
    if ( m_nav.m_right || m_nav.m_down ) m_focus = ( m_focus + 1 ) % n;
    if ( m_nav.m_left || m_nav.m_right || m_nav.m_up || m_nav.m_down ) m_audio.play( SoundE::MOVE );
    const Vector2 m = uiMouse();
    const bool    moved = std::fabs( m.x - m_lastMouse.x ) + std::fabs( m.y - m_lastMouse.y ) > 0.5f, ready = m_pageTime > 0.7f;
    int           chosen = m_nav.m_ok && ready ? m_focus : -1;
    for ( int i = 0; i < n; i++ )
    {
        const RouteE way = ways[size_t( i )];
        const float  t = std::min( 1.0f, std::max( 0.0f, ( m_pageTime - 0.08f * float( i ) ) * 4.0f ) ), in = 1.0f - ( 1.0f - t ) * ( 1.0f - t );
        const float  x = x0 + float( i ) * ( cw + gap );
        const bool   over = !m_launch.m_hidden && m.x >= x && m.x < x + cw && m.y >= y0 && m.y < y0 + ch;
        if ( over && moved && m_focus != i )
        {
            m_focus = i;
            m_audio.play( SoundE::MOVE, 0.6f );
        }
        const bool  on = m_focus == i;
        const float y = y0 + 500.0f * ( 1.0f - in ) - ( on ? 10.0f + 2.0f * std::sin( 4.0f * m_clock ) : 0.0f );
        panel( x, y, cw, ch, Color{ 30, 36, 58, 255 }, 20.0f, on ? Gold : Fade( Paper, 0.3f ), on ? 5.0f : 2.0f );
        panel( x + 14.0f, y + 14.0f, cw - 28.0f, 128.0f, cardColor( routeCard( way ) ), 14.0f );
        cardIcon( routeCard( way ), x + 0.5f * cw, y + 78.0f, 50.0f );
        write( routeName( way ), x + 0.5f * cw, y + 153.0f, std::min( 26.0f, 26.0f * ( cw - 30.0f ) / textWidth( routeName( way ), 26.0f ) ), on ? Gold : Paper, AlignE::CENTER, 0.6f );
        // What it brings, what it costs.
        panel( x + 14.0f, y + 194.0f, cw - 28.0f, 74.0f, Fade( Green, 0.22f ), 10.0f );
        write( "+", x + 34.0f, y + 211.0f, 34.0f, Green, AlignE::CENTER );
        writeWrapped( routeGain( march, way ), x + 54.0f, y + ( textWidth( routeGain( march, way ), 20.0f ) > cw - 78.0f ? 205.0f : 219.0f ), 20.0f, cw - 78.0f, Paper );
        const bool costs = way != RouteE::REST;
        panel( x + 14.0f, y + 276.0f, cw - 28.0f, 74.0f, Fade( costs ? Red : Grey, 0.22f ), 10.0f );
        write( costs ? "!" : "", x + 34.0f, y + 293.0f, 34.0f, Red, AlignE::CENTER );
        writeWrapped( routeCost( way ), x + 54.0f, y + ( textWidth( routeCost( way ), 20.0f ) > cw - 78.0f ? 287.0f : 301.0f ), 20.0f, cw - 78.0f, costs ? Paper : Grey );
        if ( !m_launch.m_hidden && ready )
        {
            if ( over && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) ) chosen = i;
            if ( IsKeyPressed( KEY_ONE + i ) || IsKeyPressed( KEY_KP_1 + i ) ) chosen = i;
        }
    }
    // Who marches along.
    float cx = 0.5f * w - 24.0f * float( Trades - 1 ) - 24.0f;
    static const CardE Icons[Trades] = { CardE::SNIPER, CardE::FLAMER, CardE::MEDIC };
    for ( int t = 0; t < Trades; t++ )
    {
        int have = 0;
        for ( int p = 0; p < march.m_players; p++ ) have += march.m_pack[p].m_trade[t];
        panel( cx, 566.0f, 44.0f, 44.0f, Fade( cardColor( Icons[t] ), have ? 0.95f : 0.25f ), 9.0f, Fade( Paper, 0.3f ), 1.5f );
        cardIcon( Icons[t], cx + 22.0f, 588.0f, 15.0f );
        write( std::to_string( have ), cx + 43.0f, 590.0f, 21.0f, have ? WHITE : Grey, AlignE::RIGHT );
        cx += 52.0f;
    }
    write( L( "Der Marsch ist gespeichert: Du kannst jederzeit aufhören und später weitergehen.", "The march is saved: you can stop at any time and go on later." ), 0.5f * w, 624.0f, 20.0f, Paper, AlignE::CENTER, 0.6f );
    drawHints( m_touch ? L( "Tippe auf einen Weg", "Tap a way" ) : m_pad ? L( "Steuerkreuz  Wählen      A  Losgehen      B  Aufhören", "D-pad  Choose      A  Go      B  Stop" )
                                                           : L( "Pfeile  Wählen      Enter oder 1, 2, 3  Losgehen      Esc  Aufhören", "Arrows  Choose      Enter or 1, 2, 3  Go      Esc  Stop" ) );
    if ( ( backTap( L( "Später weiter", "Go on later" ) ) || m_nav.m_back ) && ready )
    {
        m_audio.play( SoundE::BACK );
        open( PageE::MARCH );
        return;
    }
    if ( chosen < 0 ) return;
    march.m_route = ways[size_t( chosen )];
    save();
    m_audio.play( SoundE::STAR );
    m_nav = NavS{};
    beginStage();
}

void Game::drawMarchEnd()
{
    const float   w = uiWidth(), x = 0.5f * w - 300.0f, top = 96.0f, bottom = 626.0f;
    const MarchS &m = m_marched;
    const int     done = std::min( m.m_stage - 1, Stages );
    const bool    won = done == Stages;
    veil( Fade( Ink, std::min( 0.5f, 1.5f * m_pageTime ) ) );
    panel( x, top, 600.0f, bottom - top, Fade( Color{ 22, 28, 48, 255 }, 0.93f ), 22.0f, Fade( won ? Gold : Blue, 0.8f ), 3.0f );
    write( won ? L( "Durchmarschiert!", "Marched through!" ) : L( "Ende des Marschs", "End of the march" ), 0.5f * w, top + 16.0f, 54.0f, won ? Gold : Paper, AlignE::CENTER );
    write( std::string( gradeName( int( m.m_grade ) ) ) + ( m.m_players > 1 ? L( "  –  zu zweit", "  –  two players" ) : "" ), 0.5f * w, top + 80.0f, 23.0f, Grey, AlignE::CENTER, 0.4f );
    const float k = uiScale();
    for ( int i = 0; i < Stages; i++ )
    {
        const float at = 0.5f * w + 92.0f * ( float( i ) - 2.0f ), pop = std::max( 0.0f, 1.0f - 5.0f * std::max( 0.0f, m_pageTime - 0.4f - 0.18f * float( i ) ) );
        const bool  there = i < done && m_pageTime > 0.4f + 0.18f * float( i );
        DrawCircleV( { at * k, ( top + 146.0f ) * k }, ( 26.0f + 14.0f * ( there ? pop : 0.0f ) ) * k, there ? Green : i == done ? Red : Fade( Paper, 0.18f ) );
        write( std::to_string( i + 1 ), at, top + 128.0f, 34.0f, there || i == done ? WHITE : Grey, AlignE::CENTER, 0.8f );
        if ( there && m_starsShown <= i )
        {
            m_starsShown = i + 1;
            m_audio.play( SoundE::STAR, 0.9f, 0.9f + 0.1f * float( i ) );
        }
    }
    float y = top + 196.0f;
    auto  line = [&]( const char *name, const std::string &value, Color c )
    {
        write( name, x + 60.0f, y, 25.0f, Paper, AlignE::LEFT, 0.3f );
        write( value, x + 540.0f, y, 25.0f, c, AlignE::RIGHT, 0.5f );
        y += 34.0f;
    };
    line( L( "Geschaffte Etappen", "Stages done" ), std::to_string( done ) + " / " + std::to_string( Stages ), Gold );
    if ( won ) line( L( "Überlebende", "Survivors" ), grouped( m.soldiers() ), Gold );
    line( L( "Gefallene", "Fallen" ), grouped( m.m_fallen ), Paper );
    line( L( "Besiegte Gegner", "Enemies beaten" ), grouped( m.m_kills ), Paper );
    line( L( "Zeit", "Time" ), clockText( m.m_time ), Paper );
    if ( m_record ) write( L( "Neuer Bestwert!", "New record!" ), 0.5f * w, y + 6.0f, 27.0f, Green, AlignE::CENTER );
    if ( m_nav.m_left || m_nav.m_right || m_nav.m_up || m_nav.m_down )
    {
        m_focus = 1 - m_focus;
        m_audio.play( SoundE::MOVE );
    }
    bool fresh = button( L( "Neuer Marsch", "New march" ), x + 30.0f, bottom - 72.0f, 264.0f, 54.0f, 0, 26.0f );
    bool back = button( L( "Zurück", "Back" ), x + 306.0f, bottom - 72.0f, 264.0f, 54.0f, 1, 26.0f );
    fresh = fresh || m_nav.m_other;
    back = back || m_nav.m_back;
    if ( m_pageTime < 0.5f || !( fresh || back ) ) return;
    m_audio.play( SoundE::OK );
    if ( fresh ) beginMarch();
    else open( PageE::MARCH );
}

} // namespace adinfantry
