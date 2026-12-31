/**
 * @file Level.cpp
 * @brief The campaign's twenty levels and the endless mode's supplies.
 *
 * How the numbers hang together: a column in close order (0.46 m) brings about 53 heads per metre, at 2.3 m/s about 120
 * heads a second. One soldier fires five times a second, so some 25 soldiers hold red caps, 100 the orange ones, 400 the
 * black ones and 1600 the gold ones. A level is written as a shape (how the column's hit points and the gates grow); its
 * limits (`AdInfantry --tune`) say how far the hit points can be raised, graded() picks the grades below them. What the
 * second and the third star ask for comes from `--par`; tools/put_limits.py writes both in here.
 *
 * @author Rene Weller
 */
#include "Level.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace adinfantry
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

    /// What stands beside the last yellow gate behind every barrier, one letter each (see LevelS::m_left), . for nothing.
    WriterS &prizes( const char *letters )
    {
        for ( size_t i = 0; letters[i] && i < m_level.m_right.size(); i++ ) m_level.m_right[i].m_last = letters[i] == '.' ? char( 0 ) : letters[i];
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

    /// A giant in the k-th segment. @param[in] giant which one, -1 the world's own
    WriterS &boss( int k, int hp, int giant = -1 )
    {
        m_level.m_column[size_t( k )].m_boss = hp;
        m_level.m_column[size_t( k )].m_giant = giant;
        return *this;
    }

    /// Walls of shields before the last segments, 14 bearers each.
    WriterS &walls( int n )
    {
        const int all = int( m_level.m_column.size() );
        for ( int i = 0; i < n; i++ ) m_level.m_column[size_t( all - 1 - i % ( all - 1 ) )].m_shields += 14;
        return *this;
    }

    /// Runners and barrels, more of them in the later segments.
    WriterS &guests( int runnerGroups, int barrels )
    {
        const int all = int( m_level.m_column.size() );
        int       sum = 0;
        for ( int i = 1; i < all; i++ ) sum += i;
        for ( int i = 1; i < all; i++ )
        {
            // From one share to the next, so the whole number comes out exactly.
            const int a = i * ( i - 1 ) / 2, b = i * ( i + 1 ) / 2;
            m_level.m_column[size_t( i )].m_runners = 8 * ( runnerGroups * b / sum - runnerGroups * a / sum );
            m_level.m_column[size_t( i )].m_barrels = barrels * b / sum - barrels * a / sum;
        }
        return *this;
    }

    /// What the third star asks for; the numbers are measured.
    WriterS &task( TaskE type )
    {
        m_level.m_task.m_type = type;
        return *this;
    }

    WriterS &doors()
    {
        m_level.m_doors = true;
        return *this;
    }

    /// What was measured: the limits of a beginner and of a practised player, how much more two can take; the most losses for the second star and
    /// the third star's number in the three grades.
    void tuned( float casual, float good, float duo, int lossEasy, int lossNormal, int lossHard, int goalEasy, int goalNormal, int goalHard )
    {
        m_level.m_casualLimit = casual;
        m_level.m_goodLimit = good;
        m_level.m_duo = duo;
        const int losses[Grades] = { lossEasy, lossNormal, lossHard }, goals[Grades] = { goalEasy, goalNormal, goalHard };
        for ( int g = 0; g < Grades; g++ )
        {
            m_level.m_losses[g] = losses[g];
            m_level.m_task.m_value[g] = goals[g];
        }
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
        .column( 4000, 4, 1.0f, 3.0f, 0.5f ).task( TaskE::BARRIERS )
        .tuned( 5.08f, 5.37f, 1.66f, 6, 3, 3, 4, 4, 4 );
    level( "Rote Flut", "Red Flood", ThemeE::CANYON, 3, 2.2f ).left( "+", 1 ).right( 5, 80, 2.7f, 4, 5, 1.7f )
        .column( 7000, 5, 1.0f, 5.0f ).guests( 0, 14 ).task( TaskE::BARRELS )
        .tuned( 4.08f, 4.63f, 1.84f, 10, 6, 6, 550, 650, 600 );
    level( "Dicke Brocken", "Big Lads", ThemeE::CANYON, 4, 2.2f ).left( "+", 1 ).right( 5, 100, 2.8f, 5, 5, 1.7f )
        .column( 8000, 5, 1.0f, 5.0f, 0.46f, 16 ).guests( 0, 6 ).task( TaskE::SIZE )
        .tuned( 4.31f, 4.42f, 1.50f, 12, 6, 6, 550, 550, 550 );
    level( "Stahltüren", "Steel Doors", ThemeE::CANYON, 5, 2.3f ).left( "+", 1 ).right( 5, 120, 2.8f, 5, 6, 1.7f )
        .column( 9000, 5, 1.0f, 6.0f, 0.46f, 10 ).guests( 0, 10 ).doors().task( TaskE::NO_STRIKE )
        .tuned( 5.37f, 5.25f, 1.00f, 15, 8, 8, 0, 0, 0 );
    level( "Der Riese", "The Giant", ThemeE::CANYON, 5, 2.3f ).left( "+", 1, 0.2f ).right( 5, 150, 2.8f, 5, 7, 1.7f )
        .column( 10000, 5, 1.0f, 6.0f, 0.46f, 10 ).boss( 4, 6000 ).guests( 0, 8 ).task( TaskE::GIANT )
        .tuned( 4.08f, 5.72f, 1.11f, 18, 9, 9, 10, 15, 25 );
    // ---- The desert: quick ones, shields, and gates that are not all good.
    level( "Heißer Sand", "Hot Sand", ThemeE::DESERT, 6, 2.3f ).left( "+", 1, 0.3f ).right( 5, 180, 2.9f, 5, 8, 1.75f )
        .column( 11000, 5, 1.2f, 8.0f, 0.46f, 14 ).guests( 12, 0 ).task( TaskE::RUNNERS )
        .tuned( 3.66f, 6.09f, 1.22f, 50, 35, 19, 7, 4, 1 );
    level( "Minusgeschäft", "Bad Deals", ThemeE::DESERT, 6, 2.35f ).left( "+4-+3-+2-2+3(P%)+2-+3(%P)-2", 2 ).right( 5, 200, 2.9f, 5, 9, 1.75f )
        .column( 12000, 5, 1.2f, 9.0f, 0.46f, 14 ).guests( 8, 8 ).task( TaskE::SIZE )
        .tuned( 3.31f, 6.33f, 2.03f, 60, 30, 40, 2800, 2800, 3700 );
    level( "Dauerfeuer", "Rapid Fire", ThemeE::DESERT, 7, 2.4f ).left( "+8r+12(SF)+10r+14(FS)+10", 2 ).right( 5, 220, 3.0f, 5, 10, 1.8f )
        .column( 14000, 6, 1.4f, 11.0f, 0.46f, 20 ).guests( 9, 10 ).task( TaskE::TIME )
        .tuned( 3.87f, 5.17f, 2.76f, 30, 15, 16, 85, 95, 105 );
    level( "Wüstensturm", "Desert Storm", ThemeE::DESERT, 8, 2.9f ).left( "+16(SF)+22(P%)+14", 2, 0.2f ).right( 6, 250, 2.8f, 5, 11, 1.7f )
        .column( 17000, 6, 1.2f, 11.0f, 0.48f, 20 ).walls( 5 ).guests( 6, 16 ).task( TaskE::BLAST )
        .tuned( 2.49f, 3.16f, 2.03f, 70, 35, 35, 70, 65, 60 );
    level( "Zwei Riesen", "Two Giants", ThemeE::DESERT, 8, 2.4f ).left( "+9r+10(MS)+9r+16", 2 ).right( 6, 280, 2.8f, 5, 12, 1.7f )
        .column( 16000, 6, 1.4f, 13.0f, 0.46f, 16 ).boss( 2, 6000 ).boss( 5, 30000 ).walls( 2 ).guests( 8, 8 ).task( TaskE::GIANT )
        .tuned( 4.08f, 3.93f, 3.05f, 55, 30, 30, 20, 25, 25 );
    // ---- The glacier: work for the gates.
    level( "Kalte Füße", "Cold Feet", ThemeE::GLACIER, 10, 2.4f ).left( "+18(MF)+24(P%)+12", 2, 0.3f ).right( 6, 320, 2.8f, 6, 13, 1.7f )
        .column( 18000, 6, 1.8f, 16.0f, 0.46f, 20 ).prizes( "..S.F." ).walls( 4 ).guests( 10, 0 ).task( TaskE::NO_STRIKE )
        .tuned( 8.32f, 3.84f, 1.00f, 75, 40, 40, 0, 0, 0 );
    level( "Ladetore", "Charge Gates", ThemeE::GLACIER, 10, 2.4f ).left( "+5.3c.3+9.3c.3+6(SF)+6", 2, 0.2f ).right( 6, 350, 2.8f, 6, 14, 1.7f )
        .column( 19000, 6, 1.8f, 18.0f, 0.46f, 18 ).prizes( "..%.%." ).guests( 10, 16 ).task( TaskE::SIZE )
        .tuned( 7.88f, 6.43f, 1.36f, 75, 40, 40, 3600, 3600, 3600 );
    level( "Eisbruch", "Ice Break", ThemeE::GLACIER, 12, 2.5f ).left( "+20(SF)+20(MP)+10", 3, 0.2f ).right( 6, 400, 2.8f, 6, 15, 1.75f )
        .column( 20000, 6, 2.0f, 20.0f, 0.46f, 18 ).doors().walls( 3 ).guests( 8, 22 ).task( TaskE::BARRELS )
        .tuned( 4.52f, 4.42f, 1.84f, 110, 50, 50, 1150, 1250, 1200 );
    level( "Lawine", "Avalanche", ThemeE::GLACIER, 14, 3.2f ).left( "+10r+12(FM)+16", 3 ).right( 6, 450, 2.8f, 6, 17, 1.75f )
        .column( 25000, 6, 1.6f, 18.0f, 0.47f, 24 ).prizes( "..F.S." ).guests( 24, 10 ).task( TaskE::RUNNERS )
        .tuned( 2.36f, 2.13f, 3.74f, 95, 50, 50, 0, 3, 0 );
    level( "Der Eisriese", "The Ice Giant", ThemeE::GLACIER, 14, 2.5f ).left( "+7-+4r+7(SM)-+12(P%)-+6", 3, 0.2f ).right( 6, 500, 2.9f, 6, 18, 1.8f )
        .column( 23000, 6, 2.2f, 24.0f, 0.46f, 20 ).boss( 3, 30000 ).boss( 5, 120000 ).walls( 3 ).guests( 10, 12 ).task( TaskE::GIANT )
        .tuned( 3.55f, 4.02f, 2.25f, 190, 130, 110, 15, 20, 20 );
    // ---- The embers: everything at once.
    level( "Glut", "Embers", ThemeE::EMBER, 16, 2.5f ).left( "+16(SF)+16(P%)+16(M%)", 4, 0.3f ).right( 9, 600, 2.6f, 5, 20, 1.6f )
        .column( 25000, 6, 2.6f, 28.0f, 0.45f, 24 ).prizes( "..M.S." ).walls( 5 ).guests( 14, 18 ).task( TaskE::BARRIERS )
        .tuned( 2.40f, 3.58f, 2.25f, 360, 390, 210, 8, 8, 8 );
    level( "Doppelt oder nichts", "Double or Nothing", ThemeE::EMBER, 16, 2.5f ).left( "+3-+2-+3-+-+2(xP)-+3-+2-+-+3(P%)-+8(SM)-+6", 4 ).right( 6, 650, 2.9f, 6, 22, 1.8f )
        .column( 27000, 6, 2.6f, 32.0f, 0.45f, 24 ).walls( 3 ).guests( 14, 18 ).task( TaskE::SIZE )
        .tuned( 2.00f, 3.39f, 4.00f, 1550, 900, 950, 72500, 83500, 88000 );
    level( "Dreißigtausend", "Thirty Thousand", ThemeE::EMBER, 18, 2.6f ).left( "+7r+6.3c.3+9(SF)+12(M%)+8", 4, 0.3f ).right( 6, 700, 3.0f, 6, 25, 1.85f )
        .column( 30000, 6, 2.6f, 36.0f, 0.44f, 20 ).doors().walls( 5 ).guests( 26, 30 ).task( TaskE::BLAST )
        .tuned( 3.43f, 6.30f, 2.49f, 390, 200, 210, 100, 95, 120 );
    level( "Höllentempo", "Breakneck", ThemeE::EMBER, 20, 3.5f ).left( "+9r+9(FS)+9r+12(P%)+6", 5, 0.3f ).right( 6, 750, 3.0f, 7, 27, 1.85f )
        .column( 36000, 6, 2.0f, 34.0f, 0.46f, 24 ).prizes( "..F.M." ).walls( 4 ).guests( 24, 20 ).task( TaskE::TIME )
        .tuned( 2.49f, 3.31f, 2.25f, 320, 160, 170, 135, 140, 150 );
    level( "Das letzte Tor", "The Last Gate", ThemeE::EMBER, 20, 2.6f ).left( "+5r+3-+6.3c.3+6(SF)+10(Mx)+12r+8", 5, 0.4f ).right( 7, 800, 2.9f, 7, 30, 1.8f )
        .column( 40000, 7, 2.6f, 50.0f, 0.44f, 24 ).boss( 2, 20000, int( GiantE::SAND ) ).boss( 4, 120000, int( GiantE::ICE ) ).boss( 6, 600000 )
        .prizes( "..S.F.M" ).doors().walls( 6 ).guests( 16, 30 ).task( TaskE::GIANT )
        .tuned( 4.12f, 6.40f, 4.00f, 7100, 9000, 10500, 10, 15, 20 );
    return all;
}

} // namespace

const std::vector<LevelS> &campaign()
{
    static const std::vector<LevelS> all = build();
    return all;
}

LevelS marchStage( int stage, unsigned seed )
{
    WriterS     w;
    LevelS     &l = w.m_level;
    const char *gates[3] = {};
    auto        any = [&]( const char *a, const char *b, const char *c ) { gates[0] = a; gates[1] = b; gates[2] = c; return gates[( seed / 5u + unsigned( stage ) ) % 3u]; };
    l.m_stage = stage;
    l.m_start = 20;
    switch ( stage )
    {
    case 1:
        l.m_de = "Aufbruch";
        l.m_en = "Setting Out";
        l.m_theme = ThemeE::CANYON;
        l.m_speed = 2.2f;
        w.left( any( "+14(P%)+20", "+10r+12(P%)+20", "+18(%P)+20" ), 1 ).right( 4, 150, 2.0f, 4, 5, 1.35f ).column( 4500, 4, 1.0f, 3.0f, 0.48f, 6 ).guests( 2, 6 );
        break;
    case 2:
        l.m_de = "Durststrecke";
        l.m_en = "The Dry Stretch";
        l.m_theme = ThemeE::DESERT;
        l.m_speed = 2.35f;
        w.left( any( "+10-+9(SF)+14", "+8r+10(FM)+14", "+9(P%)-+8(SM)+14" ), 1, 0.2f ).right( 4, 600, 1.8f, 4, 10, 1.3f ).column( 6000, 4, 1.6f, 4.5f, 0.46f, 10 ).boss( 3, 5000 ).guests( 5, 6 );
        break;
    case 3:
        l.m_de = "Der Pass";
        l.m_en = "The Pass";
        l.m_theme = ThemeE::GLACIER;
        l.m_speed = 2.4f;
        w.left( any( "+9r+8(MF)+16", "+6.3c.3+8(SM)+14", "+12(P%)+7(FS)+14" ), 2 ).right( 5, 1000, 1.7f, 5, 14, 1.3f ).column( 7500, 5, 2.2f, 7.0f, 0.46f, 12 ).boss( 4, 14000 ).walls( 2 ).guests( 5, 8 );
        break;
    case 4:
        l.m_de = "Die Klamm";
        l.m_en = "The Gorge";
        l.m_theme = ThemeE::CANYON;
        l.m_speed = 2.5f;
        w.left( any( "+8-+6(SM)+9(P%)+12", "+7r+9(MF)-+12", "+6.2c.2+8(FS)+12" ), 3 ).right( 5, 1800, 1.7f, 5, 20, 1.3f ).column( 9000, 5, 3.0f, 10.0f, 0.46f, 14 ).boss( 2, 9000 ).boss( 4, 26000 ).walls( 2 ).guests( 7, 12 );
        break;
    default:
        l.m_de = "Die Festung";
        l.m_en = "The Fortress";
        l.m_theme = ThemeE::EMBER;
        l.m_speed = 2.5f;
        w.left( any( "+12r+8(P%)+8(FS)+12", "+8.3c.3+6(MP)+12", "+9-+6(SM)+6r+8(P%)+12" ), 4 ).right( 5, 3000, 1.7f, 5, 28, 1.3f ).column( 12000, 6, 4.0f, 15.0f, 0.45f, 18 ).boss( 3, 16000, int( GiantE::SAND ) ).boss( 5, 70000 ).walls( 4 ).guests( 9, 16 );
        break;
    }
    return l;
}

LevelS graded( const LevelS &level, GradeE grade, int players )
{
    LevelS l = level;
    l.m_grade = grade;
    l.m_lossLimit = level.m_losses[size_t( grade )];
    l.m_goal = level.m_task.m_value[size_t( grade )];
    const float two = players > 1 ? std::max( 1.0f, 0.8f * level.m_duo ) : 1.0f;   // one collects while the other shoots
    if ( level.m_endless )
    {
        l.m_hard = two * ( grade == GradeE::EASY ? 0.35f : grade == GradeE::NORMAL ? 1.0f : 3.0f );
        return l;
    }
    // Easy leaves a beginner a lot of room, normal some; hard asks nearly everything of a practised player.
    const float casual = std::min( level.m_casualLimit, 0.92f * level.m_goodLimit );
    const float easy = 0.5f * casual, normal = 0.82f * casual;
    if ( grade == GradeE::EASY ) l.m_hard = two * easy;
    if ( grade == GradeE::NORMAL ) l.m_hard = two * normal;
    if ( grade == GradeE::HARD ) l.m_hard = two * 0.88f * level.m_goodLimit;
    return l;
}

SegmentS endlessSegment( int n, unsigned mods )
{
    // Hit points grow by a factor that itself grows, so every squad meets its wave one day.
    SegmentS    s;
    const float grow = std::exp( 0.36f * float( n ) + 0.008f * float( n * n ) );
    s.m_count = std::min( 1000 + 190 * n, 7000 );
    s.m_hp = std::min( grow, 4.0e6f );
    s.m_spacing = std::max( 0.44f, 0.66f - 0.04f * float( n ) );
    s.m_gap = n == 0 ? 0.0f : 9.0f;
    s.m_brutes = n < 2 ? 0 : std::min( 3 + n, 36 );
    const int every = mods & MOD_GIANTS ? 3 : 5;
    s.m_boss = n % every == every - 1 ? int( std::min( 800.0f * grow * ( 1.5f + 0.08f * float( n ) ), 1.0e9f ) ) : 0;
    s.m_shields = n >= 3 && n % 2 == 1 ? 14 * std::min( 1 + n / 8, 3 ) : 0;
    s.m_runners = n < 1 ? 0 : 8 * std::min( 1 + n / 3, 8 );
    s.m_barrels = n < 2 ? 0 : std::min( 2 + n / 2, 20 );
    if ( mods & MOD_SHIELDS ) s.m_shields = n < 1 ? 0 : std::max( 14, 2 * s.m_shields );
    if ( mods & MOD_RUNNERS ) s.m_runners = std::min( 3 * s.m_runners, 120 );
    if ( mods & MOD_BARRELS ) s.m_barrels = 3 * s.m_barrels + 3;
    return s;
}

BarrierS endlessBarrier( int n )
{
    BarrierS b;
    b.m_hp = roundFigure( std::min( 100.0f * std::pow( 2.7f, float( n ) ), 9.0e6f ) );
    b.m_gates = std::min( 5 + n / 2, 12 );
    b.m_value = roundFigure( std::min( 6.0f * std::pow( 1.6f, float( n ) ), 2500.0f ) );
    static const char Last[] = { 0, 'S', 0, '%', 'F', 0, 'M', 0 };
    b.m_last = Last[n % 8];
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
    l.m_left = "+12r+7(P%)+6-+9(SF)+8-+9(M%)+7";
    l.m_leftValue = 1;
    l.m_leftRamp = 0.25f;
    l.m_duo = 1.9f;
    l.m_endless = true;
    return l;
}

LevelS dailyLevel( int day )
{
    std::mt19937 dice( unsigned( day ) * 2654435761u + 7u );
    auto         roll = [&dice]( int n ) { return int( dice() % unsigned( n ) ); };
    LevelS       l = endlessLevel();
    l.m_de = "Tageslauf";
    l.m_en = "Daily Run";
    l.m_day = day;
    l.m_theme = ThemeE( roll( int( ThemeE::COUNT ) ) );
    l.m_speed = 2.2f + 0.05f * float( roll( 7 ) );
    l.m_doors = roll( 5 ) == 0;
    static const char *const Gates[] = { "+12r+7(P%)+6-+9(SF)+8-+9(M%)+7", "+10(FM)+12.3c.3+8r+10(SP)+6", "+8-+6(x%)+9-+7r+9(SF)-+8(MP)+5", "+14(P%)+9(FS)+9r+6-2+10(M%)+8", "+9r+6(SM)+9.3c.3+7(FP)+9-+5" };
    static const char *const More[] = { "+9(P%)+6r+6(SF)+7-+6(M%)+6(xP)+5", "+7(FM)+7(P%)+6.2c.2+6r+6(SP)+6", "+6(x%)-+7(SF)+6r+5(MP)+8-+5(FP)+6" };
    // Two special rules a day.
    const int a = roll( Mods ), b = ( a + 1 + roll( Mods - 1 ) ) % Mods;
    l.m_mods = 1u << a | 1u << b;
    l.m_left = l.m_mods & MOD_PAIRS ? More[roll( 3 )] : Gates[roll( 5 )];
    if ( l.m_mods & MOD_HURRY ) l.m_speed *= 1.2f;
    return l;
}

} // namespace adinfantry
