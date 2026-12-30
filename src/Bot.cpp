/**
 * @file Bot.cpp
 * @brief The computer player; see Bot.h.
 * @author Rene Weller
 */
#include "Bot.h"

#include <algorithm>
#include <cmath>

namespace headcount
{

void Bot::decide( const World &world )
{
    std::normal_distribution<float> noise( 0.0f, 1.0f );
    const bool  casual = m_skill == SkillE::CASUAL;
    const float dps = std::max( 1.0f, world.damagePerSecond() );
    const float front = world.front() + ( casual ? 2.0f * noise( m_rng ) : 0.0f );
    const float speed = std::max( 0.5f, world.level().m_speed * 1.25f );

    // The right channel: gates already on their way, or a barrier that breaks soon enough.
    bool         running = false;
    const GateS *barrier = nullptr;
    int          prize = 0;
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
        if ( barrier ) prize += g.m_value;
    }

    // How much time is left until the crowd arrives, seen from where the squad must be back in the lane.
    const float room = ( front - ( casual ? 9.0f : 7.0f ) ) / speed;
    m_plan = PlanE::FIGHT;
    if ( running && front > 1.5f ) m_plan = PlanE::RIGHT;
    else if ( room > 0.0f )
    {
        const float need = barrier ? float( barrier->m_hp ) / dps + 3.2f : 1e9f;
        // With a head count this small the +1 gates grow faster than anything.
        const bool worth = barrier && float( prize ) > 0.25f * float( world.count() ) * std::min( 1.0f, need / 8.0f );
        if ( worth && need < room * ( casual ? 0.9f : 1.15f ) + ( m_plan == PlanE::RIGHT ? 2.0f : 0.0f ) ) m_plan = PlanE::RIGHT;
        else if ( room > ( casual ? 2.0f : 1.4f ) && 2.4f * float( world.level().m_leftValue ) * 6.0f > 0.04f * float( world.count() ) ) m_plan = PlanE::LEFT;
    }

    if ( m_plan == PlanE::RIGHT ) m_target = ChannelX;
    if ( m_plan == PlanE::LEFT )
    {
        m_target = -ChannelX;
        // Out of the way of a minus gate.
        for ( const GateS &g : world.left() )
        {
            if ( g.m_done || g.m_s < -0.5f || g.m_s > 2.6f ) continue;
            if ( g.m_kind == GateE::MINUS ) m_target = -ChannelX + 3.1f;
            break;
        }
    }
    if ( m_plan == PlanE::FIGHT )
    {
        // Where the crowd is nearest and thickest.
        constexpr int Bins = 9;
        float         bins[Bins] = {};
        for ( const EnemyS &e : world.enemies() )
        {
            if ( e.m_s > front + 9.0f ) continue;
            const int b = std::min( std::max( int( ( e.m_x + 6.75f ) / 1.5f ), 0 ), Bins - 1 );
            bins[b] += float( std::min( e.m_hp, 64 ) ) / ( 3.0f + std::max( 0.0f, e.m_s ) );
        }
        for ( const BossS &o : world.bosses() )
        {
            if ( o.m_s < 30.0f ) bins[std::min( std::max( int( ( o.m_x + 6.75f ) / 1.5f ), 0 ), Bins - 1 )] += 400.0f / ( 3.0f + std::max( 0.0f, o.m_s ) );
        }
        const int reach = std::max( 0, int( world.halfWidth() / 1.5f ) );
        float     best = -1.0f, bestX = world.squadX();
        for ( int b = 0; b < Bins; b++ )
        {
            float sum = 0.0f;
            for ( int k = std::max( 0, b - reach ); k <= std::min( Bins - 1, b + reach ); k++ ) sum += bins[k];
            const float x = -6.0f + 1.5f * float( b );
            sum *= 1.0f - 0.02f * std::fabs( x - world.squadX() );
            if ( sum > best )
            {
                best = sum;
                bestX = x;
            }
        }
        m_target = std::min( std::max( bestX, -5.0f ), 5.0f );
    }
    if ( casual ) m_target += 0.5f * noise( m_rng );

    m_strike = false;
    if ( world.strikeCharge() >= 1.0f )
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
    const float d = m_target - world.squadX();
    const float pace = m_skill == SkillE::CASUAL ? 0.75f : 1.0f;
    in.m_move = std::min( std::max( d * 0.9f, -pace ), pace );
    return in;
}

} // namespace headcount
