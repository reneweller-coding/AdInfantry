/**
 * @file Effects.cpp
 * @brief Sparks, puffs and numbers; see Effects.h.
 * @author Rene Weller
 */
#include "Effects.h"

#include <algorithm>
#include <cmath>

namespace adinfantry
{

namespace
{

constexpr size_t MaxParticles = 3500;
constexpr size_t MaxFallen    = 700;
const float      Sand[3]      = { 0.86f, 0.67f, 0.42f };

} // namespace

float Effects::random( float a, float b )
{
    m_state ^= m_state << 13;
    m_state ^= m_state >> 17;
    m_state ^= m_state << 5;
    return a + ( b - a ) * float( m_state & 0xffffffu ) / float( 0xffffff );
}

void Effects::clear()
{
    m_particles.clear();
    m_fallen.clear();
    m_rise.clear();
    m_beams.clear();
    m_shake = m_flash = 0.0f;
}

ParticleS &Effects::add( int sprite, float x, float y, float s, float size, float life )
{
    if ( m_particles.size() >= MaxParticles )
    {
        // Full: a random old one makes room.
        ParticleS &p = m_particles[size_t( random( 0.0f, float( MaxParticles ) - 1.0f ) )];
        p = ParticleS{};
        p.m_sprite = sprite;
        p.m_x = x;
        p.m_y = y;
        p.m_s = s;
        p.m_size = size;
        p.m_life = life;
        return p;
    }
    ParticleS p;
    p.m_sprite = sprite;
    p.m_x = x;
    p.m_y = y;
    p.m_s = s;
    p.m_size = size;
    p.m_life = life;
    p.m_angle = random( 0.0f, 6.28f );
    m_particles.push_back( p );
    return m_particles.back();
}

void Effects::puff( float x, float y, float s, float size, int n )
{
    for ( int i = 0; i < n; i++ )
    {
        ParticleS &p = add( SPRITE_SMOKE, x + random( -0.2f, 0.2f ) * size, y + random( -0.1f, 0.2f ) * size, s, size * random( 0.35f, 0.6f ), random( 0.3f, 0.6f ) );
        p.m_vx = random( -1.0f, 1.0f ) * size;
        p.m_vy = random( 0.4f, 1.6f ) * size;
        p.m_vs = random( -0.4f, 1.2f ) * size;
        p.m_grow = 1.6f * size;
        p.m_drag = 3.0f;
        p.m_spin = random( -2.0f, 2.0f );
        const float tone = random( 0.78f, 1.0f );
        p.m_r = tone;
        p.m_g = 0.95f * tone;
        p.m_b = 0.88f * tone;
        p.m_a = 0.5f;
    }
}

void Effects::dust( float x, float s, float size, int n, const float tone[3] )
{
    // A ring of it, away from the middle.
    for ( int i = 0; i < n; i++ )
    {
        const float a = random( 0.0f, 6.28f ), v = random( 2.0f, 6.5f ) * size, shade = random( 0.8f, 1.05f );
        ParticleS  &p = add( SPRITE_SMOKE, x + 0.7f * size * std::cos( a ), random( 0.1f, 0.6f ), s + 0.7f * size * std::sin( a ), random( 0.4f, 0.8f ) * size, random( 0.5f, 1.0f ) );
        p.m_vx = v * std::cos( a );
        p.m_vs = v * std::sin( a );
        p.m_vy = random( 0.6f, 3.0f ) * size;
        p.m_grow = 1.5f * size;
        p.m_drag = 2.6f;
        p.m_spin = random( -2.0f, 2.0f );
        p.m_r = tone[0] * shade;
        p.m_g = tone[1] * shade;
        p.m_b = tone[2] * shade;
        p.m_a = 0.7f;
    }
}

void Effects::blast( float x, float s, float radius )
{
    ParticleS &glow = add( SPRITE_GLOW, x, 0.5f * radius, s, 2.1f * radius, 0.22f );
    glow.m_r = 1.0f;
    glow.m_g = 0.75f;
    glow.m_b = 0.35f;
    glow.m_glow = 1.0f;
    glow.m_grow = 3.0f * radius;
    ParticleS &ring = add( SPRITE_RING, x, 0.12f, s, 0.7f * radius, 0.35f );
    ring.m_flat = true;
    ring.m_grow = 7.0f * radius;
    ring.m_r = 1.0f;
    ring.m_g = 0.85f;
    ring.m_b = 0.6f;
    ring.m_a = 0.8f;
    ring.m_glow = 0.7f;
    const int n = std::min( int( 4.0f + 3.0f * radius ), 14 );
    for ( int i = 0; i < n; i++ )
    {
        const float a = random( 0.0f, 6.28f );
        ParticleS  &f = add( SPRITE_SMOKE, x + 0.3f * radius * std::cos( a ), random( 0.1f, 0.6f ) * radius, s + 0.3f * radius * std::sin( a ), radius * random( 0.4f, 0.7f ), random( 0.35f, 0.75f ) );
        f.m_vx = std::cos( a ) * random( 0.8f, 2.4f ) * radius;
        f.m_vs = std::sin( a ) * random( 0.8f, 2.4f ) * radius;
        f.m_vy = random( 0.6f, 2.6f ) * radius;
        f.m_drag = 3.5f;
        f.m_grow = 1.3f * radius;
        f.m_spin = random( -2.0f, 2.0f );
        if ( i % 2 )
        {
            f.m_r = 1.0f;
            f.m_g = random( 0.45f, 0.75f );
            f.m_b = 0.18f;
            f.m_glow = 0.8f;
            f.m_a = 0.9f;
        }
        else
        {
            f.m_r = f.m_g = f.m_b = random( 0.25f, 0.45f );
            f.m_a = 0.6f;
        }
    }
    for ( int i = 0; i < n; i++ )
    {
        const float a = random( 0.0f, 6.28f ), v = random( 3.0f, 8.0f );
        ParticleS  &p = add( SPRITE_SPARK, x, 0.3f, s, random( 0.08f, 0.16f ), random( 0.3f, 0.6f ) );
        p.m_vx = std::cos( a ) * v;
        p.m_vs = std::sin( a ) * v;
        p.m_vy = random( 3.0f, 8.0f );
        p.m_gravity = 16.0f;
        p.m_r = 1.0f;
        p.m_g = 0.8f;
        p.m_b = 0.3f;
        p.m_glow = 1.0f;
    }
    ParticleS &mark = add( SPRITE_SHADE, x, 0.03f, s, 1.15f * radius, 5.0f );
    mark.m_flat = true;
    mark.m_r = mark.m_g = mark.m_b = 0.04f;
    mark.m_a = 0.5f;
    m_flash = std::max( m_flash, std::min( 1.0f, 0.35f * radius ) );
    m_flashX = x;
    m_flashS = s;
}

void Effects::rise( float x, float y, float s, const std::string &text, float size, float r, float g, float b )
{
    if ( m_rise.size() >= 40 ) return;
    RiseS n;
    n.m_x = x;
    n.m_y = y;
    n.m_s = s;
    n.m_text = text;
    n.m_size = size;
    n.m_r = r;
    n.m_g = g;
    n.m_b = b;
    m_rise.push_back( n );
}

void Effects::chips( float x, float y, float s, int n, float speed, float r, float g, float b )
{
    // Splinters that fly, turn and fall.
    for ( int i = 0; i < n; i++ )
    {
        ParticleS &p = add( SPRITE_FLAKE, x + random( -0.3f, 0.3f ), y + random( -0.2f, 0.4f ), s, random( 0.07f, 0.2f ), random( 0.5f, 1.0f ) );
        const float tone = random( 0.7f, 1.1f );
        p.m_vx = random( -speed, speed );
        p.m_vy = random( 0.4f * speed, 1.6f * speed );
        p.m_vs = random( -speed, speed );
        p.m_gravity = 17.0f;
        p.m_spin = random( -12.0f, 12.0f );
        p.m_r = r * tone;
        p.m_g = g * tone;
        p.m_b = b * tone;
    }
}

void Effects::take( const World &world )
{
    int kills = 0, hits = 0, blasts = 0, losses = 0;
    for ( const EventS &e : const_cast<World &>( world ).events() )
    {
        switch ( e.m_type )
        {
        case EventE::SHOT:
        {
            if ( e.m_value == 0 && random( 0.0f, 1.0f ) > 0.55f ) break;
            const float scale = e.m_value == 0 ? 0.3f : e.m_value == 1 ? 0.42f : 0.85f;
            ParticleS  &p = add( SPRITE_STAR, e.m_x, e.m_value < 2 ? 0.52f : 1.15f, e.m_s + 0.25f, scale, 0.06f );
            p.m_r = 1.0f;
            p.m_g = 0.85f;
            p.m_b = 0.45f;
            p.m_glow = 1.0f;
            break;
        }
        case EventE::HIT:
        {
            if ( ++hits > 40 ) break;
            ParticleS &p = add( SPRITE_SPARK, e.m_x, 0.6f, e.m_s - 0.2f, 0.16f, 0.16f );
            p.m_vx = random( -2.0f, 2.0f );
            p.m_vy = random( 1.0f, 3.0f );
            p.m_r = 1.0f;
            p.m_g = 0.9f;
            p.m_b = 0.6f;
            p.m_glow = 1.0f;
            break;
        }
        case EventE::KILL:
        {
            const EnemyE kind = EnemyE( e.m_value / 8 );
            const bool   brute = kind == EnemyE::BRUTE;
            kills++;
            if ( m_fallen.size() < MaxFallen )
            {
                FallenS f;
                f.m_x = e.m_x;
                f.m_s = e.m_s;
                f.m_tier = e.m_value & 7;
                f.m_kind = brute ? 1 : kind == EnemyE::RUNNER ? 4 : 0;
                f.m_vx = random( -1.8f, 1.8f );
                f.m_vy = random( 2.2f, 5.0f );
                f.m_vs = random( 1.2f, 4.2f );
                f.m_spin = random( 4.0f, 9.0f );
                f.m_turn = random( -3.0f, 3.0f );
                f.m_yaw = random( -0.5f, 0.5f );
                m_fallen.push_back( f );
            }
            if ( kills < 30 ) puff( e.m_x, 0.35f, e.m_s, brute ? 1.6f : 0.6f, brute ? 8 : 2 );
            if ( brute )
            {
                for ( int i = 0; i < 8; i++ )
                {
                    ParticleS &p = add( SPRITE_STAR, e.m_x, 1.0f, e.m_s, 0.3f, 0.6f );
                    p.m_vx = random( -4.0f, 4.0f );
                    p.m_vy = random( 3.0f, 7.0f );
                    p.m_vs = random( -3.0f, 3.0f );
                    p.m_gravity = 12.0f;
                    p.m_r = 1.0f;
                    p.m_g = 0.8f;
                    p.m_b = 0.3f;
                    p.m_glow = 0.6f;
                }
            }
            break;
        }
        case EventE::LOSS:
        {
            int whose = 0;
            if ( world.players() > 1 && std::fabs( e.m_x - world.squad( 1 ).m_x ) < std::fabs( e.m_x - world.squad( 0 ).m_x ) ) whose = 1;
            for ( int i = 0; i < std::min( e.m_value, 5 ) && losses < 24; i++, losses++ )
            {
                FallenS f;
                f.m_x = e.m_x + random( -0.6f, 0.6f );
                f.m_s = e.m_s - random( 0.0f, 0.6f );
                f.m_kind = 2;
                f.m_tier = whose;
                f.m_vx = random( -1.6f, 1.6f );
                f.m_vy = random( 3.0f, 5.5f );
                f.m_vs = -random( 0.8f, 3.0f );
                f.m_spin = -random( 5.0f, 9.0f );
                f.m_turn = random( -3.0f, 3.0f );
                m_fallen.push_back( f );
            }
            puff( e.m_x, 0.4f, e.m_s, 0.7f, 2 );
            m_shake = std::min( 1.0f, m_shake + 0.05f );
            if ( e.m_value >= 5 ) rise( e.m_x, 1.3f, e.m_s, "-" + std::to_string( e.m_value ), 0.75f, 1.0f, 0.32f, 0.26f );
            break;
        }
        case EventE::GATE:
        {
            const bool bad = e.m_value < 0;
            const bool rapid = e.m_kind == GateE::RAPID;
            for ( int i = 0; i < 10; i++ )
            {
                ParticleS &p = add( i % 3 ? SPRITE_SPARK : SPRITE_STAR, e.m_x + random( -1.6f, 1.6f ), random( 0.2f, 1.4f ), e.m_s, random( 0.12f, 0.3f ), random( 0.3f, 0.7f ) );
                p.m_vy = random( 1.0f, 4.0f );
                p.m_vx = random( -1.0f, 1.0f );
                p.m_gravity = 5.0f;
                p.m_r = bad ? 1.0f : rapid ? 0.85f : e.m_x < 0.0f ? 0.4f : 1.0f;
                p.m_g = bad ? 0.3f : rapid ? 0.45f : e.m_x < 0.0f ? 0.75f : 0.85f;
                p.m_b = bad ? 0.25f : e.m_x < 0.0f || rapid ? 1.0f : 0.3f;
                p.m_glow = 1.0f;
            }
            if ( e.m_kind >= GateE::SNIPER && e.m_value == 0 ) break;   // the newcomer says it himself
            rise( e.m_x, 1.5f, e.m_s, rapid ? ">>" : ( bad ? "" : "+" ) + std::to_string( e.m_value ), std::abs( e.m_value ) >= 50 ? 1.25f : 0.9f, bad ? 1.0f : rapid ? 0.9f : 1.0f,
                  bad ? 0.35f : rapid ? 0.6f : 0.95f, bad ? 0.3f : rapid ? 1.0f : 0.55f );
            break;
        }
        case EventE::PROMOTE:
        {
            for ( int i = 0; i < 6; i++ )
            {
                ParticleS &p = add( SPRITE_STAR, e.m_x + random( -0.3f, 0.3f ), random( 0.3f, 1.2f ), e.m_s, 0.24f, 0.55f );
                p.m_vy = random( 1.0f, 2.6f );
                p.m_r = 1.0f;
                p.m_g = 0.82f;
                p.m_b = 0.3f;
                p.m_glow = 1.0f;
            }
            break;
        }
        case EventE::BARRIER_HIT:
        {
            if ( ++hits > 40 ) break;
            for ( int i = 0; i < 2; i++ )
            {
                ParticleS &p = add( SPRITE_SPARK, e.m_x, random( 0.4f, 0.9f ), e.m_s - 0.25f, 0.13f, 0.25f );
                p.m_vx = random( -3.0f, 3.0f );
                p.m_vy = random( 0.0f, 4.0f );
                p.m_vs = -random( 1.0f, 4.0f );
                p.m_gravity = 14.0f;
                p.m_r = 1.0f;
                p.m_g = 0.85f;
                p.m_b = 0.5f;
                p.m_glow = 1.0f;
            }
            break;
        }
        case EventE::BARRIER_BREAK:
        {
            blast( e.m_x - 0.9f, e.m_s, 1.5f );
            blast( e.m_x + 0.9f, e.m_s, 1.5f );
            for ( int i = 0; i < 26; i++ )
            {
                ParticleS &p = add( SPRITE_FLAKE, e.m_x + random( -1.9f, 1.9f ), random( 0.2f, 2.0f ), e.m_s, random( 0.12f, 0.34f ), random( 0.7f, 1.3f ) );
                p.m_vx = random( -4.0f, 4.0f );
                p.m_vy = random( 3.0f, 9.0f );
                p.m_vs = random( -6.0f, 3.0f );
                p.m_gravity = 17.0f;
                p.m_spin = random( -12.0f, 12.0f );
                const bool stripe = i % 3 == 0;
                p.m_r = stripe ? 1.0f : 0.3f;
                p.m_g = stripe ? 0.75f : 0.32f;
                p.m_b = stripe ? 0.12f : 0.36f;
            }
            m_shake = std::min( 1.0f, m_shake + 0.55f );
            break;
        }
        case EventE::EXPLOSION:
            if ( ++blasts <= 6 ) blast( e.m_x, e.m_s, e.m_radius );
            if ( e.m_radius > 2.0f ) m_shake = std::min( 1.0f, m_shake + 0.3f );
            break;
        case EventE::BOSS_STOMP:
        {
            ParticleS &p = add( SPRITE_RING, e.m_x, 0.12f, e.m_s, 0.8f, 0.45f );
            p.m_flat = true;
            p.m_grow = 13.0f;
            p.m_a = 0.8f;
            puff( e.m_x, 0.2f, e.m_s, 1.8f, 9 );
            m_shake = 1.0f;
            break;
        }
        case EventE::BOSS_DEAD:
        {
            for ( int i = 0; i < 5; i++ ) blast( e.m_x + random( -1.6f, 1.6f ), e.m_s + random( -1.6f, 1.6f ), random( 1.6f, 2.8f ) );
            FallenS f;
            f.m_x = e.m_x;
            f.m_s = e.m_s;
            f.m_kind = 3;
            f.m_tier = e.m_value;
            f.m_spin = 1.5f;
            m_fallen.push_back( f );
            m_shake = 1.0f;
            break;
        }
        case EventE::BOSS_HIT:
        {
            if ( ++hits > 40 ) break;
            ParticleS &p = add( SPRITE_SPARK, e.m_x + random( -0.9f, 0.9f ), random( 1.0f, 3.6f ), e.m_s - 1.5f, 0.24f, 0.2f );
            p.m_vx = random( -3.0f, 3.0f );
            p.m_vy = random( 0.0f, 4.0f );
            p.m_g = 0.8f;
            p.m_b = 0.4f;
            p.m_glow = 1.0f;
            break;
        }
        case EventE::BOSS_THROW: puff( e.m_x, 4.6f, e.m_s, 1.2f, 4 ); break;
        case EventE::ROCK:
        {
            ParticleS &p = add( SPRITE_RING, e.m_x, 0.12f, e.m_s, 0.8f, 0.4f );
            p.m_flat = true;
            p.m_grow = 9.0f;
            p.m_a = 0.8f;
            puff( e.m_x, 0.2f, e.m_s, 1.7f, 9 );
            static const float Chip[Giants][3] = { { 0.52f, 0.47f, 0.42f }, { 0.82f, 0.62f, 0.36f }, { 0.75f, 0.92f, 1.0f }, { 1.0f, 0.5f, 0.12f } };
            const float       *c = Chip[e.m_value & 3];
            chips( e.m_x, 0.3f, e.m_s, 22, 5.0f, c[0], c[1], c[2] );
            m_shake = std::min( 1.0f, m_shake + 0.75f );
            break;
        }
        case EventE::BOSS_DIVE:
        case EventE::BOSS_RISE:
            dust( e.m_x, e.m_s, 1.5f, 34, Sand );
            chips( e.m_x, 0.4f, e.m_s, 20, 6.0f, Sand[0], Sand[1], Sand[2] );
            m_shake = std::min( 1.0f, m_shake + ( e.m_type == EventE::BOSS_RISE ? 0.6f : 0.3f ) );
            break;
        case EventE::FREEZE:
        {
            static const float Snow[3] = { 0.88f, 0.96f, 1.0f };
            for ( int i = -2; i <= 2; i++ ) dust( e.m_x, e.m_s + 5.0f * float( i ), 0.9f, 7, Snow );
            chips( e.m_x, 0.6f, e.m_s, 20, 5.5f, 0.7f, 0.92f, 1.0f );
            ParticleS &p = add( SPRITE_RING, e.m_x, 0.12f, e.m_s, 1.0f, 0.5f );
            p.m_flat = true;
            p.m_grow = 12.0f;
            p.m_r = 0.6f;
            p.m_g = 0.9f;
            p.m_a = 0.9f;
            break;
        }
        case EventE::THAW:
            chips( e.m_x, 0.9f, e.m_s - 0.2f, 24, 5.5f, 0.7f, 0.93f, 1.0f );
            puff( e.m_x, 0.7f, e.m_s, 0.9f, 5 );
            break;
        case EventE::ICED:
            // Gone through a frozen gate: nothing gained.
            chips( e.m_x, 0.7f, e.m_s, 12, 4.0f, 0.7f, 0.93f, 1.0f );
            rise( e.m_x, 1.4f, e.m_s, "0", 1.1f, 0.6f, 0.9f, 1.0f );
            break;
        case EventE::FIRE:
            for ( int i = 0; i < 4; i++ ) blast( e.m_x, FireFrom + 3.0f + ( FireTo - FireFrom - 5.0f ) * float( i ) / 3.0f, 1.2f );
            m_shake = std::min( 1.0f, m_shake + 0.5f );
            break;
        case EventE::SHIELD_HIT:
        {
            if ( ++hits > 40 ) break;
            ParticleS &p = add( SPRITE_SPARK, e.m_x + random( -0.2f, 0.2f ), random( 0.2f, 0.7f ), e.m_s - 0.4f, 0.12f, 0.2f );
            p.m_vx = random( -4.0f, 4.0f );
            p.m_vy = random( 1.0f, 4.0f );
            p.m_vs = -random( 1.0f, 3.0f );
            p.m_gravity = 12.0f;
            p.m_r = 1.0f;
            p.m_g = 0.92f;
            p.m_b = 0.65f;
            p.m_glow = 1.0f;
            break;
        }
        case EventE::SHIELD_BREAK: chips( e.m_x, 0.45f, e.m_s - 0.3f, 7, 3.4f, 0.55f, 0.58f, 0.64f ); break;
        case EventE::BARREL:
            chips( e.m_x, 0.9f, e.m_s, 12, 6.0f, 0.72f, 0.48f, 0.16f );
            m_shake = std::min( 1.0f, m_shake + 0.25f );
            if ( e.m_value >= 10 ) rise( e.m_x, 1.6f, e.m_s, std::to_string( e.m_value ) + "!", e.m_value >= 40 ? 1.7f : 1.2f, 1.0f, 0.72f, 0.2f );
            break;
        case EventE::SNIPE:
        {
            if ( m_beams.size() < 40 ) m_beams.push_back( { e.m_x, e.m_s, e.m_x2, e.m_s2, 0.0f } );
            ParticleS &p = add( SPRITE_STAR, e.m_x, 0.72f, e.m_s + 0.8f, 0.8f, 0.08f );
            p.m_r = 0.6f;
            p.m_g = 0.95f;
            p.m_b = 1.0f;
            p.m_glow = 1.0f;
            break;
        }
        case EventE::FLAME:
        {
            const float ux = e.m_x2, us = std::sqrt( std::max( 0.0f, 1.0f - ux * ux ) );
            for ( int i = 0; i < 6; i++ )
            {
                const float v = random( 15.0f, 21.0f ), side = random( -0.13f, 0.13f ), late = random( 0.0f, 0.1f );
                ParticleS  &p = add( i % 3 ? SPRITE_SMOKE : SPRITE_GLOW, e.m_x + 0.6f * ux + v * late * ux, 0.62f, e.m_s + 0.2f + v * late * us, random( 0.12f, 0.2f ), random( 0.36f, 0.52f ) );
                p.m_vx = v * ( ux + side * us );
                p.m_vs = v * ( us - side * ux );
                p.m_vy = random( -0.2f, 1.0f );
                p.m_grow = 2.1f;
                p.m_drag = 1.1f;
                p.m_spin = random( -5.0f, 5.0f );
                p.m_r = 1.0f;
                p.m_g = random( 0.34f, 0.72f );
                p.m_b = 0.1f;
                p.m_a = 0.75f;
                p.m_glow = 0.92f;
            }
            m_flash = std::max( m_flash, 0.35f );
            m_flashX = e.m_x + 2.0f * ux;
            m_flashS = e.m_s + 2.0f;
            break;
        }
        case EventE::HEAL:
            for ( int i = 0; i < 7; i++ )
            {
                ParticleS &p = add( SPRITE_STAR, e.m_x + random( -0.7f, 0.7f ), random( 0.3f, 1.2f ), e.m_s + random( -0.5f, 0.5f ), 0.22f, 0.7f );
                p.m_vy = random( 0.8f, 2.0f );
                p.m_r = 0.4f;
                p.m_g = 1.0f;
                p.m_b = 0.5f;
                p.m_glow = 1.0f;
            }
            rise( e.m_x, 1.2f, e.m_s, "+" + std::to_string( e.m_value ), 0.6f, 0.45f, 1.0f, 0.5f );
            break;
        case EventE::RETURN:
        case EventE::WAVE:
        {
            const float x = e.m_type == EventE::RETURN ? e.m_x : world.squad().m_x;
            ParticleS  &p = add( SPRITE_RING, x, 0.12f, 0.0f, 1.0f, 0.6f );
            p.m_flat = true;
            p.m_grow = 14.0f;
            p.m_r = 1.0f;
            p.m_g = 0.86f;
            p.m_b = 0.4f;
            p.m_glow = 0.7f;
            for ( int i = 0; i < 3; i++ ) confetti( x );
            break;
        }
        default: break;
        }
    }
    // Earth flies up all along his way beneath the ground.
    for ( const BossS &b : world.bosses() )
    {
        if ( b.m_down < 0.4f || random( 0.0f, 1.0f ) > 0.55f ) continue;
        dust( b.m_x, b.m_s, 0.8f, 1, Sand );
        chips( b.m_x + random( -1.0f, 1.0f ), 0.5f, b.m_s, 1, 4.0f, Sand[0], Sand[1], Sand[2] );
    }
}

void Effects::confetti( float x )
{
    static const float Colors[6][3] = { { 1.0f, 0.3f, 0.25f }, { 0.25f, 0.6f, 1.0f }, { 1.0f, 0.85f, 0.2f }, { 0.35f, 0.9f, 0.4f }, { 0.95f, 0.45f, 0.95f }, { 1.0f, 1.0f, 1.0f } };
    for ( int i = 0; i < 10; i++ )
    {
        ParticleS   &p = add( SPRITE_FLAKE, x + random( -7.0f, 7.0f ), random( 5.0f, 8.0f ), random( -3.0f, 9.0f ), random( 0.09f, 0.16f ), random( 1.6f, 2.8f ) );
        const float *c = Colors[i % 6];
        p.m_vx = random( -1.0f, 1.0f );
        p.m_vy = -random( 0.6f, 1.6f );
        p.m_gravity = 0.6f;
        p.m_spin = random( -9.0f, 9.0f );
        p.m_r = c[0];
        p.m_g = c[1];
        p.m_b = c[2];
    }
}

void Effects::update( float dt )
{
    m_shake = std::max( 0.0f, m_shake - 2.4f * dt );
    m_flash = std::max( 0.0f, m_flash - 5.0f * dt );
    for ( ParticleS &p : m_particles )
    {
        p.m_age += dt;
        const float drag = std::exp( -p.m_drag * dt );
        p.m_vx *= drag;
        p.m_vs *= drag;
        p.m_vy = p.m_vy * drag - p.m_gravity * dt;
        p.m_x += p.m_vx * dt;
        p.m_y += p.m_vy * dt;
        p.m_s += p.m_vs * dt;
        p.m_size += p.m_grow * dt;
        p.m_angle += p.m_spin * dt;
        if ( p.m_y < 0.04f && p.m_gravity > 0.0f )
        {
            p.m_y = 0.04f;
            p.m_vy *= -0.35f;
            p.m_spin *= 0.5f;
        }
    }
    std::erase_if( m_particles, []( const ParticleS &p ) { return p.m_age >= p.m_life; } );
    for ( FallenS &f : m_fallen )
    {
        f.m_age += dt;
        f.m_x += f.m_vx * dt;
        f.m_s += f.m_vs * dt;
        f.m_y += f.m_vy * dt;
        f.m_vy -= 15.0f * dt;
        f.m_yaw += f.m_turn * dt;
        if ( f.m_y < 0.0f )
        {
            f.m_y = 0.0f;
            f.m_vy *= -0.3f;
            f.m_vx *= 0.6f;
            f.m_vs *= 0.6f;
            f.m_turn *= 0.4f;
        }
    }
    std::erase_if( m_fallen, []( const FallenS &f ) { return f.m_age > ( f.m_kind == 3 ? 3.0f : 0.95f ); } );
    for ( RiseS &r : m_rise )
    {
        r.m_age += dt;
        r.m_y += 2.1f * dt / ( 1.0f + 2.5f * r.m_age );
    }
    for ( BeamS &b : m_beams ) b.m_age += dt;
    std::erase_if( m_beams, []( const BeamS &b ) { return b.m_age > 0.22f; } );
    std::erase_if( m_rise, []( const RiseS &r ) { return r.m_age > 1.1f; } );
}

} // namespace adinfantry
