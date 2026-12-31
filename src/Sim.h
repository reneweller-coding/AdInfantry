/**
 * @file Sim.h
 * @brief Checks and balancing without a window.
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace adinfantry
{

/**
 * @brief Runs the checks.
 * @param[in] suite rules, news, giants, march, crowd, rates, governor, campaign1 .. campaign5, endless, settings or empty for all
 * @param[in] settingsDir a scratch folder for the settings suite
 * @return 0 when everything holds, else 1
 */
int runChecks( const std::string &suite, const std::string &settingsDir );

/**
 * @brief Lets the computer players try the campaign and prints a table: wins, survivors, time, crowd.
 * @param[in] only a level's number, 0 for all
 * @param[in] seeds games per level and player
 * @return 0
 */
int printPar( int only, int seeds );

/**
 * @brief Measures how hard every level may become: the factor on the hit points the computer players still master.
 * @param[in] only a level's number, 0 for all
 * @param[in] seeds games per try
 * @return 0
 */
int printTune( int only, int seeds );

/**
 * @brief Measures how hard the march's stages may be, one after the other with the squads that arrive there.
 * @param[in] players 1 or 2
 * @param[in] grade 0 .. 2, -1 for all
 * @param[in] games marches per try
 * @return 0; the lines are what stands in March.cpp
 */
int tuneMarch( int players, int grade, int games );

/**
 * @brief Lets the computer players march and prints how far they come, also by one way only.
 * @param[in] players 1 or 2
 * @param[in] games marches per line
 * @return 0
 */
int printMarch( int players, int games );

} // namespace adinfantry
