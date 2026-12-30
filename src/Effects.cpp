/**
 * @file Effects.cpp
 * @brief Sparks, puffs and numbers; see Effects.h.
 * @author Rene Weller
 */
#include "Effects.h"

#include <algorithm>
#include <cmath>

namespace headcount
{

namespace
{

constexpr size_t MaxParticles = 3500;
constexpr size_t MaxFallen    = 700;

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
            const bool brute = e.m_value >= 8;
            kills++;
            if ( m_fallen.size() < MaxFallen )
            {
                FallenS f;
                f.m_x = e.m_x;
                f.m_s = e.m_s;
                f.m_tier = e.m_value & 7;
                f.m_kind = brute ? 1 : 0;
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
            for ( int i = 0; i < std::min( e.m_value, 5 ) && losses < 24; i++, losses++ )
            {
                FallenS f;
                f.m_x = e.m_x + random( -0.6f, 0.6f );
                f.m_s = e.m_s - random( 0.0f, 0.6f );
                f.m_kind = 2;
                f.m_vx = random( -1.6f, 1.6f );
                f.m_vy = random( 3.0f, 5.5f );
                f.m_vs = -random( 0.8f, 3.0f );
                f.m_spin = -random( 5.0f, 9.0f );
                f.m_turn = random( -3.0f, 3.0f );
                m_fallen.push_back( f );
            }
            puff( e.m_x, 0.4f, e.m_s, 0.7f, 2 );
            m_shake = std::min( 1.0f, m_shake + 0.05f );
            if ( e.m_value >= 5 )
            {
                RiseS r;
                r.m_x = e.m_x;
                r.m_y = 1.3f;
                r.m_s = e.m_s;
                r.m_text = "-" + std::to_string( e.m_value );
                r.m_r = 1.0f;
                r.m_g = 0.32f;
                r.m_b = 0.26f;
                r.m_size = 0.75f;
                if ( m_rise.size() < 40 ) m_rise.push_back( r );
            }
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
            RiseS r;
            r.m_x = e.m_x;
            r.m_y = 1.5f;
            r.m_s = e.m_s;
            r.m_text = rapid ? ">>" : ( bad ? "" : "+" ) + std::to_string( e.m_value );
            r.m_r = bad ? 1.0f : rapid ? 0.9f : 1.0f;
            r.m_g = bad ? 0.35f : rapid ? 0.6f : 0.95f;
            r.m_b = bad ? 0.3f : rapid ? 1.0f : 0.55f;
            r.m_size = std::abs( e.m_value ) >= 50 ? 1.25f : 0.9f;
            if ( m_rise.size() < 40 ) m_rise.push_back( r );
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
        default: break;
        }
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
    std::erase_if( m_rise, []( const RiseS &r ) { return r.m_age > 1.1f; } );
}

} // namespace headcount
