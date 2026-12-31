/**
 * @file March.cpp
 * @brief The march's stages and ways; see March.h.
 *
 * The gates give a fixed, modest number of soldiers, so those who come along are most of a squad: a stage begins with
 * about half of what it needs in the end. The factors in Hard come from `--march-tune`: how hard a stage may be so that
 * nine of ten players who got that far master it, with the squads they arrive with. Normal is what both computer
 * players master, hard what the better of them just does.
 *
 * @author Rene Weller
 */
#include "March.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace adinfantry
{

namespace
{

float Hard[MaxPlayers][Grades][Stages] = {
    { { 2.8f, 3.1f, 4.8f, 5.0f, 6.6f }, { 4.3f, 4.2f, 6.8f, 7.1f, 9.5f }, { 5.0f, 4.8f, 7.5f, 8.2f, 12.0f } },
    { { 7.0f, 4.5f, 6.4f, 9.7f, 14.2f }, { 10.0f, 8.3f, 10.2f, 15.4f, 26.0f }, { 11.5f, 9.9f, 14.3f, 24.0f, 40.0f } },
};

} // namespace

float &marchHard( int players, GradeE grade, int stage )
{
    return Hard[players > 1 ? 1 : 0][size_t( grade )][size_t( std::min( std::max( stage, 1 ), Stages ) - 1 )];
}

MarchS newMarch( GradeE grade, int players, unsigned seed )
{
    MarchS m;
    m.m_stage = 1;
    m.m_grade = grade;
    m.m_players = players;
    m.m_seed = seed;
    return m;
}

std::vector<RouteE> routesOf( const MarchS &march )
{
    if ( march.m_stage < 2 || march.m_stage > Stages ) return {};
    // No specialist whom no squad has room for.
    std::vector<RouteE> some;
    for ( int r = 1; r < Routes; r++ )
    {
        const int trade = r - int( RouteE::SNIPER );
        bool      room = trade >= Trades;
        for ( int p = 0; p < march.m_players && !room; p++ ) room = march.m_pack[p].m_trade[trade] < MaxTrade;
        if ( room ) some.push_back( RouteE( r ) );
    }
    std::mt19937 dice( march.m_seed * 7919u + unsigned( march.m_stage ) );
    for ( size_t i = some.size(); i > 1; i-- ) std::swap( some[i - 1], some[dice() % unsigned( i )] );
    return { some[0], some[1], RouteE::REST };
}

void packFor( const MarchS &march, RouteE route, PackS out[MaxPlayers] )
{
    const int trade = int( route ) - int( RouteE::SNIPER );
    for ( int p = 0; p < MaxPlayers; p++ )
    {
        out[p] = march.m_pack[p];
        if ( p >= march.m_players || out[p].m_soldiers <= 0 ) continue;
        if ( route == RouteE::REST ) out[p].m_soldiers += march.m_back / march.m_players;
        if ( route == RouteE::RECRUITS ) out[p].m_soldiers += std::max( 5, out[p].m_soldiers / 4 );
        if ( trade >= 0 && trade < Trades ) out[p].m_trade[trade] = std::min( out[p].m_trade[trade] + 1, MaxTrade );
    }
}

LevelS marchLevel( const MarchS &march, RouteE route )
{
    LevelS l = marchStage( march.m_stage, march.m_seed );
    l.m_grade = march.m_grade;
    l.m_hard = marchHard( march.m_players, march.m_grade, march.m_stage );
    packFor( march, route, l.m_pack );
    const size_t last = l.m_column.size() - 1;
    switch ( route )
    {
    case RouteE::SNIPER:
        for ( SegmentS &s : l.m_column ) s.m_count += 2 * s.m_count / 5;
        break;
    case RouteE::FLAMER:
        for ( size_t i = 1; i <= last; i++ ) l.m_column[i].m_runners += 16;
        break;
    case RouteE::MEDIC:
        for ( size_t i = 1; i <= last; i++ ) l.m_column[i].m_shields += 14;
        break;
    case RouteE::RECRUITS:
        for ( size_t i = 1; i <= last; i++ ) l.m_column[i].m_brutes += 10;
        break;
    case RouteE::STRIKE:
        l.m_charge = 1.0f;
        l.m_radio = 1.8f;
        for ( size_t i = last; i-- > 1; )
        {
            if ( l.m_column[i].m_boss > 0 ) continue;
            l.m_column[i].m_boss = std::max( 500, l.m_column[last].m_boss / 12 );
            l.m_column[i].m_giant = int( ( march.m_seed / 3u + unsigned( march.m_stage ) ) % unsigned( Giants ) );
            break;
        }
        break;
    default: break;
    }
    return l;
}

void arrive( MarchS &march, const World &world )
{
    march.m_fallen += world.tally().m_fallen;
    march.m_kills += world.kills();
    march.m_time += int( world.time() );
    if ( world.state() != StateE::WON ) return;
    march.m_stage++;
    march.m_route = RouteE::COUNT;
    march.m_back = world.tally().m_fallen * 3 / 5;
    int all = 0;
    for ( int p = 0; p < march.m_players; p++ )
    {
        march.m_pack[p] = world.pack( p );
        all += march.m_pack[p].m_soldiers;
    }
    for ( int p = 0; p < march.m_players; p++ ) march.m_pack[p].m_soldiers = std::max( 1, ( all + ( p == 0 ? march.m_players - 1 : 0 ) ) / march.m_players );
}

} // namespace adinfantry
