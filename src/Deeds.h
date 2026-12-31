/**
 * @file Deeds.h
 * @brief Achievements and the statistics they are taken from.
 * @author Rene Weller
 */
#pragma once

#include "Settings.h"

#include <string>
#include <vector>

namespace adinfantry
{

/// The achievements in the order of their page.
enum class DeedE : uint8_t
{
    FIRST_WIN, LEVELS, HARD, NO_LOSS, HANDMADE, STARS, DUO, SQUAD,
    BLAST, KILLS, MILLION, BARRIERS, SAVED, CREW, GIANTS, THAW,
    BURNT, WAVES, FAR, DAILY, WEEK, MARCH, MARCHED, IRON,
    COUNT
};
constexpr int Deeds = int( DeedE::COUNT );

const char *deedName( DeedE deed );
const char *deedText( DeedE deed );

/// @return the number an achievement asks for, 1 for those that happen or not
long long deedGoal( DeedE deed );

/**
 * @brief How far the player is.
 * @param[in] deed the achievement
 * @param[in] s the player's progress; what a game of just now adds is counted with addGame() first
 * @return up to deedGoal()
 */
long long deedValue( DeedE deed, const SettingsS &s );

/// @return the achievement is won, now or some time ago
bool deedDone( DeedE deed, const SettingsS &s );

/**
 * @brief Adds a game's numbers to the totals: at its end, or on a copy while it runs.
 * @param[in,out] s the player's progress
 * @param[in] world the game
 */
void addGame( SettingsS &s, const World &world );

/**
 * @brief Marks what is won by now.
 * @param[in,out] s where it is marked
 * @param[in] now the progress looked at, s itself or a copy with the running game
 * @return those that were not won before
 */
std::vector<DeedE> newDeeds( SettingsS &s, const SettingsS &now );

/// A line of the statistics page.
struct StatLineS
{
    std::string m_name, m_value;
};

/// @return the statistics page's lines
std::vector<StatLineS> statLines( const SettingsS &s );

} // namespace adinfantry
