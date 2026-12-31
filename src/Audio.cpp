/**
 * @file Audio.cpp
 * @brief Computing the sounds; see Audio.h.
 * @author Rene Weller
 */
#include "Audio.h"

#include "Platform.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>

namespace adinfantry
{

namespace
{

constexpr int   Rate = int( Audio::Rate );
constexpr float Tau  = 6.2831853f;

/// Noise, filters and envelopes for one sound.
class Maker
{
public:
    explicit Maker( float seconds, unsigned seed = 1 ) : m_out( size_t( seconds * Rate ), 0.0f ), m_seed( seed * 7919u + 17u ) {}

    /// Adds f( t ) over the whole length.
    Maker &add( const std::function<float( float )> &f )
    {
        for ( size_t i = 0; i < m_out.size(); i++ ) m_out[i] += f( float( i ) / Rate );
        return *this;
    }

    /// A tone gliding from f0 to f1 with a decay; its phase runs on, so nothing clicks.
    Maker &tone( float start, float f0, float f1, float glide, float decay, float level, float harmonics = 0.0f )
    {
        float phase = 0.0f;
        for ( size_t i = size_t( start * Rate ); i < m_out.size(); i++ )
        {
            const float t = float( i ) / Rate - start;
            const float f = f1 + ( f0 - f1 ) * std::exp( -t / glide );
            phase += Tau * f / Rate;
            const float env = std::min( 1.0f, t * 700.0f ) * std::exp( -t / decay );
            m_out[i] += level * env * ( std::sin( phase ) + harmonics * std::sin( 2.0f * phase ) + 0.5f * harmonics * std::sin( 3.0f * phase ) );
        }
        return *this;
    }

    /// Noise between two corner frequencies with a decay.
    Maker &hiss( float start, float low, float high, float attack, float decay, float level )
    {
        float       a = 0.0f, b = 0.0f, c = 0.0f;
        const float ka = 1.0f - std::exp( -Tau * high / Rate ), kb = 1.0f - std::exp( -Tau * low / Rate );
        for ( size_t i = size_t( start * Rate ); i < m_out.size(); i++ )
        {
            const float t = float( i ) / Rate - start;
            m_seed = m_seed * 1664525u + 1013904223u;
            const float n = float( int( m_seed >> 8 ) & 0xffff ) / 32768.0f - 1.0f;
            a += ka * ( n - a );
            c += ka * ( a - c );
            b += kb * ( c - b );
            m_out[i] += level * ( c - b ) * std::min( 1.0f, t / std::max( attack, 0.0005f ) ) * std::exp( -t / decay );
        }
        return *this;
    }

    /// Bends the peaks: a deep tone gets overtones, so a blast is heard on the Deck's small speakers too.
    Maker &drive( float amount )
    {
        float top = 1e-6f;
        for ( float v : m_out ) top = std::max( top, std::fabs( v ) );
        for ( float &v : m_out ) v = std::tanh( amount * v / top + 0.25f ) - std::tanh( 0.25f );
        return *this;
    }

    /// @return the samples, brought to a peak, the end faded out
    std::vector<float> done( float peak, float fade = 0.01f )
    {
        float top = 1e-6f;
        for ( float v : m_out ) top = std::max( top, std::fabs( v ) );
        const size_t n = m_out.size(), k = std::min( n, size_t( fade * Rate ) );
        for ( size_t i = 0; i < n; i++ )
        {
            m_out[i] *= peak / top;
            if ( i + k > n ) m_out[i] *= float( n - i ) / float( k );
        }
        return std::move( m_out );
    }

private:
    std::vector<float> m_out;
    unsigned           m_seed;
};

Sound soundOf( const std::vector<float> &samples )
{
    std::vector<short> pcm( samples.size() );
    for ( size_t i = 0; i < pcm.size(); i++ ) pcm[i] = short( std::min( std::max( samples[i], -1.0f ), 1.0f ) * 32000.0f );
    Wave w;
    w.frameCount = unsigned( pcm.size() );
    w.sampleRate = Rate;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = pcm.data();
    return LoadSoundFromWave( w );
}

float midi( float note )
{
    return 440.0f * std::pow( 2.0f, ( note - 69.0f ) / 12.0f );
}

/// A small tune of plucked, bell-like notes.
std::vector<float> tune( const std::vector<std::pair<float, float>> &notes, float seconds, float decay, float harmonics, float peak )
{
    Maker m( seconds );
    for ( const auto &n : notes )
    {
        const float f = midi( n.second );
        m.tone( n.first, f, f, 1.0f, decay, 0.6f, harmonics );
        m.tone( n.first, f * 2.005f, f * 2.005f, 1.0f, 0.45f * decay, 0.2f, 0.0f );
        m.tone( n.first, f * 0.5f, f * 0.5f, 1.0f, decay, 0.25f, harmonics );
    }
    return m.done( peak, 0.15f );
}

} // namespace

void Audio::add( SoundE which, const std::vector<float> &samples, int voices, float gap )
{
    VoiceS &v = m_voices[int( which )];
    if ( !m_offline )
    {
        v.m_all.push_back( soundOf( samples ) );
        for ( int i = 1; i < voices; i++ ) v.m_all.push_back( LoadSoundAlias( v.m_all[0] ) );
    }
    v.m_gap = gap;
    if ( m_raw.size() <= size_t( which ) ) m_raw.resize( size_t( which ) + 1 );
    m_raw[size_t( which )] = samples;
}

void Audio::init( const std::string &musicDir )
{
    m_dir = musicDir;
    if ( !m_offline && !IsAudioDeviceReady() ) return;
    m_ready = true;
    add( SoundE::SHOT, Maker( 0.11f, 1 ).hiss( 0, 700, 5200, 0.0005f, 0.016f, 1.0f ).tone( 0, 620, 150, 0.014f, 0.022f, 0.5f ).done( 0.5f ), 10, 0.032f );
    add( SoundE::MINIGUN, Maker( 0.13f, 2 ).hiss( 0, 400, 4200, 0.0005f, 0.022f, 1.0f ).tone( 0, 420, 90, 0.016f, 0.03f, 0.8f ).done( 0.55f ), 10, 0.036f );
    add( SoundE::CANNON, Maker( 0.4f, 3 ).hiss( 0, 120, 2400, 0.001f, 0.06f, 1.0f ).tone( 0, 300, 70, 0.03f, 0.08f, 0.9f, 0.4f ).hiss( 0, 500, 3200, 0.001f, 0.035f, 1.6f ).drive( 2.2f ).done( 0.7f ), 8, 0.05f );
    add( SoundE::POP, Maker( 0.12f, 4 ).tone( 0, 760, 230, 0.02f, 0.028f, 1.0f, 0.15f ).hiss( 0, 900, 4000, 0.001f, 0.012f, 0.5f ).done( 0.45f ), 14, 0.022f );
    add( SoundE::BRUTE, Maker( 0.5f, 5 ).tone( 0, 230, 60, 0.07f, 0.12f, 1.0f, 0.5f ).hiss( 0, 200, 1600, 0.002f, 0.09f, 0.8f ).done( 0.7f ), 4, 0.05f );
    add( SoundE::DING, Maker( 0.5f, 6 ).tone( 0, 880, 880, 1, 0.12f, 0.8f ).tone( 0, 1760, 1760, 1, 0.07f, 0.35f ).tone( 0, 2637, 2637, 1, 0.04f, 0.2f ).done( 0.5f, 0.1f ), 8, 0.05f );
    add( SoundE::BIG_GATE, tune( { { 0.0f, 72 }, { 0.05f, 76 }, { 0.1f, 79 }, { 0.15f, 84 } }, 0.8f, 0.18f, 0.25f, 0.6f ), 6, 0.09f );
    add( SoundE::BAD_GATE, Maker( 0.45f, 7 ).tone( 0, 330, 110, 0.12f, 0.16f, 1.0f, 0.9f ).hiss( 0, 200, 1200, 0.002f, 0.08f, 0.4f ).done( 0.6f ), 3, 0.1f );
    add( SoundE::RAPID, tune( { { 0.0f, 64 }, { 0.06f, 69 }, { 0.12f, 74 }, { 0.18f, 79 }, { 0.24f, 86 } }, 0.9f, 0.13f, 0.6f, 0.6f ), 2, 0.2f );
    add( SoundE::CLANK, Maker( 0.22f, 8 ).tone( 0, 1130, 1130, 1, 0.03f, 0.6f ).tone( 0, 1790, 1790, 1, 0.022f, 0.5f ).tone( 0, 2870, 2870, 1, 0.016f, 0.4f ).hiss( 0, 1500, 7000, 0.0005f, 0.01f, 0.6f ).done( 0.36f ), 8, 0.04f );
    add( SoundE::BREAK, Maker( 1.4f, 9 ).hiss( 0, 90, 2600, 0.002f, 0.24f, 1.2f ).tone( 0, 200, 55, 0.09f, 0.22f, 0.8f, 0.4f ).hiss( 0, 400, 3000, 0.001f, 0.16f, 2.0f ).drive( 1.8f ).tone( 0.02f, 740, 720, 1, 0.22f, 0.25f, 0.4f )
        .tone( 0.05f, 1190, 1170, 1, 0.16f, 0.2f, 0.3f ).hiss( 0.12f, 1500, 6000, 0.02f, 0.2f, 0.4f ).done( 0.9f, 0.3f ), 2, 0.2f );
    add( SoundE::BOOM, Maker( 1.1f, 10 ).hiss( 0, 40, 900, 0.002f, 0.2f, 1.6f ).tone( 0, 170, 48, 0.08f, 0.2f, 1.0f, 0.4f ).hiss( 0, 300, 2400, 0.001f, 0.12f, 2.4f ).drive( 2.4f ).done( 0.85f, 0.3f ), 6, 0.045f );
    {
        Maker m( 0.75f, 11 );
        m.add( []( float t ) { return std::sin( Tau * ( 1900.0f * t - 800.0f * t * t ) ) * std::min( 1.0f, t * 9.0f ) * ( 1.0f - t / 0.75f ); } );
        add( SoundE::WHISTLE, m.done( 0.2f, 0.05f ), 2, 0.3f );
    }
    add( SoundE::READY, tune( { { 0.0f, 79 }, { 0.09f, 86 } }, 0.7f, 0.16f, 0.2f, 0.5f ), 2, 0.3f );
    add( SoundE::THUD, Maker( 0.2f, 12 ).tone( 0, 300, 95, 0.03f, 0.045f, 1.0f, 0.4f ).hiss( 0, 150, 1000, 0.001f, 0.03f, 0.7f ).done( 0.5f ), 6, 0.045f );
    add( SoundE::STOMP, Maker( 0.9f, 13 ).tone( 0, 130, 44, 0.08f, 0.2f, 1.3f, 0.4f ).hiss( 0, 200, 1500, 0.001f, 0.1f, 2.0f ).drive( 2.6f ).done( 0.95f, 0.2f ), 2, 0.2f );
    add( SoundE::DOOR, Maker( 0.8f, 14 ).hiss( 0, 100, 900, 0.05f, 0.25f, 0.9f ).tone( 0.3f, 210, 70, 0.05f, 0.12f, 1.0f, 0.8f ).tone( 0.3f, 640, 640, 1, 0.09f, 0.3f, 0.4f ).done( 0.55f, 0.2f ), 2, 0.2f );
    {
        // A war horn: a few detuned saws through a slow swell.
        Maker m( 2.2f, 15 );
        m.add( []( float t )
        {
            const float env = std::min( 1.0f, t * 5.0f ) * std::min( 1.0f, ( 2.2f - t ) * 1.6f ), f = 98.0f * ( 1.0f - 0.04f * std::exp( -t * 7.0f ) );
            float       v = 0.0f;
            for ( int h = 1; h < 14; h++ ) v += std::sin( Tau * f * float( h ) * t * ( 1.0f + 0.0006f * float( h % 3 ) ) ) / float( h ) * std::exp( -float( h ) * ( 0.42f - 0.2f * env ) );
            return v * env;
        } );
        add( SoundE::HORN, m.done( 0.55f, 0.2f ), 1, 1.0f );
    }
    add( SoundE::WIN, tune( { { 0.0f, 67 }, { 0.13f, 72 }, { 0.26f, 76 }, { 0.39f, 79 }, { 0.65f, 76 }, { 0.78f, 84 }, { 0.78f, 79 }, { 0.78f, 72 } }, 2.8f, 0.5f, 0.45f, 0.75f ), 1, 1.0f );
    add( SoundE::LOSE, tune( { { 0.0f, 67 }, { 0.24f, 63 }, { 0.48f, 60 }, { 0.8f, 55 }, { 0.8f, 48 } }, 2.4f, 0.5f, 0.5f, 0.65f ), 1, 1.0f );
    add( SoundE::MOVE, Maker( 0.06f, 16 ).tone( 0, 700, 620, 0.02f, 0.014f, 1.0f ).done( 0.22f ), 3, 0.03f );
    add( SoundE::OK, tune( { { 0.0f, 76 }, { 0.05f, 83 } }, 0.35f, 0.07f, 0.2f, 0.35f ), 2, 0.05f );
    add( SoundE::BACK, tune( { { 0.0f, 76 }, { 0.05f, 69 } }, 0.35f, 0.07f, 0.2f, 0.3f ), 2, 0.05f );
    add( SoundE::STAR, tune( { { 0.0f, 84 }, { 0.04f, 91 }, { 0.08f, 96 } }, 0.9f, 0.2f, 0.2f, 0.5f ), 3, 0.1f );
    add( SoundE::PROMOTE, tune( { { 0.0f, 74 }, { 0.06f, 81 } }, 0.5f, 0.09f, 0.4f, 0.4f ), 3, 0.12f );
    {
        // A heavy stone through the air: noise whose colour rises and falls.
        Maker m( 0.9f, 21 );
        m.hiss( 0, 150, 700, 0.25f, 0.3f, 1.0f ).hiss( 0.1f, 500, 1500, 0.2f, 0.2f, 0.6f );
        add( SoundE::THROW, m.done( 0.45f, 0.2f ), 2, 0.2f );
    }
    add( SoundE::CRACK, Maker( 0.35f, 22 ).hiss( 0, 500, 4500, 0.0005f, 0.03f, 1.4f ).tone( 0, 480, 160, 0.03f, 0.05f, 0.7f, 0.5f ).hiss( 0.03f, 900, 3500, 0.001f, 0.04f, 0.8f ).tone( 0.01f, 1460, 1460, 1, 0.05f, 0.25f ).done( 0.5f, 0.05f ), 5, 0.05f );
    add( SoundE::SNIPE, Maker( 0.7f, 23 ).hiss( 0, 900, 7000, 0.0004f, 0.018f, 1.6f ).tone( 0, 900, 120, 0.02f, 0.05f, 0.9f, 0.5f ).drive( 1.8f ).hiss( 0.03f, 300, 1800, 0.004f, 0.16f, 0.35f ).done( 0.6f, 0.2f ), 4, 0.08f );
    add( SoundE::FLAME, Maker( 0.42f, 24 ).hiss( 0, 160, 1100, 0.08f, 0.16f, 1.0f ).hiss( 0, 900, 2600, 0.06f, 0.12f, 0.3f ).done( 0.32f, 0.14f ), 5, 0.13f );
    // The giants: earth being dug up, frost creeping over iron, ice that breaks, a strip that catches fire.
    add( SoundE::DIG, Maker( 1.1f, 31 ).hiss( 0, 90, 700, 0.06f, 0.4f, 1.6f ).hiss( 0.1f, 400, 1800, 0.1f, 0.25f, 0.5f ).tone( 0, 62, 38, 0.3f, 0.45f, 0.8f, 0.3f ).drive( 1.6f ).done( 0.8f, 0.3f ), 2, 0.3f );
    add( SoundE::FREEZE, Maker( 1.0f, 32 ).hiss( 0, 2500, 9000, 0.12f, 0.3f, 0.7f ).tone( 0.0f, 1900, 2900, 0.2f, 0.3f, 0.16f ).tone( 0.08f, 2530, 3700, 0.2f, 0.25f, 0.13f ).tone( 0.2f, 3170, 4100, 0.15f, 0.3f, 0.1f ).done( 0.5f, 0.3f ), 2, 0.3f );
    add( SoundE::THAW, Maker( 0.6f, 33 ).hiss( 0, 1800, 9000, 0.001f, 0.05f, 1.2f ).tone( 0, 2100, 1900, 0.4f, 0.09f, 0.4f ).tone( 0.05f, 2800, 2650, 0.4f, 0.08f, 0.32f ).tone( 0.11f, 3500, 3350, 0.4f, 0.09f, 0.25f ).done( 0.5f, 0.1f ), 4, 0.06f );
    add( SoundE::BLAZE, Maker( 1.6f, 34 ).hiss( 0, 120, 900, 0.08f, 0.6f, 1.4f ).hiss( 0.02f, 700, 2600, 0.05f, 0.35f, 0.6f ).tone( 0, 90, 46, 0.1f, 0.3f, 0.7f, 0.3f ).drive( 1.5f ).done( 0.8f, 0.5f ), 2, 0.3f );
    add( SoundE::HEAL, tune( { { 0.0f, 79 }, { 0.07f, 83 }, { 0.14f, 86 } }, 0.8f, 0.2f, 0.05f, 0.35f ), 2, 0.5f );
    add( SoundE::WAVE, tune( { { 0.0f, 67 }, { 0.1f, 74 }, { 0.2f, 79 }, { 0.2f, 71 } }, 1.4f, 0.32f, 0.4f, 0.6f ), 1, 0.5f );
    add( SoundE::CARD, tune( { { 0.0f, 72 }, { 0.05f, 79 }, { 0.1f, 88 } }, 0.8f, 0.2f, 0.15f, 0.45f ), 2, 0.1f );
    add( SoundE::ALARM, tune( { { 0.0f, 70 }, { 0.14f, 76 }, { 0.28f, 70 }, { 0.42f, 76 } }, 0.8f, 0.09f, 0.8f, 0.4f ), 1, 2.0f );

    // The crowd's march: many feet, a murmur below; the end flows into the beginning.
    {
        const float  length = 4.0f, over = 0.5f;
        Maker        m( length + over, 17 );
        m.hiss( 0, 60, 420, 0.01f, 1000.0f, 0.5f );
        for ( int step = 0; step < 18; step++ )
        {
            for ( int k = 0; k < 7; k++ )
            {
                const float at = 0.25f * float( step ) + 0.012f * float( k ) + 0.017f * float( ( step * 7 + k * 5 ) % 6 );
                m.hiss( at, 90, 900 + 90.0f * float( k ), 0.002f, 0.035f, 0.55f );
            }
            m.tone( 0.25f * float( step ), 120, 60, 0.03f, 0.05f, 0.18f );
        }
        std::vector<float> raw = m.done( 0.6f, 0.0001f );
        const size_t       n = size_t( length * Rate ), k = size_t( over * Rate );
        std::vector<float> loop( raw.begin(), raw.begin() + ptrdiff_t( n ) );
        for ( size_t i = 0; i < k; i++ )
        {
            const float w = float( i ) / float( k );
            loop[i] = loop[i] * std::sqrt( w ) + raw[n + i] * std::sqrt( 1.0f - w );
        }
        if ( !m_offline ) m_march = soundOf( loop );
        m_raw.push_back( loop );
    }
}

const char *Audio::playing() const
{
    static const char *const Names[] = { "menu", "battle_a", "battle_b", "boss" };
    if ( !m_music.stream.buffer || !IsMusicStreamPlaying( m_music ) || GetMusicTimePlayed( m_music ) <= 0.0f ) return "none";
    return m_playing == MoodE::MENU ? Names[0] : m_playing == MoodE::BATTLE_A ? Names[1] : m_playing == MoodE::BATTLE_B ? Names[2] : m_playing == MoodE::BOSS ? Names[3] : "none";
}

void Audio::shutdown()
{
    if ( !m_ready ) return;
    if ( m_playing != MoodE::SILENT && m_music.stream.buffer ) UnloadMusicStream( m_music );
    for ( VoiceS &v : m_voices )
    {
        for ( size_t i = v.m_all.size(); i-- > 1; ) UnloadSoundAlias( v.m_all[i] );
        if ( !v.m_all.empty() ) UnloadSound( v.m_all[0] );
        v.m_all.clear();
    }
    if ( !m_offline ) UnloadSound( m_march );
    m_ready = false;
}

void Audio::volumes( int music, int sound )
{
    // Steps that sound even: the square of the setting.
    m_musicVolume = float( music * music ) / 100.0f;
    m_soundVolume = float( sound * sound ) / 100.0f;
}

void Audio::play( SoundE which, float volume, float pitch, float x )
{
    if ( !m_ready || m_soundVolume <= 0.0f ) return;
    VoiceS &v = m_voices[int( which )];
    if ( ( v.m_all.empty() && !m_offline ) || v.m_wait > 0.0f ) return;
    v.m_wait = v.m_gap;
    if ( m_offline )
    {
        const float right = 0.5f + 0.028f * std::min( std::max( x, -10.0f ), 10.0f ), level = 1.3f * volume * m_soundVolume;
        m_takes.push_back( { size_t( which ), 0.0, pitch, level * std::sqrt( 1.0f - right ), level * std::sqrt( right ) } );
        return;
    }
    Sound &s = v.m_all[v.m_next];
    v.m_next = ( v.m_next + 1 ) % v.m_all.size();
    SetSoundVolume( s, volume * m_soundVolume );
    SetSoundPitch( s, pitch );
    SetSoundPan( s, 0.5f - 0.028f * std::min( std::max( x, -10.0f ), 10.0f ) );
    PlaySound( s );
}

void Audio::take( const World &world )
{
    if ( !m_ready ) return;
    int  shots[Ranks] = {}, pops = 0;
    auto wobble = []( int i ) { return 0.9f + 0.2f * float( ( i * 37 ) % 11 ) / 10.0f; };
    static int count = 0;
    for ( const EventS &e : const_cast<World &>( world ).events() )
    {
        count++;
        const float far = 1.0f / ( 1.0f + 0.02f * std::max( 0.0f, e.m_s ) );
        switch ( e.m_type )
        {
        case EventE::SHOT:
            if ( shots[e.m_value]++ < 2 )
            {
                play( e.m_value == 0 ? SoundE::SHOT : e.m_value == 1 ? SoundE::MINIGUN : SoundE::CANNON, e.m_value < 2 ? 0.34f : 0.4f, wobble( count ) * ( e.m_value == 3 ? 0.72f : 1.0f ), e.m_x );
            }
            break;
        case EventE::KILL:
            if ( EnemyE( e.m_value / 8 ) == EnemyE::BRUTE ) play( SoundE::BRUTE, 0.8f * far, wobble( count ), e.m_x );
            else if ( pops++ < 3 ) play( SoundE::POP, 0.5f * far, wobble( count * 3 ) * ( 1.12f - 0.1f * float( e.m_value % 8 ) ), e.m_x );
            break;
        case EventE::LOSS: play( SoundE::THUD, 0.7f, wobble( count ), e.m_x ); break;
        case EventE::GATE:
            if ( e.m_value < 0 ) play( SoundE::BAD_GATE, 0.9f, 1.0f, e.m_x );
            else if ( e.m_kind == GateE::RAPID ) play( SoundE::RAPID, 0.9f );
            else if ( e.m_kind >= GateE::SNIPER ) play( SoundE::PROMOTE, 0.9f, 0.8f, e.m_x );
            else
            {
                // One gate after the other climbs a pentatonic scale.
                static const int Scale[10] = { 0, 2, 4, 7, 9, 12, 14, 16, 19, 21 };
                m_streak = m_streakTime > 0.0f ? m_streak + 1 : 0;
                m_streakTime = 1.1f;
                const float pitch = std::pow( 2.0f, float( Scale[std::min( m_streak, 9 )] ) / 12.0f );
                const bool  big = e.m_x > 0.0f || e.m_kind == GateE::TIMES || e.m_kind == GateE::PERCENT;
                play( big ? SoundE::BIG_GATE : SoundE::DING, 0.75f, big ? std::min( pitch, 2.0f ) : 0.8f * pitch, e.m_x );
            }
            break;
        case EventE::PROMOTE: play( SoundE::PROMOTE, 0.5f, 0.9f + 0.12f * float( e.m_value ), e.m_x ); break;
        case EventE::BARRIER_HIT: play( SoundE::CLANK, 0.5f, wobble( count ), e.m_x ); break;
        case EventE::BARRIER_BREAK: play( SoundE::BREAK, 1.0f, 1.0f, e.m_x ); break;
        case EventE::DOOR: play( SoundE::DOOR, 0.6f, 1.0f, e.m_x ); break;
        case EventE::EXPLOSION: play( SoundE::BOOM, ( e.m_radius > 2.0f ? 0.95f : 0.42f ) * far, ( e.m_radius > 2.0f ? 0.9f : 1.35f ) * wobble( count ), e.m_x ); break;
        case EventE::STRIKE: play( SoundE::WHISTLE, 0.8f ); break;
        case EventE::STRIKE_READY: play( SoundE::READY, 0.7f ); break;
        case EventE::BOSS_HIT: play( SoundE::CLANK, 0.35f, 0.6f * wobble( count ), e.m_x ); break;
        case EventE::BOSS_STOMP: play( SoundE::STOMP, 1.0f, 1.0f, e.m_x ); break;
        case EventE::BOSS_DEAD: play( SoundE::BREAK, 1.0f, 0.7f, e.m_x ); break;
        case EventE::BOSS_THROW: play( SoundE::THROW, 0.9f, 1.0f, e.m_x ); break;
        case EventE::ROCK:
            play( SoundE::STOMP, 0.9f, e.m_value == int( GiantE::ICE ) ? 1.45f : 1.25f, e.m_x );
            if ( e.m_value == int( GiantE::ICE ) ) play( SoundE::THAW, 0.7f, 0.8f, e.m_x );
            break;
        case EventE::BOSS_DIVE: play( SoundE::DIG, 0.95f, 0.9f, e.m_x ); break;
        case EventE::BOSS_RISE: play( SoundE::DIG, 1.0f, 1.15f, e.m_x ); break;
        case EventE::FREEZE: play( SoundE::FREEZE, 0.9f, 1.0f, e.m_x ); break;
        case EventE::THAW: play( SoundE::THAW, 0.85f, wobble( count ), e.m_x ); break;
        case EventE::ICED: play( SoundE::BAD_GATE, 0.6f, 1.3f, e.m_x ); break;
        case EventE::FIRE: play( SoundE::BLAZE, 1.0f, 1.0f, e.m_x ); break;
        case EventE::SHIELD_HIT: play( SoundE::CLANK, 0.32f * far, 1.35f * wobble( count ), e.m_x ); break;
        case EventE::SHIELD_BREAK: play( SoundE::CRACK, 0.6f * far, wobble( count ), e.m_x ); break;
        case EventE::BARREL: play( SoundE::BREAK, 0.7f * far, 1.3f * wobble( count ), e.m_x ); break;
        case EventE::SNIPE: play( SoundE::SNIPE, 0.6f, wobble( count ), e.m_x ); break;
        case EventE::FLAME: play( SoundE::FLAME, 0.5f, wobble( count ), e.m_x ); break;
        case EventE::HEAL: play( SoundE::HEAL, 0.45f, 1.0f, e.m_x ); break;
        case EventE::WAVE: play( SoundE::WAVE, 0.8f ); break;
        case EventE::RETURN: play( SoundE::PROMOTE, 0.9f, 0.6f, e.m_x ); break;
        case EventE::WIN: play( SoundE::WIN, 0.9f ); break;
        case EventE::LOSE: play( SoundE::LOSE, 0.9f ); break;
        default: break;
        }
    }
}

void Audio::warn( const World &world )
{
    // Runners on their way down a channel: once per group.
    const bool near = world.state() == StateE::RUNNING && world.flank() < 48.0f;
    if ( near && !m_warned ) play( SoundE::ALARM, 0.7f );
    m_warned = near;
}

void Audio::update( float dt, float crowd )
{
    if ( !m_ready ) return;
    for ( VoiceS &v : m_voices ) v.m_wait -= dt;
    m_streakTime -= dt;
    m_marchLevel += ( crowd - m_marchLevel ) * std::min( 1.0f, 3.0f * dt );
    if ( m_offline ) return;
    if ( m_marchLevel > 0.01f && !IsSoundPlaying( m_march ) ) PlaySound( m_march );
    SetSoundVolume( m_march, 0.6f * m_marchLevel * m_soundVolume );

    // The music fades out, changes, fades in.
    if ( m_wanted != m_playing )
    {
        m_fade -= dt * 1.4f;
        if ( m_fade <= 0.0f )
        {
            if ( m_music.stream.buffer ) UnloadMusicStream( m_music );
            m_music = Music{};
            m_playing = m_wanted;
            static const char *const Files[] = { "", "menu", "battle_a", "battle_b", "boss" };
            const std::string        file = m_dir + "/" + Files[int( m_playing )] + ".ogg";
            if ( m_playing != MoodE::SILENT && dataExists( file ) )
            {
                m_music = LoadMusicStream( file.c_str() );
                m_music.looping = true;
                PlayMusicStream( m_music );
            }
            m_fade = 0.0f;
        }
    }
    else m_fade = std::min( 1.0f, m_fade + dt * 0.8f );
    if ( m_music.stream.buffer )
    {
        SetMusicVolume( m_music, std::max( 0.0f, m_fade ) * m_musicVolume * 0.8f );
        UpdateMusicStream( m_music );
    }
}

void Audio::initOffline()
{
    m_offline = true;
    init( "" );
}

void Audio::pull( float *out, unsigned frames )
{
    if ( !m_offline ) return;
    for ( TakeS &t : m_takes )
    {
        const std::vector<float> &raw = m_raw[t.m_raw];
        for ( unsigned i = 0; i < frames && t.m_at + 1.0 < double( raw.size() ); i++, t.m_at += t.m_step )
        {
            const size_t k = size_t( t.m_at );
            const float  w = float( t.m_at - double( k ) ), v = raw[k] + ( raw[k + 1] - raw[k] ) * w;
            out[2 * i] += v * t.m_left;
            out[2 * i + 1] += v * t.m_right;
        }
    }
    std::erase_if( m_takes, [this]( const TakeS &t ) { return t.m_at + 1.0 >= double( m_raw[t.m_raw].size() ); } );
    // The crowd's march, a loop.
    const std::vector<float> &loop = m_raw.back();
    const float               level = m_marchLevel > 0.01f ? 0.42f * m_marchLevel * m_soundVolume : 0.0f;
    for ( unsigned i = 0; i < frames; i++, m_marchAt += 1.0 )
    {
        if ( m_marchAt >= double( loop.size() ) ) m_marchAt = 0.0;
        const float v = loop[size_t( m_marchAt )] * level;
        out[2 * i] += v;
        out[2 * i + 1] += v;
    }
}

void Audio::write( const std::string &dir )
{
    static const char *const Names[] = { "shot", "minigun", "cannon", "pop", "brute", "ding", "big_gate", "bad_gate", "rapid", "clank", "break", "boom", "whistle", "ready",
                                         "thud", "stomp", "door", "horn", "win", "lose", "move", "ok", "back", "star", "promote", "throw", "crack", "snipe", "flame", "heal", "wave", "card", "alarm", "dig", "freeze", "thaw", "blaze" };
    for ( size_t i = 0; i < m_raw.size() && i < sizeof( Names ) / sizeof( Names[0] ); i++ )
    {
        std::vector<short> pcm;
        for ( float v : m_raw[i] ) pcm.push_back( short( std::min( std::max( v, -1.0f ), 1.0f ) * 32000.0f ) );
        const Wave w{ unsigned( pcm.size() ), Rate, 16, 1, pcm.data() };
        ExportWave( w, ( dir + "/" + Names[i] + ".wav" ).c_str() );
    }
}

} // namespace adinfantry
