/**
 * @file Settings.h
 * @brief The player's options and progress, a small text file of key=value lines.
 * @author Rene Weller
 */
#pragma once

#include "March.h"

#include <string>

namespace adinfantry
{

constexpr int MaxLevels  = 40;
constexpr int UpgradeMax = 4;
constexpr int Upgrades   = 5;
constexpr int KeptDays   = 14;   ///< daily runs whose results are kept

/// The result of an endless game.
struct RunS
{
    int m_kills = 0;
    int m_time = 0;      ///< seconds
    int m_wave = 0;
};

/// A day's best daily run.
struct DayS
{
    int  m_day = 0;      ///< 20261230
    RunS m_best[MaxPlayers];   ///< alone and with two players
};

/// The farthest march of a grade.
struct MarchBestS
{
    int m_stages = 0;    ///< got through
    int m_soldiers = 0;  ///< who came through all of them, or the most before the end
    int m_kills = 0;
};

/// What is counted over all games; the names in the file are in Settings.cpp in the same order.
enum class StatE : uint8_t
{
    GAMES, TIME, WINS, GATES, BARRIERS, BARRELS, POWDERED, STRIKES, FALLEN, SAVED, THAWED, BURNT, STONE, SAND, ICE, FIRE, DAYS, CLEAN, HANDMADE, DUO,
    BEST_SQUAD, BEST_BLAST, BEST_WAVE, BEST_CREW,
    COUNT
};
constexpr int Stats = int( StatE::COUNT );
constexpr int MaxDeeds = 32;   ///< room for achievements, see Deeds.h

struct SettingsS
{
    // Options
    int  m_music = 6;            ///< 0..10
    int  m_sound = 8;            ///< 0..10
    int  m_language = 0;         ///< 0 German, 1 English
    int  m_graphics = 3;         ///< 0 low, 1 medium, 2 high, 3 as high as the frame rate allows (Governor)
    int  m_auto = 2;             ///< the level the automatic one came to last
    int  m_fullscreen = -1;      ///< -1 not chosen yet: a window, on the Steam Deck the whole screen
    int  m_fps = 0;              ///< 1: show the frame rate
    int  m_shake = 1;            ///< the camera shakes with explosions
    int  m_rumble = 1;           ///< the gamepad rumbles
    // Progress
    int  m_grade = 1;                       ///< the grade chosen last, see GradeE
    int  m_players = 1;                     ///< 1 or 2 at this device
    int  m_stars[MaxLevels][Grades] = {};   ///< won so far, bits of StarE
    int  m_bestCount[MaxLevels][Grades] = {}; ///< most survivors
    int  m_upgrade[Upgrades] = {};          ///< start, rate, pierce, strike, crowbar
    RunS m_endless[MaxPlayers][Grades];     ///< the best endless games, alone and with two players
    RunS m_old[Grades];                     ///< records of version 0.1, whose endless mode was another one
    std::vector<DayS> m_days;               ///< the daily runs, the latest first
    long long m_totalKills = 0;
    long long m_stat[Stats] = {};             ///< see StatE
    int  m_deeds[MaxDeeds] = {};              ///< 1: this achievement is won, see DeedE
    MarchBestS m_marches[MaxPlayers][Grades]; ///< the farthest marches, alone and with two players
    MarchS m_march;                           ///< the march that waits to be continued

    /// @return all stars won: every level's three, in whatever grade, and one more for a victory on hard
    int starsWon() const;
    /// @return stars spent on equipment
    int starsSpent() const;
    /// @return the number of stars in a mask of StarE
    static int countStars( int mask ) { return ( mask & 1 ) + ( mask >> 1 & 1 ) + ( mask >> 2 & 1 ); }

    /**
     * @brief Keeps a daily run when it is the day's best.
     * @param[in] day the date
     * @param[in] players 1 or 2
     * @param[in] run the result
     * @return true for a new best
     */
    bool keepDay( int day, int players, const RunS &run );
    /// Keeps a march when it is the farthest of its grade. @param[in] march it, over @return true for a new best
    bool keepMarch( const MarchS &march );
    /// @return the day's best, empty when it was not played
    RunS day( int day, int players ) const;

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
 * @brief The folder for settings: --settings-dir, ADINFANTRY_SETTINGS_DIR, else %APPDATA%\AdInfantry or ~/.config/adinfantry.
 * @param[in] given the command line's choice, empty for none
 * @return the folder; it is made when missing
 */
std::string settingsFolder( const std::string &given );

} // namespace adinfantry
