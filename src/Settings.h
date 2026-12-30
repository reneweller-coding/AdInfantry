/**
 * @file Settings.h
 * @brief The player's options and progress, a small text file of key=value lines.
 * @author Rene Weller
 */
#pragma once

#include "World.h"

#include <string>

namespace headcount
{

constexpr int MaxLevels  = 40;
constexpr int UpgradeMax = 4;
constexpr int Upgrades   = 5;

struct SettingsS
{
    // Options
    int  m_music = 6;            ///< 0..10
    int  m_sound = 8;            ///< 0..10
    int  m_language = 0;         ///< 0 German, 1 English
    int  m_graphics = 2;         ///< 0 low, 1 medium, 2 high
    int  m_fullscreen = -1;      ///< -1 not chosen yet: a window, on the Steam Deck the whole screen
    int  m_fps = 0;              ///< 1: show the frame rate
    int  m_shake = 1;            ///< the camera shakes with explosions
    int  m_rumble = 1;           ///< the gamepad rumbles
    // Progress
    int  m_grade = 1;                       ///< the grade chosen last, see GradeE
    int  m_stars[MaxLevels][Grades] = {};
    int  m_bestCount[MaxLevels][Grades] = {}; ///< most survivors
    int  m_upgrade[Upgrades] = {};          ///< start, rate, pierce, strike, crowbar
    int  m_endlessKills[Grades] = {};
    int  m_endlessTime[Grades] = {};        ///< seconds
    int  m_endlessWave[Grades] = {};
    long long m_totalKills = 0;

    /// @return all stars won: the best of the three grades per level and one more for a victory on hard
    int starsWon() const;
    /// @return stars spent on equipment
    int starsSpent() const;
    /// @return the price of a further step of an upgrade, 0 when it is complete
    int price( int upgrade ) const;
    /// @return the levels open to play: everything won in any grade and the one after it
    int open( int levels ) const;
    /// @return the equipment for the world
    UpgradesS upgrades() const;

    /**
     * @brief Reads the file; what is missing or makes no sense keeps its default.
     * @param[in] file path
     * @return false when there is none
     */
    bool load( const std::string &file );

    /**
     * @brief Writes the file through a second one, so a crash never leaves half of it.
     * @param[in] file path
     * @return false when it cannot be written
     */
    bool save( const std::string &file ) const;
};

/**
 * @brief The folder for settings: --settings-dir, HEADCOUNT_SETTINGS_DIR, else %APPDATA%\Headcount or ~/.config/headcount.
 * @param[in] given the command line's choice, empty for none
 * @return the folder; it is made when missing
 */
std::string settingsFolder( const std::string &given );

} // namespace headcount
