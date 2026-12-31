/**
 * @file Effects.h
 * @brief What flies about: puffs, sparks, the fallen, rising numbers, scorch marks, the camera's shaking.
 * @author Rene Weller
 */
#pragma once

#include "World.h"

#include <string>
#include <vector>

namespace adinfantry
{

/// The pictures of the sprite sheet, 4 x 4.
enum SpriteE
{
    SPRITE_GLOW = 0,
    SPRITE_SMOKE = 1,
    SPRITE_SPARK = 2,
    SPRITE_RING = 3,
    SPRITE_STAR = 4,
    SPRITE_STREAK = 5,
    SPRITE_SHADE = 6,
    SPRITE_FLAKE = 7
};

struct ParticleS
{
    float m_x = 0.0f, m_y = 0.0f, m_s = 0.0f;
    float m_vx = 0.0f, m_vy = 0.0f, m_vs = 0.0f;
    float m_size = 0.2f, m_grow = 0.0f;
    float m_life = 1.0f, m_age = 0.0f;
    float m_r = 1.0f, m_g = 1.0f, m_b = 1.0f, m_a = 1.0f;
    float m_glow = 0.0f;       ///< 1: adds light, 0: covers
    float m_drag = 1.0f, m_gravity = 0.0f;
    float m_angle = 0.0f, m_spin = 0.0f;
    int   m_sprite = SPRITE_GLOW;
    bool  m_flat = false;      ///< lies on the ground
};

/// Somebody who fell: tumbles away and is gone.
struct FallenS
{
    float m_x = 0.0f, m_y = 0.0f, m_s = 0.0f;
    float m_vx = 0.0f, m_vy = 0.0f, m_vs = 0.0f;
    float m_yaw = 0.0f, m_spin = 0.0f, m_turn = 0.0f, m_age = 0.0f;
    int   m_tier = 0;
    int   m_kind = 0;          ///< 0 crowd, 1 brute, 2 squad (m_tier: whose), 3 giant (m_tier: which), 4 runner
};

/// A number that rises and fades.
struct RiseS
{
    float       m_x = 0.0f, m_y = 0.0f, m_s = 0.0f, m_age = 0.0f, m_size = 1.0f;
    float       m_r = 1.0f, m_g = 1.0f, m_b = 1.0f;
    std::string m_text;
};

/// The line a sharpshooter's bullet leaves in the air.
struct BeamS
{
    float m_x0 = 0.0f, m_s0 = 0.0f, m_x1 = 0.0f, m_s1 = 0.0f, m_age = 0.0f;
};

class Effects
{
public:
    void clear();

    /**
     * @brief Turns what happened in the world into sparks, puffs and numbers.
     * @param[in] world the game; its events are only read
     */
    void take( const World &world );

    /// Moves everything on. @param[in] dt seconds
    void update( float dt );

    /// Coloured paper over the squad. @param[in] x where
    void confetti( float x );

    std::vector<ParticleS> m_particles;
    std::vector<FallenS>   m_fallen;
    std::vector<RiseS>     m_rise;
    std::vector<BeamS>     m_beams;
    float                  m_shake = 0.0f;                              ///< 0..1
    float                  m_flash = 0.0f, m_flashX = 0.0f, m_flashS = 0.0f;   ///< the light of the last blast

private:
    ParticleS &add( int sprite, float x, float y, float s, float size, float life );
    void       puff( float x, float y, float s, float size, int n );
    void       blast( float x, float s, float radius );
    void       rise( float x, float y, float s, const std::string &text, float size, float r, float g, float b );
    void       dust( float x, float s, float size, int n, const float tone[3] );
    void       chips( float x, float y, float s, int n, float speed, float r, float g, float b );
    float      random( float a, float b );
    uint32_t   m_state = 1234567u;
};

} // namespace adinfantry
