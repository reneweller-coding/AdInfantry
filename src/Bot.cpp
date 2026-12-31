/**
 * @file Bot.cpp
 * @brief The computer player; see Bot.h.
 * @author Rene Weller
 */
#include "Bot.h"

#include <algorithm>
#include <cmath>

namespace adinfantry
{

float Bot::worth( const World &world, const GateS &g ) const
{
    // In soldiers, roughly.
    const float n = float( world.count() );
    if ( g.m_ice > 0.6f * g.m_iceMax && g.m_s < 4.0f ) return 0.0f;   // still frozen: too late
    switch ( g.m_kind )
    {
    case GateE::PLUS: return float( g.m_value );
    case GateE::TIMES: return n;
    case GateE::PERCENT: return 0.01f * float( g.m_value ) * n;
    case GateE::MINUS: return -float( g.m_value );
    case GateE::RAPID: return 0.15f * n;
    case GateE::CHARGE: return 5.0f * float( g.m_value );
    default: return world.squad( m_player ).trade( TradeE( int( g.m_kind ) - int( GateE::SNIPER ) ) ) < MaxTrade ? 0.14f * n + 25.0f : 0.1f * n;
    }
}

float Bot::stand( const World &world, const std::vector<GateS> &gates, float side ) const
{
    for ( size_t i = 0; i < gates.size(); i++ )
    {
        const GateS &g = gates[i];
        if ( g.m_done || g.m_maxHp > 0 || g.m_s < -0.5f ) continue;
        if ( g.m_s > ( g.m_half ? 7.5f : 2.6f ) ) break;
        if ( g.m_half == 1 && i + 1 < gates.size() ) return side * ( worth( world, g ) > worth( world, gates[i + 1] ) ? SquadReach : PairInnerX );
        if ( g.m_kind == GateE::MINUS ) return side * ( ChannelX - 3.1f );   // out of its way
        break;
    }
    return side * ChannelX;
}

float Bot::dodge( const World &world, float target ) const
{
    const SquadS &me = world.squad( m_player );
    auto          leave = [&]( float x, float half )
    {
        const float reach = half + me.m_halfWidth + 0.35f;
        if ( std::fabs( target - x ) >= reach ) return;
        // To the nearer side, unless the wall is in the way.
        const float a = x - reach, b = x + reach;
        const bool  left = a > -SquadReach && ( b > SquadReach || std::fabs( a - me.m_x ) < std::fabs( b - me.m_x ) );
        target = left ? a : std::min( b, SquadReach );
    };
    for ( const FireS &f : world.fires() ) if ( f.m_time > 0.4f ) leave( f.m_x, FireHalf );
    for ( const RockS &r : world.rocks() ) if ( !r.m_frost ) leave( r.m_x, r.m_by == GiantE::FIRE ? FireHalf : RockRadius );
    return target;
}

void Bot::decide( const World &world )
{
    std::normal_distribution<float> noise( 0.0f, 1.0f );
    const SquadS &me = world.squad( m_player );
    const bool    casual = m_skill == SkillE::CASUAL, two = world.players() > 1;
    const bool    collector = two && m_player == 1, holder = two && m_player == 0;
    const float   dps = std::max( 1.0f, world.damagePerSecond( m_player ) );
    const float   front = world.front() + ( casual ? 2.0f * noise( m_rng ) : 0.0f );
    const float   speed = std::max( 0.5f, world.level().m_speed * 1.25f );

    // The right channel: gates already on their way, or a barrier that breaks soon enough.
    bool         running = false;
    const GateS *barrier = nullptr;
    float        prize = 0.0f;
    for ( const GateS &g : world.right() )
    {
        if ( g.m_maxHp > 0 && g.m_hp > 0 )
        {
            if ( barrier ) break;
            barrier = &g;
            continue;
        }
        if ( g.m_done || g.m_maxHp > 0 ) continue;
        if ( !barrier && g.m_s > 0.0f ) running = true;
        if ( barrier && g.m_half != 2 ) prize += worth( world, g );
    }
    // A special gate on the left that is worth the way.
    float special = 0.0f;
    for ( const GateS &g : world.left() )
    {
        if ( g.m_s > 14.0f ) break;
        if ( !g.m_done && g.m_s > 1.0f && g.m_kind != GateE::PLUS && g.m_kind != GateE::MINUS ) special = std::max( special, worth( world, g ) );
    }

    // How much time is left until the crowd arrives, seen from where the squad must be back in the lane.
    const float room = ( front - ( collector ? 2.0f : casual ? 9.0f : 7.0f ) ) / speed;
    m_plan = PlanE::FIGHT;
    if ( running && front > 1.5f && !collector ) m_plan = PlanE::RIGHT;
    else if ( room > 0.0f )
    {
        const float need = barrier ? float( barrier->m_hp ) / dps + 3.2f : 1e9f;
        // With a head count this small the +1 gates grow faster than anything. What falls at once is worth it anyway: more waits behind.
        const bool  worthy = barrier && ( prize > 0.25f * float( world.count() ) * std::min( 1.0f, need / 8.0f ) || ( !casual && float( barrier->m_hp ) < 1.5f * dps ) );
        const float left = 14.4f * float( world.level().m_leftValue ) + special;
        if ( worthy && !collector && need < room * ( casual ? 0.9f : 1.0f ) ) m_plan = PlanE::RIGHT;
        else if ( !holder && room > ( casual ? 2.0f : 1.4f ) && ( collector || left > 0.04f * float( world.count() ) ) ) m_plan = PlanE::LEFT;
    }
    if ( holder && front > 60.0f && !barrier ) m_plan = PlanE::FIGHT;

    if ( m_plan == PlanE::RIGHT ) m_target = stand( world, world.right(), 1.0f );
    if ( m_plan == PlanE::LEFT ) m_target = stand( world, world.left(), -1.0f );
    if ( m_plan == PlanE::FIGHT )
    {
        // Where the crowd is nearest and thickest; runners count in the channels too.
        constexpr int   Bins = 13;
        constexpr float Edge = 9.75f;
        auto            binOf = []( float x ) { return std::min( std::max( int( ( x + Edge ) / 1.5f ), 0 ), Bins - 1 ); };
        float           bins[Bins] = {};
        for ( const EnemyS &e : world.enemies() )
        {
            if ( e.m_s > front + 9.0f && !( e.m_s < 26.0f && e.m_kind != EnemyE::PLAIN ) ) continue;
            float w = float( std::min( e.m_hp, 64 ) );
            if ( e.m_kind == EnemyE::RUNNER ) w *= 4.0f;
            if ( e.m_kind == EnemyE::BARREL ) w = 40.0f;
            if ( e.m_kind == EnemyE::SHIELD && !casual ) w *= 0.4f;   // the gaps between the shields first
            bins[binOf( e.m_x )] += w / ( 3.0f + std::max( 0.0f, e.m_s ) );
        }
        for ( const BossS &o : world.bosses() )
        {
            if ( o.m_s < 34.0f && o.open() ) bins[binOf( o.m_x )] += 400.0f / ( 3.0f + std::max( 0.0f, o.m_s ) );
        }
        const int reach = std::max( 0, int( me.m_halfWidth / 1.5f ) );
        float     best = -1.0f, bestX = me.m_x;
        for ( int b = 0; b < Bins; b++ )
        {
            float sum = 0.0f;
            for ( int k = std::max( 0, b - reach ); k <= std::min( Bins - 1, b + reach ); k++ ) sum += bins[k];
            const float x = -Edge + 0.75f + 1.5f * float( b );
            sum *= 1.0f - 0.02f * std::fabs( x - me.m_x );
            if ( two ) sum *= 1.0f - 0.25f * std::max( 0.0f, 1.0f - std::fabs( x - world.squad( 1 - m_player ).m_x ) / 3.0f );   // not where the friend stands
            if ( sum > best )
            {
                best = sum;
                bestX = x;
            }
        }
        const float side = world.flank() < 22.0f ? SquadReach : 5.0f;
        m_target = std::min( std::max( bestX, -side ), side );
    }
    if ( casual ) m_target += 0.5f * noise( m_rng );
    // A beginner sees two stones out of three coming.
    if ( world.rocks().empty() ) m_awake = !casual || m_rng() % 3 != 0;
    if ( m_awake ) m_target = dodge( world, m_target );

    m_strike = false;
    // The third star of some levels asks for a victory without the air strike.
    const bool without = !casual && !world.level().m_endless && world.level().m_task.m_type == TaskE::NO_STRIKE;
    if ( world.strikeCharge() >= 1.0f && m_player == 0 && !without )
    {
        int inReach = 0;
        for ( const EnemyS &e : world.enemies() ) inReach += e.m_s > 3.0f && e.m_s < 34.0f ? 1 : 0;
        m_strike = inReach > 350 && ( front < ( casual ? 7.0f : 11.0f ) );
        for ( const BossS &o : world.bosses() ) m_strike = m_strike || ( o.m_s > 5.0f && o.m_s < 28.0f );
    }
}

InputS Bot::play( const World &world, float dt )
{
    InputS in;
    if ( m_skill == SkillE::IDLE ) return in;
    m_wait -= dt;
    if ( m_wait <= 0.0f )
    {
        m_wait = m_skill == SkillE::CASUAL ? 0.55f : 0.12f;
        decide( world );
        in.m_strike = m_strike;
    }
    const float d = m_target - world.squad( m_player ).m_x;
    const float pace = m_skill == SkillE::CASUAL ? 0.75f : 1.0f;
    in.m_move = std::min( std::max( d * 0.9f, -pace ), pace );
    return in;
}

int Bot::pick( const World &world )
{
    const std::vector<CardE> &offer = world.offer();
    if ( offer.empty() || m_skill == SkillE::IDLE ) return 0;
    if ( m_skill == SkillE::CASUAL ) return int( m_rng() % unsigned( offer.size() ) );
    // What helped most in trial games comes first.
    static constexpr float Value[Cards] = { 6.0f, 9.0f, 8.0f, 6.0f, 5.0f, 7.0f, 7.0f, 6.0f, 3.0f, 7.5f, 4.0f, 3.0f, 5.5f, 2.0f, 4.0f, 9.5f };
    int                    best = 0;
    for ( int i = 1; i < int( offer.size() ); i++ )
    {
        if ( Value[int( offer[size_t( i )] )] > Value[int( offer[size_t( best )] )] ) best = i;
    }
    return best;
}

int Bot::route( const MarchS &march )
{
    // Back come the fallen when they are worth it; else a beginner takes any way, a practised one soldiers before specialists.
    const std::vector<RouteE> all = routesOf( march );
    if ( all.empty() ) return -1;
    if ( march.m_back * 4 > march.soldiers() ) return int( all.size() ) - 1;
    if ( m_skill != SkillE::GOOD ) return int( m_rng() % unsigned( all.size() - 1 ) );
    int best = 0, most = -1;
    for ( size_t i = 0; i < all.size(); i++ )
    {
        static const int Worth[Routes] = { 0, 3, 2, 3, 4, 2 };
        if ( Worth[int( all[i] )] > most ) most = Worth[int( all[best = int( i )] )];
    }
    return best;
}

} // namespace adinfantry
