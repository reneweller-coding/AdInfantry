/**
 * @file Game.h
 * @brief The pages, the player's hands and what lies between a level's start and its stars.
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Bot.h"
#include "Effects.h"
#include "Governor.h"
#include "Renderer.h"
#include "Settings.h"

#include <string>

namespace adinfantry
{

/// What the command line asks for.
struct LaunchS
{
    std::string m_settingsDir;
    std::string m_screenshot;       ///< a picture file: the window stays hidden
    float       m_shotAt = 3.0f;    ///< seconds
    float       m_shotEvery = 0.0f; ///< further pictures, numbered
    int         m_shots = 1;
    std::string m_page;             ///< title, levels, endless, daily, upgrades, options, help, help2, help3, help4, pause, cards, result, march, route, deeds, stats
    std::string m_sounds;           ///< folder for the sounds as WAV files
    std::string m_film;             ///< films the run: the sound into this file, the pictures to the standard output (Film.h)
    int         m_level = 0;        ///< start this level at once
    int         m_grade = -1;
    bool        m_endless = false;
    int         m_daily = 0;        ///< the daily run of this date, 20261230
    int         m_today = 0;        ///< pretends another day (the checks)
    int         m_players = 0;      ///< 1 or 2; 0: as in the settings
    std::string m_give;             ///< cards taken at once, their numbers with commas between
    int         m_giant = -1;       ///< a small level with this giant right at the front, for a look at him
    int         m_stage = 0;        ///< straight into this stage of a march
    bool        m_touch = false;    ///< fingers instead of keys, as on a phone; the mouse is one
    int         m_inset = 0;        ///< pixels at both sides that a phone's camera would take (--touch)
    bool        m_demo = false;     ///< the computer plays
    int         m_count = 0;        ///< start with so many soldiers
    int         m_count2 = 0;       ///< the second squad with so many, 0: the same
    float       m_skip = 0.0f;      ///< seconds played before the first picture
    int         m_view = 0;         ///< a close-up, see ViewS::m_shot
    float       m_bench = 0.0f;     ///< seconds of measuring, 0 none
    float       m_quitAfter = 0.0f;
    int         m_width = 0, m_height = 0;
    int         m_language = -1, m_graphics = -1, m_fullscreen = -1;
    bool        m_mute = false;
    bool        m_hidden = false;   ///< a test run that listens to nobody
    bool        m_driven = false;   ///< a hidden window that takes keys: tools/drive.py plays
};

class Game
{
public:
    /// @param[in] launch the command line @param[in,out] settings the player's file, already read @param[in] file its path
    Game( const LaunchS &launch, SettingsS &settings, std::string file ) : m_launch( launch ), m_settings( settings ), m_file( std::move( file ) ) {}

    /// Runs until the player leaves. @return the program's exit code
    int run();

private:
    enum class PageE { TITLE, LEVELS, ENDLESS, DAILY, UPGRADES, OPTIONS, HELP, PLAY, CARDS, PAUSE, RESULT, MARCH, ROUTE, DEEDS };

    /// What was pressed for the menus in this frame.
    struct NavS
    {
        bool m_up = false, m_down = false, m_left = false, m_right = false, m_ok = false, m_back = false, m_prev = false, m_next = false, m_other = false, m_team = false;
    };

    /// Something that pops up at the lower edge for a few seconds.
    struct NoteS
    {
        std::string m_name, m_text;
        bool        m_deed = false;   ///< an achievement
    };

    /// A finger on the screen.
    struct FingerS
    {
        int     m_id = 0;
        Vector2 m_at{};
        bool    m_taken = false;   ///< it pressed a button, or another one leads the squad now
        int     m_player = -1;     ///< whose squad it leads
        float   m_from = 0.0f;     ///< pixels: where it took hold
        float   m_lane = 0.0f;     ///< where the squad was then
    };

    NavS   readNav( float dt );
    void   readPlay( InputS out[MaxPlayers] );   ///< keys, gamepads, mouse and fingers together
    void   readKeys( InputS out[MaxPlayers] );
    void   readFingers();
    /// @return the air strike's button in units: its middle and, as the width, its radius
    Rectangle strikeSpot( int player ) const;
    int    day() const;
    void   update( float dt );
    void   draw( float dt );
    void   open( PageE page );
    void   begin( const LevelS &level );
    void   beginDaily( int day );
    void   again();
    void   beginMarch();
    void   beginStage();
    void   goOn();
    bool   own() const;                          ///< @return the player's own game: it counts for the achievements
    void   countGame();
    void   lookForDeeds( float dt );
    void   tellDeeds( const SettingsS &now );
    void   copyDay( int day );
    void   beginScene();
    void   finish();
    void   save();
    void   applyOptions();
    void   toggleFullscreen();
    void   change( int row, int by );

    void drawTitle();
    void drawLevels();
    void drawEndless();
    void drawDaily();
    void drawCards();
    void drawTasks( float x, float y, float size, bool right );
    void drawTeam();
    void drawRunners();
    void drawUpgrades();
    void drawOptions();
    void drawHelp();
    void drawPlay();
    void drawPause();
    void drawResult();
    void drawMarch();
    void drawRoute();
    void drawMarchEnd();
    void drawDeeds();
    void drawNotes( float dt );
    void drawGrades( float y );
    void drawHints( const std::string &hints );
    bool backTap( const std::string &text );   ///< a way back at the lower left for fingers. @return it was tapped
    bool button( const std::string &text, float x, float y, float w, float h, int index, float size = 28.0f );

    int  bench();

    LaunchS     m_launch;
    SettingsS  &m_settings;
    std::string m_file;
    Renderer    m_renderer;
    Effects     m_effects;
    Audio       m_audio;
    World       m_world;
    Bot         m_bots[MaxPlayers];
    Governor    m_governor;                ///< the automatic graphics level
    NavS        m_nav;

    PageE m_page = PageE::TITLE, m_from = PageE::TITLE;   ///< m_from: where the options were opened
    int   m_focus = 0;
    int   m_level = 0;                 ///< index of the level played or chosen; -1 endless
    bool  m_scene = true;              ///< the world behind the menus, played by the computer
    bool  m_click = false;             ///< the mouse pressed the focused button
    bool  m_pad = false;               ///< the gamepad was used last
    bool  m_quit = false;
    float m_clock = 0.0f;              ///< seconds since the start, for everything that swings
    float m_pageTime = 0.0f;
    float m_repeat = 0.0f;             ///< until a held direction counts again
    float m_overTime = 0.0f;           ///< since the level was decided
    float m_slow = 1.0f;               ///< time runs slower for a moment at the end
    LevelS m_base;                     ///< the level as it began, for another try
    int   m_starsNow = 0, m_starsHad = 0, m_starsShown = 0;   ///< bits of StarE; shown: how many so far
    int   m_helpPage = 0;
    float m_wave = 0.0f;               ///< seconds the last wave's banner still shows
    bool  m_record = false;
    float m_warn = 0.0f;               ///< red edges while the crowd is at the squad
    float m_confetti = 0.0f;
    MarchS m_marched;                  ///< the march that just ended, for its page
    bool  m_counted = true;            ///< this game is in the statistics
    float m_look = 0.0f;               ///< until the achievements are looked at again
    std::vector<NoteS> m_notes;        ///< the first one shows
    float m_noteTime = 0.0f;
    int   m_sheet = 0;                 ///< of the achievements' page: 1 the statistics
    unsigned m_met = 0;                ///< giants seen in this game, bits of GiantE
    GiantE m_metKind = GiantE::STONE;
    float m_metTime = 0.0f;            ///< seconds the last one's sentence still shows
    bool  m_touch = false;             ///< fingers, no keys
    std::vector<FingerS> m_fingers;    ///< those on the screen
    float m_goal[MaxPlayers] = {};     ///< where the fingers lead the squads
    bool  m_going[MaxPlayers] = {};    ///< they are on the way there
    bool  m_strikeTap[MaxPlayers] = {};
    bool  m_pauseTap = false;          ///< a finger on the pause button
    bool  m_away = false;              ///< Android had another app in front
    float m_saved = 0.0f;              ///< when the settings were last written there
    Vector2 m_lastMouse{};
};

/// @return the program runs on a Steam Deck
bool onSteamDeck();

} // namespace adinfantry
