/**
 * @file World.h
 * @brief The game without a picture: one or two squads, their bullets, the red crowd, gates, barriers, doors and giants.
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

namespace adinfantry
{

constexpr float LaneHalf    = 5.5f;     ///< half the width of the crowd's lane
constexpr float KerbHalf    = 0.3f;     ///< half the width of a kerb between the lane and a channel
constexpr float ChannelX    = 8.1f;     ///< the middle of the side channels (left at -ChannelX)
constexpr float ChannelHalf = 2.1f;     ///< half the width of a side channel
constexpr float PairSplit   = 7.8f;     ///< a pair of gates: outside of it the outer one counts, inside the inner one
constexpr float PairOuterX  = 9.05f;    ///< the middle of a pair's outer gate
constexpr float PairInnerX  = 6.6f;     ///< the middle of its inner gate
constexpr float WallX       = 10.4f;    ///< the canyon walls
constexpr float SpawnEdge   = 190.0f;   ///< where the crowd comes out of the haze
constexpr float GridEdge    = 100.0f;   ///< up to here the crowd jostles; beyond it marches in step
constexpr float BulletRange = 48.0f;    ///< how far a bullet flies
constexpr float BulletSpeed = 72.0f;    ///< metres per second
constexpr float BarrierAt   = 17.0f;    ///< where the front barrier of the right channel stands
constexpr float DoorAt      = 27.0f;    ///< where the steel doors in the crowd's lane stand
constexpr float SquadReach  = 8.4f;     ///< how far the squad's middle may go to either side
constexpr float RockRadius  = 2.1f;     ///< of a giant's stone
constexpr float RockFlight  = 1.6f;     ///< seconds from his hand to the ground
constexpr float FlameReach  = 9.0f;     ///< metres of a flamethrower
constexpr float FireHalf    = 1.05f;    ///< half the width of a burning trail
constexpr float FireFrom    = -9.0f;    ///< it lies from here ...
constexpr float FireTo      = 8.0f;     ///< ... to here
constexpr float FireTime    = 5.0f;     ///< seconds it burns
constexpr int   MaxFigures  = 132;      ///< more soldiers than this merge into higher ranks
constexpr int   MaxEnemies  = 48000;    ///< alive at once
constexpr int   MaxPlayers  = 2;
constexpr int   Ranks       = 4;        ///< soldier 1, sergeant 10, trooper 100, colossus 1000
constexpr int   MaxTrade    = 4;        ///< of one trade in a squad

/// What one figure of a rank counts.
constexpr int RankValue[Ranks] = { 1, 10, 100, 1000 };
/// Hit points of the crowd's tiers.
constexpr int TierHp[Tiers] = { 1, 4, 16, 64, 256 };

/// One figure of the squad; it stands for RankValue[m_rank] soldiers.
struct FigureS
{
    float m_x = 0.0f, m_s = 0.0f;     ///< where it is
    float m_vx = 0.0f, m_vs = 0.0f;   ///< its speed (it runs to its place in the formation)
    float m_cool = 0.0f;              ///< seconds to its next shot
    float m_recoil = 0.0f;            ///< 1 just after a shot, falling to 0
    float m_pop = 0.0f;               ///< 1 just after joining or a promotion, falling to 0
    float m_phase = 0.0f;             ///< of its steps
    int   m_rank = 0;                 ///< a specialist's: the trade
};

enum class TradeE : uint8_t { SNIPER, FLAMER, MEDIC };

/// One player's squad.
struct SquadS
{
    float m_x = 0.0f, m_v = 0.0f;
    int   m_count = 0;
    float m_halfWidth = 0.3f, m_depth = 0.3f;   ///< of the formation
    int   m_reserve = 0;                        ///< two players: what a beaten squad has collected for its return
    float m_down = 0.0f;                        ///< seconds until it may return
    float m_wounded = 0.0f;                     ///< fallen a medic can still bring back
    float m_healed = 0.0f;                      ///< the part of a soldier brought back so far
    std::vector<FigureS> m_figures;
    std::vector<FigureS> m_specialists;
    std::vector<float>   m_slotX, m_slotS;

    /// @return how many of a trade are with it
    int trade( TradeE t ) const
    {
        int n = 0;
        for ( const FigureS &f : m_specialists ) n += f.m_rank == int( t ) ? 1 : 0;
        return n;
    }
};

enum class EnemyE : uint8_t
{
    PLAIN,     ///< one of the thousands
    BRUTE,     ///< a big one: 25 times the hit points
    SHIELD,    ///< bullets have to break the shield first; blasts, flames and sharpshooters do not care
    RUNNER,    ///< breaks out into the side channel and comes from the flank
    BARREL     ///< carries powder: goes off when he falls or when he arrives
};

/// One of the crowd.
struct EnemyS
{
    float    m_x = 0.0f, m_s = 0.0f;
    float    m_vx = 0.0f;       ///< sideways speed, for the heading
    float    m_phase = 0.0f;    ///< of its steps
    float    m_pace = 1.0f;     ///< its own speed, about 1
    float    m_fight = 0.0f;    ///< seconds in contact with the squad
    float    m_flash = 0.0f;    ///< 1 just after a hit it survived
    int      m_hp = 1;
    int      m_shield = 0;      ///< hit points of the shield
    uint16_t m_wave = 0;        ///< the segment it belongs to
    uint8_t  m_tier = 0;
    EnemyE   m_kind = EnemyE::PLAIN;
    int8_t   m_side = 0;        ///< a runner's channel: -1 left, 1 right
};

/// A giant within the crowd.
struct BossS
{
    float    m_x = 0.0f, m_s = 0.0f;
    float    m_phase = 0.0f, m_flash = 0.0f, m_stomp = 0.0f;
    float    m_stompCool = 1.0f;
    float    m_throw = 1.2f;     ///< seconds to his next stone
    float    m_since = -1.0f;    ///< seconds since he came into range; -1 before
    int      m_hp = 1, m_maxHp = 1;
    float    m_radius = 1.9f;
    uint16_t m_wave = 0;
    GiantE   m_kind = GiantE::STONE;
    float    m_dive = 0.0f;       ///< the sand giant: seconds left under the ground
    float    m_diveWait = 1.5f;   ///< seconds until he dives again
    float    m_diveX = 0.0f;      ///< where he will come up
    float    m_down = 0.0f;       ///< 0 stands on the ground .. 1 beneath it
    int      m_throws = 0;        ///< how many so far

    /// @return bullets, flames and blasts reach him
    bool open() const { return m_hp > 0 && m_down < 0.5f; }
};

/// What a giant has thrown, on its way.
struct RockS
{
    float  m_x0 = 0.0f, m_s0 = 0.0f;   ///< his hand
    float  m_x = 0.0f, m_s = 0.0f;     ///< where it will land
    float  m_time = RockFlight;        ///< seconds until then
    GiantE m_by = GiantE::STONE;
    bool   m_frost = false;            ///< the ice giant's breath for a channel's gates: hurts nobody
};

/// The fire giant's trail along the lane: burns whoever stands in it, his own people too.
struct FireS
{
    float m_x = 0.0f;
    float m_time = FireTime;   ///< seconds left
    float m_tick = 0.0f;
};

struct BulletS
{
    float m_x = 0.0f, m_s = 0.0f, m_vx = 0.0f, m_y = 0.0f;
    float m_from = 0.0f;   ///< s where it was fired
    int   m_damage = 1;
    int   m_rank = 0;
};

/// A gate or, in the right channel, a barrier (m_maxHp > 0).
struct GateS
{
    float  m_s = 0.0f;
    GateE  m_kind = GateE::PLUS;
    int    m_value = 1;
    int    m_base = 1;               ///< the value without the cards
    int    m_hp = 0, m_maxHp = 0;    ///< a barrier's; 0: a gate
    float  m_hits = 0.0f;            ///< a charge gate's hits so far
    float  m_shake = 0.0f;
    float  m_ice = 0.0f, m_iceMax = 0.0f;   ///< hits until a frozen gate is free again
    int8_t m_half = 0;               ///< 0 a whole gate, 1 a pair's outer one, 2 its inner one (the next in the list)
    bool   m_done = false;           ///< taken or gone by
};

/// A bomb of the air strike on its way.
struct BombS
{
    float m_x = 0.0f, m_s = 0.0f, m_time = 0.0f;   ///< seconds until it lands
};

/// A barrel that goes off in a moment.
struct PowderS
{
    float m_x = 0.0f, m_s = 0.0f, m_time = 0.0f;
    int   m_tier = 0;
};

/// Two steel doors across the crowd's lane; one of them can be shut.
struct DoorsS
{
    bool  m_present = false;
    float m_left = 0.0f, m_right = 0.0f;   ///< 0 down in the floor, 1 shut
    float m_time = 0.0f;
};

/// The endless mode's cards.
enum class CardE : uint8_t
{
    RECRUITS,   ///< a quarter more comrades at once
    RATE,       ///< rate of fire
    PIERCE,     ///< piercing bullets
    RADIO,      ///< the air strike loads faster
    CROWBAR,    ///< barriers break sooner
    SNIPER,     ///< a sharpshooter joins
    FLAMER,     ///< a flamethrower joins
    MEDIC,      ///< a medic joins
    SUPPLY,     ///< the blue gates give more
    BOUNTY,     ///< the yellow gates give more
    BOMBS,      ///< larger bombs
    POWDER,     ///< larger barrel blasts and more barrels
    MUD,        ///< the column marches slower
    RANGE,      ///< bullets fly farther
    RAPID,      ///< purple gates last longer
    FLAG,       ///< once: a beaten squad stands up again
    COUNT
};
constexpr int Cards = int( CardE::COUNT );

/// @return how often a card can be taken
int cardMax( CardE card );

enum class EventE : uint8_t
{
    SHOT,            ///< m_value the rank
    HIT,             ///< a bullet that did not kill
    KILL,            ///< m_value the tier + 8 * its EnemyE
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
    BOSS_DEAD,       ///< m_value the giant
    BOSS_THROW,      ///< a stone leaves his hand
    ROCK,            ///< it lands, m_value the giant
    BOSS_DIVE,       ///< the sand giant goes under
    BOSS_RISE,       ///< and comes up again
    FREEZE,          ///< gates freeze, m_x their channel
    THAW,            ///< one is shot free
    ICED,            ///< a frozen one was run into: nothing gained
    FIRE,            ///< a trail begins to burn
    SHIELD_HIT,
    SHIELD_BREAK,
    BARREL,          ///< a barrel goes off, m_value how many it felled
    SNIPE,           ///< a sharpshooter's shot from m_x, m_s to m_x2, m_s2
    FLAME,           ///< a flamethrower's breath from m_x, m_s; m_x2 its direction
    HEAL,            ///< a medic brings m_value back
    WAVE,            ///< endless: wave m_value is beaten
    RETURN,          ///< a beaten squad stands up again
    WIN,
    LOSE
};

struct EventS
{
    EventE m_type;
    float  m_x = 0.0f, m_s = 0.0f, m_radius = 0.0f;
    int    m_value = 0;
    GateE  m_kind = GateE::PLUS;
    float  m_x2 = 0.0f, m_s2 = 0.0f;
};

/// What a player does in a step.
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

/// What the stars' tasks and the result page count.
struct TallyS
{
    int   m_fallen = 0;        ///< soldiers lost
    int   m_barriers = 0;      ///< shot down
    int   m_barrels = 0;       ///< gone off
    int   m_blast = 0;         ///< most felled by one barrel
    int   m_powdered = 0;      ///< felled by all barrels together
    int   m_strikes = 0;       ///< air strikes called
    int   m_runners = 0;       ///< runners who got through
    int   m_rocks = 0;         ///< stones that hit
    int   m_saved = 0;         ///< brought back by medics
    float m_giant = 0.0f;      ///< the longest a giant stood in range, seconds
    int   m_gates = 0;         ///< taken
    int   m_thawed = 0;        ///< gates shot free of the ice
    int   m_burnt = 0;         ///< enemies who fell in the fire giant's own trail
    int   m_giants[Giants] = {};   ///< beaten
};

enum class StateE : uint8_t { RUNNING, WON, LOST };

/// The stars as bits: the victory, few losses, the level's own task.
enum StarE { STAR_WIN = 1, STAR_LOSSES = 2, STAR_TASK = 4 };

class World
{
public:
    /**
     * @brief Sets a level up: the squads, the visible part of the crowd, the gates.
     * @param[in] level the level; an endless one makes its own supplies
     * @param[in] upgrades the players' equipment
     * @param[in] seed of all chance in the level; the column, the gates and the cards follow from it alone
     * @param[in] players 1 or 2
     */
    void start( const LevelS &level, const UpgradesS &upgrades, unsigned seed, int players = 1 );

    /**
     * @brief Moves everything on. Longer steps than 1/50 s are split. Nothing moves while a card is to be chosen.
     * @param[in] dt seconds
     * @param[in] first what the first player does
     * @param[in] second what the second player does
     */
    void step( float dt, const InputS &first, const InputS &second = {} );

    // What the picture, the sound and the tests look at.
    StateE                      state() const { return m_state; }
    const LevelS               &level() const { return m_level; }
    int                         players() const { return int( m_squads.size() ); }
    const SquadS               &squad( int p = 0 ) const { return m_squads[size_t( p )]; }
    int                         count() const;                              ///< of all squads
    int                         best() const { return m_best; }              ///< the largest head count so far
    int                         kills() const { return m_kills; }
    int                         total() const { return m_total; }            ///< of the column; 0 in the endless mode
    float                       time() const { return m_time; }
    float                       front() const { return m_front; }            ///< s of the crowd's front, without runners
    float                       flank() const { return m_flank; }            ///< s of the nearest runner
    float                       strikeCharge() const { return m_strike; }
    float                       rapid() const { return m_rapid; }            ///< seconds of rapid fire left
    int                         wave() const { return m_cleared + 1; }       ///< endless: the wave being fought
    float                       damagePerSecond( int p = 0 ) const;
    float                       range() const;                              ///< of a bullet
    float                       bombRadius() const;
    const TallyS               &tally() const { return m_tally; }
    const std::vector<EnemyS>  &enemies() const { return m_enemies; }
    const std::vector<BossS>   &bosses() const { return m_bosses; }
    const std::vector<RockS>   &rocks() const { return m_rocks; }
    const std::vector<FireS>   &fires() const { return m_fires; }
    const std::vector<BulletS> &bullets() const { return m_bullets; }
    const std::vector<GateS>   &left() const { return m_left; }
    const std::vector<GateS>   &right() const { return m_right; }
    const std::vector<BombS>   &bombs() const { return m_bombs; }
    const DoorsS               &doors() const { return m_doors; }
    std::vector<EventS>        &events() { return m_events; }                ///< the caller clears them

    /// @return the cards to choose from; empty while the game runs
    const std::vector<CardE> &offer() const { return m_offer; }
    /// @return how often a card was taken
    int card( CardE c ) const { return m_cards[int( c )]; }
    /// Takes one of the offered cards. @param[in] i its place in offer()
    void choose( int i );
    /// Gives a card at once (tests, the picture tool). @param[in] c the card
    void take( CardE c );

    /// @return the stars this game is worth now, see StarE; the victory's one is set while the level still runs
    int stars() const;
    /// @return how far the third star's number has come
    int progress() const;

    /**
     * @brief The figures per rank for a head count: as many figures as fit, the rest merged ten to one.
     * @param[in] count soldiers
     * @param[out] out figures of every rank
     */
    static void ranksFor( int count, int out[Ranks] );

    /**
     * @brief Changes a head count (tests and the picture tool; the game itself does it through gates and losses).
     * @param[in] count the new head count
     * @param[in] p the player
     */
    void setCount( int count, int p = 0 );
    /// @return what a squad takes along into the next stage of a march. @param[in] p the player
    PackS pack( int p ) const;
    /// Adds a specialist. @param[in] t the trade @param[in] p the player @return false when there are enough
    bool hire( TradeE t, int p = 0 );

private:
    void  tick( float dt, const InputS *input );
    void  moveSquad( SquadS &q, float dt, const InputS &input );
    void  fire( SquadS &q, float dt );
    void  fireSpecialists( SquadS &q, float dt );
    void  snipe( FigureS &f, const SquadS &q );
    void  burn( FigureS &f, const SquadS &q );
    void  moveBullets( float dt );
    void  moveCrowd( float dt );
    void  moveBosses( float dt );
    void  moveRocks( float dt );
    void  moveFires( float dt );
    void  toss( BossS &b );
    void  dive( BossS &b, const SquadS *q, float dt );
    void  freeze( std::vector<GateS> &gates, float x );
    void  moveGates( float dt );
    void  moveDoors( float dt );
    void  moveBombs( float dt );
    void  movePowder( float dt );
    void  feedColumn( float metres );
    void  beginSegment();
    void  spawnRow();
    EnemyS spawned( float x, float s, EnemyE kind );
    void  feedLeft();
    void  feedRight();
    GateS gateOf( char code, int plus );
    void  reprice();
    void  buildGrid();
    int   explode( float x, float s, float radius, int pool, int perHead, bool through = false );
    bool  damage( EnemyS &e, int amount, bool through = false );
    bool  damageBoss( BossS &b, int amount );
    void  damageBarrier( GateS &g, int amount, float x );
    void  takeGate( GateS &g, float x, SquadS &q );
    void  gain( SquadS &q, int soldiers, float x );
    void  lose( SquadS &q, int soldiers, float x, float s );
    void  standUp( SquadS &q, int soldiers );
    void  deal();
    void  syncFigures( SquadS &q, float x, float s );
    void  layOut( SquadS &q );
    /// @return the standing squad nearest to x, nullptr when none stands
    SquadS *nearest( float x );
    EventS &emit( EventE type, float x, float s, int value = 0, float radius = 0.0f, GateE kind = GateE::PLUS );
    float random() { return std::uniform_real_distribution<float>( 0.0f, 1.0f )( m_rng ); }
    float random( float a, float b ) { return a + ( b - a ) * random(); }
    /// The chance of the column: a generator of its own, so a seed always brings the same column.
    float lot() { return std::uniform_real_distribution<float>( 0.0f, 1.0f )( m_lots ); }
    float lot( float a, float b ) { return a + ( b - a ) * lot(); }

    LevelS       m_level;
    UpgradesS    m_upgrades;
    std::mt19937 m_rng, m_lots;
    unsigned     m_seed = 0;
    StateE       m_state = StateE::RUNNING;

    float  m_time = 0.0f;
    int    m_best = 1;
    float  m_rapid = 0.0f;
    float  m_strike = 0.0f;
    int    m_kills = 0, m_total = 0;
    float  m_front = 60.0f, m_flank = 200.0f;
    float  m_hurry = 1.0f;   ///< the column's pace: faster while its front is far away
    TallyS m_tally;

    std::vector<SquadS>  m_squads;
    std::vector<EnemyS>  m_enemies;
    std::vector<BossS>   m_bosses;
    std::vector<RockS>   m_rocks;
    std::vector<FireS>   m_fires;
    std::vector<BulletS> m_bullets;
    std::vector<GateS>   m_left, m_right;
    std::vector<BombS>   m_bombs;
    std::vector<PowderS> m_powder;
    DoorsS               m_doors;
    std::vector<EventS>  m_events;

    int                m_cards[Cards] = {};
    std::vector<CardE> m_offer;
    int                m_dealt = 0;          ///< waves a card was dealt for
    int                m_cleared = 0;        ///< waves beaten
    std::vector<int>   m_alive;              ///< heads left of every segment that has begun

    // The column still to come out of the haze.
    size_t m_segment = 0;            ///< which segment of the level
    int    m_segmentLeft = 0;        ///< how many of it are still to come
    int    m_shieldsLeft = 0;
    /// Every so many heads one of these comes along: brutes, barrels, a group of runners.
    struct TurnS
    {
        int m_every = 0, m_count = 0, m_left = 0;
    };
    TurnS  m_bruteTurn, m_barrelTurn, m_runnerTurn;
    int    m_tier = 0;               ///< of this segment
    float  m_elite = 0.0f;           ///< share of the next tier in it
    float  m_extra = 1.0f;           ///< factor beyond the highest tier
    float  m_nextRow = 0.0f;         ///< metres until the next row
    std::vector<std::pair<char, char>> m_pattern;   ///< the left channel's gates: one, or a pair
    size_t m_leftIndex = 0;          ///< gates sent down the left channel
    size_t m_rightIndex = 0;         ///< barriers put up in the right channel
    float  m_rightEnd = BarrierAt;    ///< s of the last thing in the right channel

    // The crowd's grid: a counting sort by cell in every step.
    static constexpr float Cell = 0.6f;
    static constexpr int   Columns = 36, Rows = 187;
    std::vector<int>       m_cellStart, m_cellOf, m_order;
    int                    m_rowCount[Rows] = {};   ///< without the runners
    static int             columnOf( float x );
    static int             rowOf( float s );
};

} // namespace adinfantry
