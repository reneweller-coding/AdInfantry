/**
 * @file World.h
 * @brief The game without a picture: the squad, its bullets, the red crowd, gates, barriers, doors and bosses.
 *
 * Everything lies on one plane: x to the right, s the distance ahead of the squad (the crowd comes from large s down to
 * 0). The renderer maps ( x, s ) to ( x, y, -s ). Nothing in here knows raylib, so the checks and the balancing
 * (src/Sim.cpp) run without a window.
 *
 * @author Rene Weller
 */
#pragma once

#include "Level.h"

#include <cstdint>
#include <random>
#include <vector>

namespace headcount
{

constexpr float LaneHalf    = 5.5f;     ///< half the width of the crowd's lane
constexpr float KerbHalf    = 0.3f;     ///< half the width of a kerb between the lane and a channel
constexpr float ChannelX    = 8.1f;     ///< the middle of the side channels (left at -ChannelX)
constexpr float ChannelHalf = 2.1f;     ///< half the width of a side channel
constexpr float WallX       = 10.4f;    ///< the canyon walls
constexpr float SpawnEdge   = 190.0f;   ///< where the crowd comes out of the haze
constexpr float GridEdge    = 100.0f;   ///< up to here the crowd jostles; beyond it marches in step
constexpr float BulletRange = 48.0f;    ///< how far a bullet flies
constexpr float BulletSpeed = 72.0f;    ///< metres per second
constexpr float BarrierAt   = 17.0f;    ///< where the front barrier of the right channel stands
constexpr float DoorAt      = 27.0f;    ///< where the steel doors in the crowd's lane stand
constexpr float SquadReach  = 8.4f;     ///< how far the squad's middle may go to either side
constexpr int   MaxFigures  = 132;      ///< more soldiers than this merge into higher ranks
constexpr int   MaxEnemies  = 48000;    ///< alive at once
constexpr int   Ranks       = 4;        ///< soldier 1, sergeant 10, trooper 100, colossus 1000

/// What one figure of a rank counts.
constexpr int RankValue[Ranks] = { 1, 10, 100, 1000 };
/// Hit points of the crowd's tiers.
constexpr int TierHp[Tiers] = { 1, 4, 16, 64 };

/// One figure of the squad; it stands for RankValue[m_rank] soldiers.
struct FigureS
{
    float m_x = 0.0f, m_s = 0.0f;     ///< where it is
    float m_vx = 0.0f, m_vs = 0.0f;   ///< its speed (it runs to its place in the formation)
    float m_cool = 0.0f;              ///< seconds to its next shot
    float m_recoil = 0.0f;            ///< 1 just after a shot, falling to 0
    float m_pop = 0.0f;               ///< 1 just after joining or a promotion, falling to 0
    float m_phase = 0.0f;             ///< of its steps
    int   m_rank = 0;
};

/// One of the crowd.
struct EnemyS
{
    float   m_x = 0.0f, m_s = 0.0f;
    float   m_vx = 0.0f;       ///< sideways speed, for the heading
    float   m_phase = 0.0f;    ///< of its steps
    float   m_pace = 1.0f;     ///< its own speed, about 1
    float   m_fight = 0.0f;    ///< seconds in contact with the squad
    float   m_flash = 0.0f;    ///< 1 just after a hit it survived
    int     m_hp = 1;
    uint8_t m_tier = 0;
    uint8_t m_brute = 0;       ///< a big one
};

/// A giant within the crowd.
struct BossS
{
    float m_x = 0.0f, m_s = 0.0f;
    float m_phase = 0.0f, m_flash = 0.0f, m_stomp = 0.0f;
    float m_stompCool = 1.0f;
    int   m_hp = 1, m_maxHp = 1;
    float m_radius = 1.9f;
};

struct BulletS
{
    float m_x = 0.0f, m_s = 0.0f, m_vx = 0.0f, m_y = 0.0f;
    float m_from = 0.0f;   ///< s where it was fired
    int   m_damage = 1;
    int   m_rank = 0;
};

/// A gate or, in the right channel, a barrier (m_hp > 0).
struct GateS
{
    float m_s = 0.0f;
    GateE m_kind = GateE::PLUS;
    int   m_value = 1;
    int   m_hp = 0, m_maxHp = 0;   ///< a barrier's; 0: a gate
    float m_hits = 0.0f;           ///< a charge gate's hits so far
    float m_shake = 0.0f;
    bool  m_done = false;          ///< taken or gone by
};

/// A bomb of the air strike on its way.
struct BombS
{
    float m_x = 0.0f, m_s = 0.0f, m_time = 0.0f;   ///< seconds until it lands
};

/// Two steel doors across the crowd's lane; one of them can be shut.
struct DoorsS
{
    bool  m_present = false;
    float m_left = 0.0f, m_right = 0.0f;   ///< 0 down in the floor, 1 shut
    float m_time = 0.0f;
};

enum class EventE : uint8_t
{
    SHOT,            ///< m_value the rank
    HIT,             ///< a bullet that did not kill
    KILL,            ///< m_value the tier, +8 for a brute
    LOSS,            ///< soldiers fallen, m_value how many
    GATE,            ///< a gate taken, m_value the change of the head count, m_kind the gate
    PROMOTE,         ///< a figure of rank m_value came up
    BARRIER_HIT,
    BARRIER_BREAK,
    DOOR,            ///< the doors change
    EXPLOSION,       ///< m_radius
    STRIKE,          ///< the air strike was called
    STRIKE_READY,
    BOSS_HIT,
    BOSS_STOMP,
    BOSS_DEAD,
    WIN,
    LOSE
};

struct EventS
{
    EventE m_type;
    float  m_x = 0.0f, m_s = 0.0f, m_radius = 0.0f;
    int    m_value = 0;
    GateE  m_kind = GateE::PLUS;
};

/// What the player does in a step.
struct InputS
{
    float m_move = 0.0f;         ///< -1 left .. 1 right
    bool  m_hasTarget = false;   ///< steer to m_target instead (the mouse)
    float m_target = 0.0f;
    bool  m_strike = false;      ///< call the air strike
};

/// The five kinds of equipment bought with stars, 0..UpgradeMax each.
struct UpgradesS
{
    int m_start = 0, m_rate = 0, m_pierce = 0, m_strike = 0, m_crowbar = 0;
};

enum class StateE : uint8_t { RUNNING, WON, LOST };

class World
{
public:
    /**
     * @brief Sets a level up: the squad, the visible part of the crowd, the gates.
     * @param[in] level the level; an endless one makes its own supplies
     * @param[in] upgrades the player's equipment
     * @param[in] seed of all chance in the level
     */
    void start( const LevelS &level, const UpgradesS &upgrades, unsigned seed );

    /**
     * @brief Moves everything on. Longer steps than 1/50 s are split.
     * @param[in] dt seconds
     * @param[in] input what the player does
     */
    void step( float dt, const InputS &input );

    // What the picture, the sound and the tests look at.
    StateE                      state() const { return m_state; }
    const LevelS               &level() const { return m_level; }
    float                       squadX() const { return m_squadX; }
    float                       squadSpeed() const { return m_squadV; }
    int                         count() const { return m_count; }
    int                         best() const { return m_best; }              ///< the largest head count so far
    int                         kills() const { return m_kills; }
    int                         total() const { return m_total; }            ///< of the column; 0 in the endless mode
    float                       time() const { return m_time; }
    float                       front() const { return m_front; }            ///< s of the crowd's front
    float                       strikeCharge() const { return m_strike; }
    float                       rapid() const { return m_rapid; }            ///< seconds of rapid fire left
    float                       halfWidth() const { return m_halfWidth; }    ///< of the squad's formation
    float                       depth() const { return m_depth; }            ///< of the squad's formation
    int                         wave() const { return m_waves; }             ///< endless: segments sent so far
    float                       damagePerSecond() const;
    const std::vector<FigureS> &figures() const { return m_figures; }
    const std::vector<EnemyS>  &enemies() const { return m_enemies; }
    const std::vector<BossS>   &bosses() const { return m_bosses; }
    const std::vector<BulletS> &bullets() const { return m_bullets; }
    const std::vector<GateS>   &left() const { return m_left; }
    const std::vector<GateS>   &right() const { return m_right; }
    const std::vector<BombS>   &bombs() const { return m_bombs; }
    const DoorsS               &doors() const { return m_doors; }
    std::vector<EventS>        &events() { return m_events; }                ///< the caller clears them

    /**
     * @brief The figures per rank for a head count: as many figures as fit, the rest merged ten to one.
     * @param[in] count soldiers
     * @param[out] out figures of every rank
     */
    static void ranksFor( int count, int out[Ranks] );

    /**
     * @brief Changes the head count (tests and the picture tool; the game itself does it through gates and losses).
     * @param[in] count the new head count
     */
    void setCount( int count );

private:
    void  tick( float dt, const InputS &input );
    void  moveSquad( float dt, const InputS &input );
    void  fire( float dt );
    void  moveBullets( float dt );
    void  moveCrowd( float dt );
    void  moveBosses( float dt );
    void  moveGates( float dt );
    void  moveDoors( float dt );
    void  moveBombs( float dt );
    void  feedColumn( float metres );
    void  feedLeft();
    void  feedRight();
    void  buildGrid();
    void  explode( float x, float s, float radius, int pool, int perHead );
    bool  damage( EnemyS &e, int amount );
    bool  damageBoss( BossS &b, int amount );
    void  damageBarrier( GateS &g, int amount, float x );
    void  takeGate( GateS &g, float x );
    void  lose( int soldiers, float x, float s );
    void  syncFigures( float x, float s );
    void  layOut();
    void  emit( EventE type, float x, float s, int value = 0, float radius = 0.0f, GateE kind = GateE::PLUS );
    float random() { return std::uniform_real_distribution<float>( 0.0f, 1.0f )( m_rng ); }
    float random( float a, float b ) { return a + ( b - a ) * random(); }

    LevelS       m_level;
    UpgradesS    m_upgrades;
    std::mt19937 m_rng;
    StateE       m_state = StateE::RUNNING;

    float m_time = 0.0f;
    float m_squadX = 0.0f, m_squadV = 0.0f;
    int   m_count = 1, m_best = 1;
    float m_halfWidth = 0.3f, m_depth = 0.3f;
    float m_rapid = 0.0f;
    float m_strike = 0.0f;
    int   m_kills = 0, m_total = 0;
    float m_front = 60.0f;
    float m_hurry = 1.0f;   ///< the column's pace: faster while its front is far away

    std::vector<FigureS> m_figures;
    std::vector<float>   m_slotX, m_slotS;
    std::vector<EnemyS>  m_enemies;
    std::vector<BossS>   m_bosses;
    std::vector<BulletS> m_bullets;
    std::vector<GateS>   m_left, m_right;
    std::vector<BombS>   m_bombs;
    DoorsS               m_doors;
    std::vector<EventS>  m_events;

    // The column still to come out of the haze.
    size_t m_segment = 0;            ///< which segment of the level
    int    m_segmentLeft = 0;        ///< how many of it are still to come
    int    m_bruteEvery = 0, m_bruteCount = 0;
    int    m_tier = 0;               ///< of this segment
    float  m_elite = 0.0f;           ///< share of the next tier in it
    float  m_nextRow = 0.0f;         ///< metres until the next row
    int    m_waves = 0;
    size_t m_leftIndex = 0;          ///< gates sent down the left channel
    size_t m_rightIndex = 0;         ///< barriers put up in the right channel
    float  m_rightEnd = BarrierAt;    ///< s of the last thing in the right channel
    bool   m_rightFlows = false;

    // The crowd's grid: a counting sort by cell in every step.
    static constexpr float Cell = 0.6f;
    static constexpr int   Columns = 36, Rows = 187;
    std::vector<int>       m_cellStart, m_cellOf, m_order;
    static int             columnOf( float x );
    static int             rowOf( float s );
};

} // namespace headcount
