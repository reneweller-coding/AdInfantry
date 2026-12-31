/**
 * @file Audio.h
 * @brief The sounds, computed when the game starts, and the music beside the program.
 * @author Rene Weller
 */
#pragma once

#include "World.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace adinfantry
{

enum class SoundE
{
    SHOT, MINIGUN, CANNON, POP, BRUTE, DING, BIG_GATE, BAD_GATE, RAPID, CLANK, BREAK, BOOM, WHISTLE, READY, THUD, STOMP, DOOR,
    HORN, WIN, LOSE, MOVE, OK, BACK, STAR, PROMOTE, THROW, CRACK, SNIPE, FLAME, HEAL, WAVE, CARD, ALARM, DIG, FREEZE, THAW, BLAZE, COUNT
};

/// What the music does.
enum class MoodE { SILENT, MENU, BATTLE_A, BATTLE_B, BOSS };

class Audio
{
public:
    /// Computes the sounds. @param[in] musicDir where the music lies; it may be missing
    void init( const std::string &musicDir );

    /// Computes the sounds and mixes them itself, without a device and without music: pull() gives the mix (a film). In place of init()
    void initOffline();

    /// Mixes the next samples. @param[in,out] out left and right in turn, added to @param[in] frames pairs
    void pull( float *out, unsigned frames );

    static constexpr unsigned Rate = 44100;   ///< samples per second
    void shutdown();

    /// @param[in] music 0..10 @param[in] sound 0..10
    void volumes( int music, int sound );

    /**
     * @brief Plays a sound.
     * @param[in] which the sound
     * @param[in] volume 0..1
     * @param[in] pitch 1 as computed
     * @param[in] x where in the canyon it happens, for left and right
     */
    void play( SoundE which, float volume = 1.0f, float pitch = 1.0f, float x = 0.0f );

    /// Turns what happened in the world into sound. @param[in] world its events are only read
    void take( const World &world );

    /// Sounds the alarm when runners break out. @param[in] world the game
    void warn( const World &world );

    /// The piece to play; the change is a soft one.
    /// @return the piece that is running and has moved on, "none" else
    const char *playing() const;
    void mood( MoodE mood ) { m_wanted = mood; }

    /// Once per frame. @param[in] dt seconds @param[in] crowd 0..1 how near and thick the crowd is
    void update( float dt, float crowd );

    /// Writes every sound as a WAV file (a check by ear and by numbers). @param[in] dir the folder
    void write( const std::string &dir );

private:
    struct VoiceS
    {
        std::vector<Sound> m_all;     ///< the sound and its aliases
        size_t             m_next = 0;
        float              m_gap = 0.0f, m_wait = 0.0f;   ///< least seconds between two
    };
    void add( SoundE which, const std::vector<float> &samples, int voices, float gap );

    /// A sound that is running in the offline mix.
    struct TakeS
    {
        size_t m_raw = 0;
        double m_at = 0.0;
        float  m_step = 1.0f, m_left = 0.0f, m_right = 0.0f;
    };

    bool                            m_ready = false;
    bool                            m_offline = false;
    std::vector<TakeS>              m_takes;
    double                          m_marchAt = 0.0;
    VoiceS                          m_voices[int( SoundE::COUNT )];
    std::vector<std::vector<float>> m_raw;
    Sound                           m_march{};
    float                           m_marchLevel = 0.0f;
    float                           m_musicVolume = 0.6f, m_soundVolume = 0.8f;
    Music                           m_music{};
    std::string                     m_dir;
    MoodE                           m_wanted = MoodE::SILENT, m_playing = MoodE::SILENT;
    float                           m_fade = 0.0f;
    int                             m_streak = 0;        ///< gates in a row: the ding climbs
    float                           m_streakTime = 0.0f;
    bool                            m_warned = false;    ///< of the runners on their way
};

} // namespace adinfantry
