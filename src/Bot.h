/**
 * @file Bot.h
 * @brief A computer player: tries the levels in the checks, plays the picture behind the title.
 * @author Rene Weller
 */
#pragma once

#include "March.h"

namespace adinfantry
{

/// How it plays: a practised player, a beginner who reacts late and misjudges, or somebody who does nothing.
enum class SkillE : uint8_t { GOOD, CASUAL, IDLE };

class Bot
{
public:
    /**
     * @brief A new player.
     * @param[in] skill how it plays
     * @param[in] seed of its misjudgements
     * @param[in] player whose squad it leads; with two the first holds the middle and the second collects
     */
    explicit Bot( SkillE skill = SkillE::GOOD, unsigned seed = 1, int player = 0 ) : m_skill( skill ), m_rng( seed ), m_player( player ) {}

    /**
     * @brief Decides what to do.
     * @param[in] world the game
     * @param[in] dt seconds since the last call
     * @return the input for the next step
     */
    InputS play( const World &world, float dt );

    /// @return which of the offered cards it takes
    int pick( const World &world );

    /// @return which way it takes in a march, an index into routesOf()
    int route( const MarchS &march );

private:
    enum class PlanE : uint8_t { FIGHT, LEFT, RIGHT };

    void  decide( const World &world );
    float worth( const World &world, const GateS &g ) const;
    /// @return where to stand for the next gate of a channel. @param[in] side -1 left, 1 right
    float stand( const World &world, const std::vector<GateS> &gates, float side ) const;
    /// @return the target moved out from under a falling stone
    float dodge( const World &world, float target ) const;

    SkillE       m_skill;
    std::mt19937 m_rng;
    int          m_player = 0;
    PlanE        m_plan = PlanE::LEFT;
    float        m_wait = 0.0f;
    float        m_target = 0.0f;
    bool         m_strike = false;
    bool         m_awake = true;   ///< whether a beginner notices the stone
};

} // namespace adinfantry
