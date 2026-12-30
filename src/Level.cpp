/**
 * @file Level.cpp
 * @brief The campaign's twenty levels and the endless mode's supplies.
 *
 * How the numbers hang together: a column in close order (0.46 m) brings about 53 heads per metre, at 2.3 m/s about 120
 * heads a second. One soldier fires five times a second, so some 25 soldiers hold red caps, 100 the orange ones, 400 the
 * black ones and 1600 the gold ones. A level is written as a shape (how the column's hit points and the gates grow); its
 * limits (`Headcount --sim --tune`) say how far the hit points can be raised, graded() picks the grades below them, the
 * pars come from `--sim --par`.
 *
 * @author Rene Weller
 */
#include "Level.h"

#include <algorithm>
#include <cmath>

namespace headcount
{

namespace
{

/// A round figure near v: reads better on a gate.
int roundFigure( float v )
{
    const int n = std::max( 1, int( std::lround( v ) ) );
    if ( n >= 85 && n <= 125 ) return 99;
    if ( n >= 580 && n <= 740 ) return 666;
    if ( n < 20 ) return n;
    const int step = n < 100 ? 5 : n < 1000 ? 25 : n < 10000 ? 250 : 2500;
    return ( n + step / 2 ) / step * step;
}

/// The campaign's levels are written with these few calls.
struct WriterS
{
    LevelS m_level;

    /// The left channel: which gates, a + gate's value, its gain per ten gates.
    WriterS &left( const char *pattern, int value, float ramp = 0.0f )
    {
        m_level.m_left = pattern;
        m_level.m_leftValue = value;
        m_level.m_leftRamp = ramp;
        return *this;
    }

    /// The right channel: n barriers, their hit points and the gates' value grow by a factor from one to the next.
    WriterS &right( int n, float hp, float hpGrowth, int gates, float value, float valueGrowth )
    {
        for ( int i = 0; i < n; i++ )
        {
            BarrierS b;
            b.m_hp = roundFigure( hp * std::pow( hpGrowth, float( i ) ) );
            b.m_gates = gates + i / 2;
            b.m_value = roundFigure( value * std::pow( valueGrowth, float( i ) ) );
            m_level.m_right.push_back( b );
        }
        return *this;
    }

    /// The column: heads in n segments, each fuller than the one before; hit points from hp0 to hp1.
    WriterS &column( int heads, int n, float hp0, float hp1, float spacing = 0.46f, int brutes = 0 )
    {
        float sum = 0.0f;
        for ( int i = 0; i < n; i++ ) sum += 1.0f + 0.35f * float( i );
        for ( int i = 0; i < n; i++ )
        {
            const float t = n > 1 ? float( i ) / float( n - 1 ) : 0.0f;
            SegmentS    s;
            s.m_count = int( float( heads ) * ( 1.0f + 0.35f * float( i ) ) / sum );
            s.m_hp = hp0 * std::pow( hp1 / hp0, t );
            s.m_spacing = i == 0 ? spacing + 0.14f : spacing;   // the vanguard is looser
            s.m_gap = i == 0 ? 0.0f : 2.5f;
            s.m_brutes = i == 0 ? 0 : brutes * ( i + 1 ) / n;
            m_level.m_column.push_back( s );
        }
        return *this;
    }

    /// A giant in the k-th segment.
    WriterS &boss( int k, int hp )
    {
        m_level.m_column[size_t( k )].m_boss = hp;
        return *this;
    }

    WriterS &doors()
    {
        m_level.m_doors = true;
        return *this;
    }

    /// What was measured: the limits of a beginner and of a practised player, the pars of the three grades.
    void tuned( float casual, float good, int easy, int normal, int hard )
    {
        m_level.m_casualLimit = casual;
        m_level.m_goodLimit = good;
        m_level.m_pars[0] = easy;
        m_level.m_pars[1] = normal;
        m_level.m_pars[2] = hard;
        m_all->push_back( m_level );
    }

    std::vector<LevelS> *m_all = nullptr;
};

std::vector<LevelS> build()
{
    std::vector<LevelS> all;
    auto level = [&all]( const char *de, const char *en, ThemeE theme, int start, float speed )
    {
        WriterS w;
        w.m_level.m_de = de;
        w.m_level.m_en = en;
        w.m_level.m_theme = theme;
        w.m_level.m_start = start;
        w.m_level.m_speed = speed;
        w.m_level.m_number = int( all.size() ) + 1;
        w.m_all = &all;
        return w;
    };

    // ---- The canyon: every rule once.
    level( "Die Schlucht", "The Canyon", ThemeE::CANYON, 3, 2.1f ).left( "+", 1 ).right( 4, 60, 2.6f, 4, 4, 1.6f )
        .column( 4000, 4, 1.0f, 3.0f, 0.5f ).tuned( 5.37f, 5.37f, 225, 200, 200 );
    level( "Rote Flut", "Red Flood", ThemeE::CANYON, 3, 2.2f ).left( "+", 1 ).right( 5, 80, 2.7f, 4, 5, 1.7f )
        .column( 7000, 5, 1.0f, 5.0f ).tuned( 3.87f, 5.67f, 425, 425, 450 );
    level( "Dicke Brocken", "Big Lads", ThemeE::CANYON, 4, 2.2f ).left( "+", 1 ).right( 5, 100, 2.8f, 5, 5, 1.7f )
        .column( 8000, 5, 1.0f, 5.0f, 0.46f, 16 ).tuned( 3.87f, 5.37f, 525, 525, 525 );
    level( "Stahltüren", "Steel Doors", ThemeE::CANYON, 5, 2.3f ).left( "+", 1 ).right( 5, 120, 2.8f, 5, 6, 1.7f ).doors()
        .column( 9000, 5, 1.0f, 6.0f, 0.46f, 10 ).tuned( 5.08f, 7.06f, 625, 625, 625 );
    level( "Der Riese", "The Giant", ThemeE::CANYON, 5, 2.3f ).left( "+", 1, 0.2f ).right( 5, 150, 2.8f, 5, 7, 1.7f )
        .column( 10000, 5, 1.0f, 6.0f, 0.46f, 10 ).boss( 4, 6000 ).tuned( 4.31f, 6.69f, 750, 750, 750 );
    // ---- The desert: gates that are not all good.
    level( "Heißer Sand", "Hot Sand", ThemeE::DESERT, 6, 2.3f ).left( "+", 1, 0.3f ).right( 5, 180, 2.9f, 5, 8, 1.75f )
        .column( 11000, 5, 1.2f, 8.0f, 0.46f, 14 ).tuned( 3.46f, 7.88f, 950, 950, 950 );
    level( "Minusgeschäft", "Bad Deals", ThemeE::DESERT, 6, 2.35f ).left( "++++-+++-++--", 2 ).right( 5, 200, 2.9f, 5, 9, 1.75f )
        .column( 12000, 5, 1.2f, 9.0f, 0.46f, 14 ).tuned( 2.94f, 4.81f, 1075, 1075, 1175 );
    level( "Dauerfeuer", "Rapid Fire", ThemeE::DESERT, 7, 2.4f ).left( "++++++++r+++++++", 2 ).right( 5, 220, 3.0f, 5, 10, 1.8f )
        .column( 14000, 6, 1.4f, 11.0f, 0.46f, 20 ).tuned( 3.28f, 4.31f, 1225, 1250, 1250 );
    level( "Wüstensturm", "Desert Storm", ThemeE::DESERT, 8, 2.9f ).left( "+", 2, 0.2f ).right( 6, 250, 2.8f, 5, 11, 1.7f )
        .column( 17000, 6, 1.2f, 11.0f, 0.48f, 20 ).tuned( 2.23f, 3.46f, 2100, 2100, 2200 );
    level( "Zwei Riesen", "Two Giants", ThemeE::DESERT, 8, 2.4f ).left( "+++++++++r", 2 ).right( 6, 280, 2.8f, 5, 12, 1.7f )
        .column( 16000, 6, 1.4f, 13.0f, 0.46f, 16 ).boss( 2, 6000 ).boss( 5, 30000 ).tuned( 5.37f, 5.67f, 2300, 2400, 2400 );
    // ---- The glacier: work for the gates.
    level( "Kalte Füße", "Cold Feet", ThemeE::GLACIER, 10, 2.4f ).left( "+", 2, 0.3f ).right( 6, 320, 2.8f, 6, 13, 1.7f )
        .column( 18000, 6, 1.8f, 16.0f, 0.46f, 20 ).tuned( 8.79f, 6.33f, 2800, 2800, 2800 );
    level( "Ladetore", "Charge Gates", ThemeE::GLACIER, 10, 2.4f ).left( "+++++...c...", 2, 0.2f ).right( 6, 350, 2.8f, 6, 14, 1.7f )
        .column( 19000, 6, 1.8f, 18.0f, 0.46f, 18 ).tuned( 9.29f, 7.46f, 3000, 3000, 3000 );
    level( "Eisbruch", "Ice Break", ThemeE::GLACIER, 12, 2.5f ).left( "+", 3, 0.2f ).right( 6, 400, 2.8f, 6, 15, 1.75f ).doors()
        .column( 20000, 6, 2.0f, 20.0f, 0.46f, 18 ).tuned( 4.56f, 5.99f, 3900, 3900, 3900 );
    level( "Lawine", "Avalanche", ThemeE::GLACIER, 14, 3.2f ).left( "++++++++++r+++", 3 ).right( 6, 450, 2.8f, 6, 17, 1.75f )
        .column( 25000, 6, 1.6f, 18.0f, 0.47f, 24 ).tuned( 2.49f, 3.66f, 4200, 4200, 4200 );
    level( "Der Eisriese", "The Ice Giant", ThemeE::GLACIER, 14, 2.5f ).left( "+++++++-++++r", 3, 0.2f ).right( 6, 500, 2.9f, 6, 18, 1.8f )
        .column( 23000, 6, 2.2f, 24.0f, 0.46f, 20 ).boss( 3, 30000 ).boss( 5, 120000 ).tuned( 3.46f, 3.66f, 5200, 5200, 3700 );
    // ---- The embers: everything at once.
    level( "Glut", "Embers", ThemeE::EMBER, 16, 2.5f ).left( "+", 4, 0.3f ).right( 6, 600, 2.9f, 6, 20, 1.8f )
        .column( 25000, 6, 2.6f, 28.0f, 0.45f, 24 ).tuned( 2.63f, 5.37f, 5500, 5400, 5500 );
    level( "Doppelt oder nichts", "Double or Nothing", ThemeE::EMBER, 16, 2.5f ).left( "+++-++-+++-+-++x-+++-++-+-+++", 4 ).right( 6, 650, 2.9f, 6, 22, 1.8f )
        .column( 27000, 6, 2.6f, 32.0f, 0.45f, 24 ).tuned( 1.79f, 6.69f, 6200, 6200, 6500 );
    level( "Dreißigtausend", "Thirty Thousand", ThemeE::EMBER, 18, 2.6f ).left( "+++++++r++++...c...", 4, 0.3f ).right( 6, 700, 3.0f, 6, 25, 1.85f ).doors()
        .column( 30000, 6, 2.6f, 36.0f, 0.44f, 20 ).tuned( 4.08f, 9.81f, 8000, 8000, 8200 );
    level( "Höllentempo", "Breakneck", ThemeE::EMBER, 20, 3.5f ).left( "+++++++++r", 5, 0.3f ).right( 6, 750, 3.0f, 7, 27, 1.85f )
        .column( 36000, 6, 2.0f, 34.0f, 0.46f, 24 ).tuned( 2.49f, 4.08f, 10500, 10500, 9700 );
    level( "Das letzte Tor", "The Last Gate", ThemeE::EMBER, 20, 2.6f ).left( "+++++r+++-++++...c...+++", 5, 0.4f ).right( 7, 800, 2.9f, 7, 30, 1.8f ).doors()
        .column( 40000, 7, 2.6f, 50.0f, 0.44f, 24 ).boss( 2, 20000 ).boss( 4, 120000 ).boss( 6, 600000 ).tuned( 2.23f, 2.23f, 18800, 18800, 15900 );
    return all;
}

} // namespace

const std::vector<LevelS> &campaign()
{
    static const std::vector<LevelS> all = build();
    return all;
}

LevelS graded( const LevelS &level, GradeE grade )
{
    LevelS l = level;
    l.m_grade = grade;
    l.m_par = level.m_pars[size_t( grade )];
    if ( level.m_endless )
    {
        l.m_hard = grade == GradeE::EASY ? 0.7f : grade == GradeE::NORMAL ? 1.0f : 1.5f;
        return l;
    }
    // Easy leaves a beginner a lot of room, normal some; hard asks nearly everything of a practised player.
    const float casual = std::min( level.m_casualLimit, 0.92f * level.m_goodLimit );
    const float easy = 0.45f * casual, normal = 0.75f * casual;
    if ( grade == GradeE::EASY ) l.m_hard = easy;
    if ( grade == GradeE::NORMAL ) l.m_hard = normal;
    if ( grade == GradeE::HARD ) l.m_hard = 0.88f * level.m_goodLimit;
    return l;
}

SegmentS endlessSegment( int n )
{
    // Hit points grow by a steady factor from segment to segment.
    SegmentS s;
    s.m_count = std::min( 900 + 160 * n, 6000 );
    s.m_hp = std::min( std::pow( 1.22f, float( n ) ), 64.0f );
    s.m_spacing = std::max( 0.44f, 0.68f - 0.04f * float( n ) );
    s.m_gap = n == 0 ? 0.0f : 2.5f;
    s.m_brutes = n < 2 ? 0 : std::min( 3 + n, 40 );
    s.m_boss = n % 5 == 4 ? int( 5000.0f * std::pow( 2.4f, float( n / 5 ) ) ) : 0;
    return s;
}

BarrierS endlessBarrier( int n )
{
    BarrierS b;
    b.m_hp = roundFigure( std::min( 100.0f * std::pow( 2.7f, float( n ) ), 9.0e6f ) );
    b.m_gates = std::min( 5 + n / 2, 12 );
    b.m_value = roundFigure( std::min( 6.0f * std::pow( 1.6f, float( n ) ), 2500.0f ) );
    return b;
}

LevelS endlessLevel()
{
    LevelS l;
    l.m_de = "Endlos";
    l.m_en = "Endless";
    l.m_theme = ThemeE::CANYON;
    l.m_start = 3;
    l.m_speed = 2.35f;
    l.m_left = "++++++++++++r+++++++-+++";
    l.m_leftValue = 1;
    l.m_leftRamp = 0.25f;
    l.m_endless = true;
    return l;
}

int starsFor( const LevelS &level, int survivors )
{
    if ( survivors >= level.m_par ) return 3;
    return survivors * 2 >= level.m_par ? 2 : 1;
}

} // namespace headcount
