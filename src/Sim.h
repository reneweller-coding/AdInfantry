/**
 * @file Sim.h
 * @brief Checks and balancing without a window.
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace headcount
{

/**
 * @brief Runs the checks.
 * @param[in] suite rules, news, crowd, rates, governor, campaign1 .. campaign5, endless, settings or empty for all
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

} // namespace headcount
