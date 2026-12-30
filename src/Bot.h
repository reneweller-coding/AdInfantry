/**
 * @file Bot.h
 * @brief A computer player: tries the levels in the checks, plays the picture behind the title.
 * @author Rene Weller
 */
#pragma once

#include "World.h"

namespace headcount
{

/// How it plays: a practised player, a beginner who reacts late and misjudges, or somebody who does nothing.
enum class SkillE : uint8_t { GOOD, CASUAL, IDLE };

class Bot
{
public:
    explicit Bot( SkillE skill = SkillE::GOOD, unsigned seed = 1 ) : m_skill( skill ), m_rng( seed ) {}

    /**
     * @brief Decides what to do.
     * @param[in] world the game
     * @param[in] dt seconds since the last call
     * @return the input for the next step
     */
    InputS play( const World &world, float dt );

private:
    enum class PlanE : uint8_t { FIGHT, LEFT, RIGHT };

    void decide( const World &world );

    SkillE       m_skill;
    std::mt19937 m_rng;
    PlanE        m_plan = PlanE::LEFT;
    float        m_wait = 0.0f;
    float        m_target = 0.0f;
    bool         m_strike = false;
};

} // namespace headcount
