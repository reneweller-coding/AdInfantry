/**
 * @file March.h
 * @brief The march: five stages in a row with one and the same squad. Who falls is missing in the next stage; between two
 *        stages the player chooses the way.
 * @author Rene Weller
 */
#pragma once

#include "World.h"

#include <vector>

namespace adinfantry
{

constexpr int Stages = 5;

/// The ways to the next stage: every one brings something and costs something, only the quiet one costs nothing.
enum class RouteE : uint8_t
{
    REST,       ///< many of the fallen come back
    SNIPER,     ///< a sharpshooter, but more enemies
    FLAMER,     ///< a flamethrower, but runners
    MEDIC,      ///< a medic, but walls of shields
    RECRUITS,   ///< a quarter more soldiers, but brutes
    STRIKE,     ///< the air strike full and quick, but one more giant
    COUNT       ///< none: the first stage
};
constexpr int Routes = int( RouteE::COUNT );

/// A march between two stages; this is what is kept when the player goes away.
struct MarchS
{
    int      m_stage = 0;                ///< the next one, 1 .. Stages; 0: there is no march, Stages + 1: all won
    GradeE   m_grade = GradeE::NORMAL;
    int      m_players = 1;
    unsigned m_seed = 1;
    PackS    m_pack[MaxPlayers];         ///< who goes along; no soldiers before the first stage
    RouteE   m_route = RouteE::COUNT;    ///< the way chosen for this stage, COUNT: not yet
    int      m_back = 0;                 ///< how many come back on the quiet way
    int      m_fallen = 0, m_kills = 0, m_time = 0;   ///< of all stages so far, seconds

    /// @return the soldiers of all squads
    int soldiers() const { return m_pack[0].m_soldiers + ( m_players > 1 ? m_pack[1].m_soldiers : 0 ); }
};

/// @return a march before its first stage
MarchS newMarch( GradeE grade, int players, unsigned seed );

/**
 * @brief The ways one can choose from before the next stage: the quiet one and two others.
 * @param[in] march between two stages
 * @return three, none before the first stage
 */
std::vector<RouteE> routesOf( const MarchS &march );

/**
 * @brief The next stage.
 * @param[in] march between two stages
 * @param[in] route the chosen way, COUNT before the first stage
 * @return the level ready for World::start()
 */
LevelS marchLevel( const MarchS &march, RouteE route );

/// @return what goes into the next stage by a way: the squads with what the way brings
void packFor( const MarchS &march, RouteE route, PackS out[MaxPlayers] );

/**
 * @brief A stage is over: its numbers are added; when it was won, the survivors go on. Two squads share them out anew.
 * @param[in,out] march it
 * @param[in] world the stage's game after its end
 */
void arrive( MarchS &march, const World &world );

/// @return the factor on the hit points of a stage 1 .. Stages, measured (--sim --tune-march)
float &marchHard( int players, GradeE grade, int stage );

} // namespace adinfantry
