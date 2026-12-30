/**
 * @file Level.h
 * @brief What a level is made of: the red column, the gates on the left, the barriers with their gates on the right.
 * @author Rene Weller
 */
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace headcount
{

constexpr int Tiers = 4;   ///< red caps, orange, black and gold: 1, 4, 16 and 64 hit points

enum class ThemeE : uint8_t { CANYON, DESERT, GLACIER, EMBER, COUNT };

/// The grades: how near to a player's measured limit the column's hit points lie.
enum class GradeE : uint8_t { EASY, NORMAL, HARD };
constexpr int Grades = 3;

enum class GateE : uint8_t
{
    PLUS,     ///< + value
    TIMES,    ///< x value
    MINUS,    ///< - value: better let it pass
    RAPID,    ///< rapid fire for some seconds
    CHARGE    ///< starts below zero and climbs with every hit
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
};

/// A barrier in the right channel and the gates that queue behind it.
struct BarrierS
{
    int   m_hp = 100;
    int   m_gates = 4;
    GateE m_kind = GateE::PLUS;
    int   m_value = 10;
};

struct LevelS
{
    const char           *m_de = "", *m_en = "";
    ThemeE                m_theme = ThemeE::CANYON;
    int                   m_start = 1;         ///< soldiers at the start
    float                 m_speed = 2.3f;      ///< the column's marching speed, metres per second
    float                 m_distance = 58.0f;  ///< where its front stands at the start
    std::string           m_left = "+";        ///< the left channel's gates in turn: + - r x c and . for a gap
    int                   m_leftValue = 1;     ///< of a + gate
    float                 m_leftRamp = 0.0f;   ///< how much a + gate gains per ten gates
    bool                  m_doors = false;     ///< steel doors in the middle
    std::vector<SegmentS> m_column;
    std::vector<BarrierS> m_right;
    float                 m_casualLimit = 4.0f; ///< factor on the hit points a beginner just masters (--sim --tune)
    float                 m_goodLimit = 5.0f;   ///< the same for a practised player
    int                   m_pars[Grades] = {};  ///< survivors for three stars in every grade (--sim --par)
    // Set by graded():
    float                 m_hard = 1.0f;       ///< factor on the column's hit points
    int                   m_par = 0;           ///< survivors for three stars
    GradeE                m_grade = GradeE::NORMAL;
    bool                  m_endless = false;
    int                   m_number = 0;        ///< 1.. in the campaign
};

/// @return the campaign's levels
const std::vector<LevelS> &campaign();

/**
 * @brief A level in a grade of difficulty: its hit points and its par.
 * @param[in] level one of campaign() or endlessLevel()
 * @param[in] grade the grade
 * @return the level ready for World::start()
 */
LevelS graded( const LevelS &level, GradeE grade );

/// @return the endless mode: its column and barriers grow while it runs (endlessSegment, endlessBarrier)
LevelS endlessLevel();

/**
 * @brief The endless column's n-th segment.
 * @param[in] n 0, 1, 2 ...
 * @return it
 */
SegmentS endlessSegment( int n );

/**
 * @brief The endless mode's n-th barrier.
 * @param[in] n 0, 1, 2 ...
 * @return it
 */
BarrierS endlessBarrier( int n );

/**
 * @brief The stars for a victory.
 * @param[in] level the level
 * @param[in] survivors soldiers left
 * @return 1 to 3
 */
int starsFor( const LevelS &level, int survivors );

} // namespace headcount
