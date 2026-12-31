/**
 * @file Level.h
 * @brief What a level is made of: the red column, the gates on the left, the barriers with their gates on the right, the tasks.
 * @author Rene Weller
 */
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace adinfantry
{

constexpr int Tiers = 5;   ///< red caps, orange, black, gold and crystal: 1, 4, 16, 64 and 256 hit points

enum class ThemeE : uint8_t { CANYON, DESERT, GLACIER, EMBER, COUNT };

/// The giants, one per world in the same order.
enum class GiantE : uint8_t
{
    STONE,   ///< throws rocks
    SAND,    ///< dives into the ground, where nothing hits him, and comes up elsewhere
    ICE,     ///< freezes gates until they are shot free
    FIRE     ///< throws a burning trail across the squad's ground
};
constexpr int Giants = 4;

constexpr int Trades = 3;   ///< the specialists: sharpshooter, flamethrower, medic

/// What a squad brings along into a level (the march): soldiers and specialists of every trade.
struct PackS
{
    int m_soldiers = 0;
    int m_trade[Trades] = {};
};

/// The grades: how near to a player's measured limit the column's hit points lie.
enum class GradeE : uint8_t { EASY, NORMAL, HARD };
constexpr int Grades = 3;

enum class GateE : uint8_t
{
    PLUS,     ///< + value
    TIMES,    ///< x value
    MINUS,    ///< - value: better let it pass
    RAPID,    ///< rapid fire for some seconds
    CHARGE,   ///< starts below zero and climbs with every hit
    PERCENT,  ///< + value per cent of the squad
    SNIPER,   ///< a sharpshooter joins
    FLAMER,   ///< a flamethrower joins
    MEDIC     ///< a medic joins
};

/// A piece of the red column.
struct SegmentS
{
    int   m_count = 0;           ///< heads
    float m_hp = 1.0f;           ///< mean hit points of a head: the two tiers around it are mixed
    float m_spacing = 0.46f;     ///< metres between two of them
    float m_gap = 0.0f;          ///< empty metres in front of it
    int   m_brutes = 0;          ///< big ones, spread over the segment
    int   m_boss = 0;            ///< hit points of a giant in the middle of it, 0: none
    int   m_shields = 0;         ///< a wall of shield bearers at its front
    int   m_runners = 0;         ///< quick ones who break out into the side channels, in groups
    int   m_barrels = 0;         ///< carriers of powder barrels, spread over the segment
    int   m_giant = -1;          ///< which giant, see GiantE; -1: the one of the world
};

/// A barrier in the right channel and the gates that queue behind it.
struct BarrierS
{
    int   m_hp = 100;
    int   m_gates = 4;
    int   m_value = 10;
    char  m_last = 0;            ///< the last gate of the queue is a pair: a + gate and this one (see LevelS::m_left)
};

/// What the third star asks for.
enum class TaskE : uint8_t
{
    TIME,        ///< win within so many seconds
    SIZE,        ///< have so many comrades at once
    BARRIERS,    ///< shoot down so many barriers
    BARRELS,     ///< fell so many with powder barrels, all together
    GIANT,       ///< beat every giant within so many seconds after its first stone
    NO_STRIKE,   ///< win without the air strike
    RUNNERS,     ///< at most so many runners get through
    BLAST        ///< fell so many with one barrel
};

struct TaskS
{
    TaskE m_type = TaskE::SIZE;
    int   m_value[Grades] = {};
};

/// What makes a day of the daily run special; several can meet.
enum ModE : unsigned
{
    MOD_RUNNERS = 1u,   ///< three times as many runners
    MOD_GIANTS = 2u,    ///< a giant in every third wave
    MOD_BARRELS = 4u,   ///< barrels everywhere
    MOD_SHIELDS = 8u,   ///< double walls of shields
    MOD_PAIRS = 16u,    ///< twice as many double gates
    MOD_HURRY = 32u     ///< everything marches a fifth faster
};
constexpr int Mods = 6;

struct LevelS
{
    const char           *m_de = "", *m_en = "";
    ThemeE                m_theme = ThemeE::CANYON;
    int                   m_start = 1;         ///< soldiers at the start
    float                 m_speed = 2.3f;      ///< the column's marching speed, metres per second
    float                 m_distance = 58.0f;  ///< where its front stands at the start
    /// The left channel's gates in turn: + - r x c as in GateE, P a big plus, % a percentage, S F M the specialists,
    /// . for a gap, (ab) for a pair: a outside at the wall, b inside at the kerb; only one of them can be taken. A number
    /// behind a gate repeats it: +12.
    std::string           m_left = "+";
    int                   m_leftValue = 1;     ///< of a + gate
    float                 m_leftRamp = 0.0f;   ///< how much a + gate gains per ten gates
    bool                  m_doors = false;     ///< steel doors in the middle
    std::vector<SegmentS> m_column;
    std::vector<BarrierS> m_right;
    float                 m_casualLimit = 4.0f; ///< factor on the hit points a beginner just masters (--sim --tune)
    float                 m_goodLimit = 5.0f;   ///< the same for a practised player
    float                 m_duo = 1.5f;         ///< how many times that two players master together
    int                   m_losses[Grades] = {}; ///< the second star: at most so many fallen (--sim --par)
    TaskS                 m_task;                ///< the third star
    // Set by graded():
    float                 m_hard = 1.0f;       ///< factor on the column's hit points
    int                   m_lossLimit = 0;
    int                   m_goal = 0;          ///< the third star's number
    GradeE                m_grade = GradeE::NORMAL;
    bool                  m_endless = false;
    int                   m_day = 0;           ///< the daily run's date, 20261230; 0: none
    unsigned              m_mods = 0;          ///< see ModE
    int                   m_number = 0;        ///< 1.. in the campaign
    int                   m_stage = 0;         ///< 1.. in the march (March.h)
    PackS                 m_pack[2];           ///< the march: what the squads bring; no soldiers: m_start counts
    float                 m_charge = 0.35f;    ///< the air strike's charge at the start
    float                 m_radio = 1.0f;      ///< how fast it loads
};

/// @return the campaign's levels
const std::vector<LevelS> &campaign();

/**
 * @brief A level in a grade of difficulty: its hit points and what its stars ask for.
 * @param[in] level one of campaign(), endlessLevel() or dailyLevel()
 * @param[in] grade the grade
 * @param[in] players 1 or 2: two squads meet a tougher column
 * @return the level ready for World::start()
 */
LevelS graded( const LevelS &level, GradeE grade, int players = 1 );

/**
 * @brief A stage of the march before the chosen way changes it (March.h).
 * @param[in] stage 1 .. 5
 * @param[in] seed of the march: which of several left channels
 * @return the level; its hit points are not graded
 */
LevelS marchStage( int stage, unsigned seed );

/// @return the endless mode: its column and barriers grow while it runs (endlessSegment, endlessBarrier)
LevelS endlessLevel();

/**
 * @brief The daily run: an endless one whose world, gates and cards follow from the date alone.
 * @param[in] day the date as a number, 20261230
 * @return the level
 */
LevelS dailyLevel( int day );

/**
 * @brief The endless column's n-th wave.
 * @param[in] n 0, 1, 2 ...
 * @param[in] mods the day's special rules
 * @return it
 */
SegmentS endlessSegment( int n, unsigned mods = 0 );

/**
 * @brief The endless mode's n-th barrier.
 * @param[in] n 0, 1, 2 ...
 * @return it
 */
BarrierS endlessBarrier( int n );

} // namespace adinfantry
