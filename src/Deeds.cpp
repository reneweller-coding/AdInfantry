/**
 * @file Deeds.cpp
 * @brief Achievements and statistics; see Deeds.h.
 * @author Rene Weller
 */
#include "Deeds.h"

#include "Lang.h"
#include "Texts.h"
#include "Ui.h"

#include <algorithm>

namespace adinfantry
{

const char *deedName( DeedE deed )
{
    switch ( deed )
    {
    case DeedE::FIRST_WIN: return L( "Erster Sieg", "First victory" );
    case DeedE::LEVELS: return L( "Durch das letzte Tor", "Through the last gate" );
    case DeedE::HARD: return L( "Harte Schule", "School of hard knocks" );
    case DeedE::NO_LOSS: return L( "Alle wieder da", "Everybody home" );
    case DeedE::HANDMADE: return L( "Handarbeit", "Made by hand" );
    case DeedE::STARS: return L( "Sternensammler", "Stargazer" );
    case DeedE::DUO: return L( "Zu zweit", "Two of us" );
    case DeedE::SQUAD: return L( "Völkerwanderung", "Mass migration" );
    case DeedE::BLAST: return L( "Knalleffekt", "With a bang" );
    case DeedE::KILLS: return L( "Hunderttausend", "A hundred thousand" );
    case DeedE::MILLION: return L( "Eine Million", "A million" );
    case DeedE::BARRIERS: return L( "Abrissbirne", "Wrecking ball" );
    case DeedE::SAVED: return L( "Lebensretter", "Lifesaver" );
    case DeedE::CREW: return L( "Voll besetzt", "Full crew" );
    case DeedE::GIANTS: return L( "Riesentöter", "Giant slayer" );
    case DeedE::THAW: return L( "Tauwetter", "Thaw" );
    case DeedE::BURNT: return L( "Eigentor", "Own goal" );
    case DeedE::WAVES: return L( "Wellenbrecher", "Breakwater" );
    case DeedE::FAR: return L( "Kein Land in Sicht", "No land in sight" );
    case DeedE::DAILY: return L( "Tagwerk", "A day's work" );
    case DeedE::WEEK: return L( "Eine ganze Woche", "A whole week" );
    case DeedE::MARCH: return L( "Unterwegs", "On the road" );
    case DeedE::MARCHED: return L( "Durchmarschiert", "Marched through" );
    default: return L( "Eiserner Marsch", "Iron march" );
    }
}

const char *deedText( DeedE deed )
{
    switch ( deed )
    {
    case DeedE::FIRST_WIN: return L( "Gewinne ein Level.", "Win a level." );
    case DeedE::LEVELS: return L( "Gewinne alle 20 Level.", "Win all 20 levels." );
    case DeedE::HARD: return L( "Gewinne 10 Level auf Schwer.", "Win 10 levels on hard." );
    case DeedE::NO_LOSS: return L( "Gewinne ab Level 6 eins ohne Gefallene.", "Win a level from 6 on without a loss." );
    case DeedE::HANDMADE: return L( "Gewinne ab Level 6 eins ohne Luftschlag.", "Win a level from 6 on without a strike." );
    case DeedE::STARS: return L( "Sammle 40 Sterne.", "Collect 40 stars." );
    case DeedE::DUO: return L( "Gewinne ein Level zu zweit.", "Win a level with two players." );
    case DeedE::SQUAD: return L( "Führe 10.000 Kameraden auf einmal an.", "Lead 10,000 comrades at once." );
    case DeedE::BLAST: return L( "Erwische 100 Gegner mit einem Fass.", "Fell 100 enemies with a single barrel." );
    case DeedE::KILLS: return L( "Besiege insgesamt 100.000 Gegner.", "Beat 100,000 enemies in all." );
    case DeedE::MILLION: return L( "Besiege insgesamt eine Million Gegner.", "Beat a million enemies in all." );
    case DeedE::BARRIERS: return L( "Zerschieße 100 Sperren.", "Shoot down 100 barriers." );
    case DeedE::SAVED: return L( "Sanitäter holen 1.000 Gefallene zurück.", "Your medics bring back 1,000 fallen." );
    case DeedE::CREW: return L( "Habe alle drei Spezialisten dabei.", "Have all three specialists along." );
    case DeedE::GIANTS: return L( "Besiege jeden der vier Riesen.", "Beat each of the four giants." );
    case DeedE::THAW: return L( "Schieß 50 eingefrorene Tore frei.", "Shoot 50 frozen gates free." );
    case DeedE::BURNT: return L( "Lass 300 Rote im eigenen Feuer verbrennen.", "Let 300 reds burn in their giant's fire." );
    case DeedE::WAVES: return L( "Erreiche Welle 15 im Endlosmodus.", "Reach wave 15 in the endless mode." );
    case DeedE::FAR: return L( "Erreiche Welle 30 im Endlosmodus.", "Reach wave 30 in the endless mode." );
    case DeedE::DAILY: return L( "Spiele einen Tageslauf.", "Play a daily run." );
    case DeedE::WEEK: return L( "Spiele den Tageslauf an 7 Tagen.", "Play the daily run on 7 days." );
    case DeedE::MARCH: return L( "Schaffe drei Etappen eines Durchmarschs.", "Get through three stages of a march." );
    case DeedE::MARCHED: return L( "Schaffe alle fünf Etappen, ab Normal.", "Get through all five, from normal on." );
    default: return L( "Schaffe alle fünf Etappen auf Schwer.", "Get through all five stages on hard." );
    }
}

long long deedGoal( DeedE deed )
{
    switch ( deed )
    {
    case DeedE::LEVELS: return 20;
    case DeedE::HARD: return 10;
    case DeedE::STARS: return 40;
    case DeedE::SQUAD: return 10000;
    case DeedE::BLAST: return 100;
    case DeedE::KILLS: return 100000;
    case DeedE::MILLION: return 1000000;
    case DeedE::BARRIERS: return 100;
    case DeedE::SAVED: return 1000;
    case DeedE::CREW: return 3;
    case DeedE::GIANTS: return Giants;
    case DeedE::THAW: return 50;
    case DeedE::BURNT: return 300;
    case DeedE::WAVES: return 15;
    case DeedE::FAR: return 30;
    case DeedE::WEEK: return 7;
    case DeedE::MARCH: return 3;
    case DeedE::MARCHED:
    case DeedE::IRON: return Stages;
    default: return 1;
    }
}

long long deedValue( DeedE deed, const SettingsS &s )
{
    long long v = 0;
    auto      stat = [&s]( StatE i ) { return s.m_stat[int( i )]; };
    auto      wins = [&s]( int g )
    {
        int n = 0;
        for ( const auto &l : s.m_stars ) n += ( g < 0 ? l[0] | l[1] | l[2] : l[g] ) & STAR_WIN;
        return n;
    };
    switch ( deed )
    {
    case DeedE::FIRST_WIN:
    case DeedE::LEVELS: v = wins( -1 ); break;
    case DeedE::HARD: v = wins( int( GradeE::HARD ) ); break;
    case DeedE::NO_LOSS: v = stat( StatE::CLEAN ); break;
    case DeedE::HANDMADE: v = stat( StatE::HANDMADE ); break;
    case DeedE::STARS: v = s.starsWon(); break;
    case DeedE::DUO: v = stat( StatE::DUO ); break;
    case DeedE::SQUAD:
        v = stat( StatE::BEST_SQUAD );
        for ( const auto &l : s.m_bestCount ) for ( int n : l ) v = std::max<long long>( v, n );
        break;
    case DeedE::BLAST: v = stat( StatE::BEST_BLAST ); break;
    case DeedE::KILLS:
    case DeedE::MILLION: v = s.m_totalKills; break;
    case DeedE::BARRIERS: v = stat( StatE::BARRIERS ); break;
    case DeedE::SAVED: v = stat( StatE::SAVED ); break;
    case DeedE::CREW: v = stat( StatE::BEST_CREW ); break;
    case DeedE::GIANTS:
        for ( int g = 0; g < Giants; g++ ) v += s.m_stat[int( StatE::STONE ) + g] > 0 ? 1 : 0;
        break;
    case DeedE::THAW: v = stat( StatE::THAWED ); break;
    case DeedE::BURNT: v = stat( StatE::BURNT ); break;
    case DeedE::WAVES:
    case DeedE::FAR:
        v = stat( StatE::BEST_WAVE );
        for ( const RunS &r : s.m_old ) v = std::max<long long>( v, r.m_wave );
        for ( const auto &p : s.m_endless ) for ( const RunS &r : p ) v = std::max<long long>( v, r.m_wave );
        break;
    case DeedE::DAILY:
    case DeedE::WEEK: v = std::max<long long>( stat( StatE::DAYS ), (long long)s.m_days.size() ); break;
    default:
        // The march: the farthest one, for two of them from a certain grade on.
        for ( const auto &p : s.m_marches )
        {
            for ( int g = deed == DeedE::IRON ? 2 : deed == DeedE::MARCHED ? 1 : 0; g < Grades; g++ ) v = std::max<long long>( v, p[g].m_stages );
        }
        break;
    }
    return std::min( v, deedGoal( deed ) );
}

bool deedDone( DeedE deed, const SettingsS &s )
{
    return s.m_deeds[int( deed )] != 0 || deedValue( deed, s ) >= deedGoal( deed );
}

void addGame( SettingsS &s, const World &world )
{
    const TallyS &t = world.tally();
    const LevelS &l = world.level();
    auto          add = [&s]( StatE i, long long v ) { s.m_stat[int( i )] += v; };
    auto          top = [&s]( StatE i, long long v ) { s.m_stat[int( i )] = std::max( s.m_stat[int( i )], v ); };
    s.m_totalKills += world.kills();
    add( StatE::GAMES, 1 );
    add( StatE::TIME, (long long)world.time() );
    add( StatE::GATES, t.m_gates );
    add( StatE::BARRIERS, t.m_barriers );
    add( StatE::BARRELS, t.m_barrels );
    add( StatE::POWDERED, t.m_powdered );
    add( StatE::STRIKES, t.m_strikes );
    add( StatE::FALLEN, t.m_fallen );
    add( StatE::SAVED, t.m_saved );
    add( StatE::THAWED, t.m_thawed );
    add( StatE::BURNT, t.m_burnt );
    for ( int g = 0; g < Giants; g++ ) s.m_stat[int( StatE::STONE ) + g] += t.m_giants[g];
    top( StatE::BEST_SQUAD, world.best() );
    top( StatE::BEST_BLAST, t.m_blast );
    if ( l.m_endless && !l.m_day ) top( StatE::BEST_WAVE, world.wave() );
    for ( int p = 0; p < world.players(); p++ )
    {
        int kinds = 0;
        for ( int k = 0; k < Trades; k++ ) kinds += world.squad( p ).trade( TradeE( k ) ) > 0 ? 1 : 0;
        top( StatE::BEST_CREW, kinds );
    }
    if ( world.state() != StateE::WON || l.m_number == 0 ) return;
    add( StatE::WINS, 1 );
    if ( l.m_number > 5 && t.m_fallen == 0 ) add( StatE::CLEAN, 1 );
    if ( l.m_number > 5 && t.m_strikes == 0 ) add( StatE::HANDMADE, 1 );
    if ( world.players() > 1 ) add( StatE::DUO, 1 );
}

std::vector<DeedE> newDeeds( SettingsS &s, const SettingsS &now )
{
    std::vector<DeedE> out;
    for ( int d = 0; d < Deeds; d++ )
    {
        if ( s.m_deeds[d] || deedValue( DeedE( d ), now ) < deedGoal( DeedE( d ) ) ) continue;
        s.m_deeds[d] = 1;
        out.push_back( DeedE( d ) );
    }
    return out;
}

std::vector<StatLineS> statLines( const SettingsS &s )
{
    auto       n = [&s]( StatE i ) { return grouped( s.m_stat[int( i )] ); };
    const long long minutes = s.m_stat[int( StatE::TIME )] / 60;
    int        won = 0;
    for ( int d = 0; d < Deeds; d++ ) won += deedDone( DeedE( d ), s ) ? 1 : 0;
    return { { L( "Spiele", "Games" ), n( StatE::GAMES ) },
             { L( "Im Gefecht", "In battle" ), minutes < 60 ? std::to_string( minutes ) + " min" : std::to_string( minutes / 60 ) + " h " + std::to_string( minutes % 60 ) + " min" },
             { L( "Gewonnene Level", "Levels won" ), n( StatE::WINS ) },
             { L( "Sterne", "Stars" ), std::to_string( s.starsWon() ) },
             { L( "Erfolge", "Achievements" ), std::to_string( won ) + " / " + std::to_string( Deeds ) },
             { L( "Besiegte Gegner", "Enemies beaten" ), grouped( s.m_totalKills ) },
             { L( "Gefallene Kameraden", "Fallen comrades" ), n( StatE::FALLEN ) },
             { L( "Von Sanitätern gerettet", "Saved by medics" ), n( StatE::SAVED ) },
             { L( "Größter Trupp", "Largest squad" ), grouped( std::max( s.m_stat[int( StatE::BEST_SQUAD )], 0LL ) ) },
             { L( "Durchlaufene Tore", "Gates taken" ), n( StatE::GATES ) },
             { L( "Zerschossene Sperren", "Barriers shot down" ), n( StatE::BARRIERS ) },
             { L( "Luftschläge", "Air strikes" ), n( StatE::STRIKES ) },
             { L( "Pulverfässer", "Powder barrels" ), n( StatE::BARRELS ) },
             { L( "Gegner mit Fässern erwischt", "Enemies felled by barrels" ), n( StatE::POWDERED ) },
             { L( "Bestes einzelnes Fass", "Best single barrel" ), n( StatE::BEST_BLAST ) },
             { L( "Steinriesen", "Stone giants" ), n( StatE::STONE ) },
             { L( "Sandriesen", "Sand giants" ), n( StatE::SAND ) },
             { L( "Eisriesen", "Ice giants" ), n( StatE::ICE ) },
             { L( "Feuerriesen", "Fire giants" ), n( StatE::FIRE ) },
             { L( "Tageslauf gespielt an Tagen", "Days with a daily run" ), grouped( std::max<long long>( s.m_stat[int( StatE::DAYS )], (long long)s.m_days.size() ) ) } };
}

} // namespace adinfantry
