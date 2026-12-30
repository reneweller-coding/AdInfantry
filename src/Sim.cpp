/**
 * @file Sim.cpp
 * @brief The checks of the rules and the balance table; see Sim.h.
 * @author Rene Weller
 */
#include "Sim.h"

#include "Bot.h"
#include "Settings.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>

namespace headcount
{

namespace
{

int g_bad = 0;
int g_done = 0;

void check( bool ok, const char *what, double value = 0.0 )
{
    g_done++;
    if ( ok ) return;
    if ( ++g_bad > 12 ) return;   // the first few tell enough
    std::printf( "  FAILED: %s (%g)\n", what, value );
}

/// How a game went.
struct ResultS
{
    bool   m_won = false;
    int    m_count = 0, m_best = 0, m_kills = 0, m_wave = 0;
    float  m_time = 0.0f;
    float  m_scare = 1e9f;       ///< the nearest the crowd's front came
    int    m_fallen = 0;         ///< soldiers lost
    size_t m_crowd = 0;          ///< most enemies at once
    double m_ms = 0.0;           ///< mean time of a step
    double m_worst = 0.0;        ///< longest step
};

ResultS play( const LevelS &level, SkillE skill, unsigned seed, const UpgradesS &up = {}, float limit = 600.0f )
{
    World world;
    Bot   bot( skill, seed * 7 + 1 );
    world.start( level, up, seed );
    ResultS   r;
    const float dt = 1.0f / 50.0f;
    int         steps = 0;
    while ( world.state() == StateE::RUNNING && world.time() < limit )
    {
        const InputS in = bot.play( world, dt );
        const auto   t0 = std::chrono::steady_clock::now();
        world.step( dt, in );
        const double ms = std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - t0 ).count();
        r.m_ms += ms;
        r.m_worst = std::max( r.m_worst, ms );
        for ( const EventS &e : world.events() ) r.m_fallen += e.m_type == EventE::LOSS ? e.m_value : 0;
        world.events().clear();
        r.m_crowd = std::max( r.m_crowd, world.enemies().size() );
        r.m_scare = std::min( r.m_scare, world.front() );
        steps++;
    }
    r.m_ms /= std::max( 1, steps );
    r.m_won = world.state() == StateE::WON;
    r.m_count = world.count();
    r.m_best = world.best();
    r.m_kills = world.kills();
    r.m_time = world.time();
    r.m_wave = world.wave();
    return r;
}

/// Plays many games at once, one thread each (at most eight).
std::vector<ResultS> playAll( const LevelS &level, SkillE skill, int seeds, const UpgradesS &up = {}, float limit = 600.0f )
{
    std::vector<ResultS> out( static_cast<size_t>( seeds ) );
    for ( int first = 0; first < seeds; first += 8 )
    {
        std::vector<std::thread> threads;
        for ( int i = first; i < std::min( seeds, first + 8 ); i++ )
        {
            threads.emplace_back( [&, i]() { out[size_t( i )] = play( level, skill, unsigned( i + 1 ), up, limit ); } );
        }
        for ( std::thread &t : threads ) t.join();
    }
    return out;
}

int median( std::vector<int> v )
{
    if ( v.empty() ) return 0;
    std::sort( v.begin(), v.end() );
    return v[v.size() / 2];
}

void suiteRules()
{
    // Merging keeps the head count and never asks for more figures than there is room.
    int last = 0;
    for ( int n = 0; n <= 110000; n += n < 3000 ? 1 : 37 )
    {
        int r[Ranks];
        World::ranksFor( n, r );
        int sum = 0, figures = 0;
        for ( int i = 0; i < Ranks; i++ )
        {
            check( r[i] >= 0, "a rank below zero", n );
            sum += r[i] * RankValue[i];
            figures += r[i];
        }
        check( sum == n, "the ranks do not add up to the head count", n );
        check( figures <= MaxFigures, "too many figures", n );
        if ( n > 200 ) check( figures >= MaxFigures - 12, "too few figures", n );
        last = figures;
    }
    check( last > 0, "no figures at all" );

    // A +1 gate gives one, a minus gate leaves one, a barrier needs its hit points.
    LevelS l;
    l.m_start = 5;
    l.m_left = "+-";
    l.m_leftValue = 3;
    l.m_column = { SegmentS{ 200, 1.0f, 0.6f } };
    l.m_distance = 150.0f;
    BarrierS b;
    b.m_hp = 60;
    b.m_gates = 2;
    b.m_value = 10;
    l.m_right = { b };
    World world;
    world.start( l, {}, 3 );
    InputS in;
    in.m_hasTarget = true;
    in.m_target = -ChannelX;
    int plus = 0, minus = 0;
    for ( int i = 0; i < 60 * 9; i++ )
    {
        world.step( 1.0f / 60.0f, in );
        for ( const EventS &e : world.events() )
        {
            if ( e.m_type != EventE::GATE ) continue;
            if ( e.m_kind == GateE::PLUS )
            {
                plus++;
                check( e.m_value == 3, "a + gate gives something else", e.m_value );
            }
            else
            {
                minus++;
                check( e.m_value <= 0 && e.m_value >= -15, "a - gate takes something else", e.m_value );
            }
        }
        world.events().clear();
        check( world.count() >= 1, "a minus gate took the last soldier" );
    }
    check( plus >= 3 && minus >= 3, "no gates taken on the left", plus );

    world.start( l, {}, 3 );
    in.m_target = ChannelX;
    bool broken = false;
    int  got = 0, before = world.count();
    for ( int i = 0; i < 60 * 14; i++ )
    {
        world.step( 1.0f / 60.0f, in );
        for ( const EventS &e : world.events() )
        {
            broken = broken || e.m_type == EventE::BARRIER_BREAK;
            if ( e.m_type == EventE::GATE )
            {
                got++;
                check( broken, "a gate came through a barrier" );
            }
        }
        world.events().clear();
    }
    check( broken, "the barrier never broke" );
    check( got == 2 && world.count() == before + 20, "the gates behind the barrier", world.count() );

    // A charge gate climbs with hits.
    l.m_left = "c....";
    l.m_leftValue = 1;
    world.start( l, {}, 3 );
    world.setCount( 40 );
    world.events().clear();
    in.m_target = -ChannelX;
    int best = -1000;
    for ( int i = 0; i < 60 * 9; i++ )
    {
        world.step( 1.0f / 60.0f, in );
        for ( const EventS &e : world.events() )
        {
            if ( e.m_type == EventE::GATE ) best = std::max( best, e.m_value );
        }
        world.events().clear();
    }
    check( best > 5, "a charge gate stayed poor under fire", best );
}

void suiteCrowd()
{
    for ( int n : { 2, 4, 13 } )
    {
        const LevelS &l = campaign()[size_t( n - 1 )];
        World         world;
        Bot           bot( SkillE::GOOD, 5 );
        world.start( l, {}, 11 );
        for ( int i = 0; i < 60 * 45 && world.state() == StateE::RUNNING; i++ )
        {
            world.step( 1.0f / 60.0f, bot.play( world, 1.0f / 60.0f ) );
            world.events().clear();
            if ( i % 30 ) continue;
            int    close = 0, looked = 0;
            size_t k = 0;
            for ( const EnemyS &e : world.enemies() )
            {
                check( std::isfinite( e.m_x ) && std::isfinite( e.m_s ), "an enemy at no place", i );
                check( std::fabs( e.m_x ) <= WallX && e.m_s > -12.0f && e.m_s < SpawnEdge + 40.0f, "an enemy outside", e.m_s );
                if ( e.m_s > 20.0f ) check( std::fabs( e.m_x ) <= LaneHalf, "the crowd left its lane", e.m_x );
                if ( ++k % 97 == 0 && e.m_s < 80.0f )
                {
                    looked++;
                    for ( const EnemyS &o : world.enemies() )
                    {
                        const float dx = o.m_x - e.m_x, ds = o.m_s - e.m_s;
                        if ( &o != &e && dx * dx + ds * ds < 0.12f * 0.12f )
                        {
                            close++;
                            break;
                        }
                    }
                }
            }
            check( close <= 2 + looked / 5, "the crowd stands inside itself", close );
        }
    }
}

void suiteCampaign( int from, int to )
{
    for ( const LevelS &base : campaign() )
    {
        if ( base.m_number < from || base.m_number > to ) continue;
        float last = 0.0f;
        for ( int g = 0; g < Grades; g++ )
        {
            const LevelS l = graded( base, GradeE( g ) );
            check( l.m_hard > 1.1f * last, "a grade is not harder than the one before, level", l.m_number );
            last = l.m_hard;
            // Easy must work out for a beginner, normal mostly; hard only for a practised player.
            const SkillE skill = g < 2 ? SkillE::CASUAL : SkillE::GOOD;
            int          wins = 0;
            for ( const ResultS &r : playAll( l, skill, 4 ) ) wins += r.m_won ? 1 : 0;
            check( wins >= ( g == 0 ? 4 : 3 ), g == 0 ? "a beginner loses on easy, level" : g == 1 ? "a beginner loses on normal, level" : "a practised player loses on hard, level", l.m_number );
            check( l.m_par > 0, "no par for level", l.m_number );
        }
        check( !play( graded( base, GradeE::EASY ), SkillE::IDLE, 1 ).m_won, "somebody who does nothing wins level", base.m_number );
    }
}

void suiteEndless()
{
    const LevelS l = graded( endlessLevel(), GradeE::NORMAL );
    for ( const ResultS &r : playAll( l, SkillE::GOOD, 4, {}, 1500.0f ) )
    {
        check( !r.m_won, "the endless mode ended with a victory" );
        check( r.m_time > 120.0f, "the endless mode is over at once", r.m_time );
        check( r.m_time < 1490.0f, "the endless mode never gets hard", r.m_time );
    }
}

/// The same fight at the frame rates of a tired Deck and of a fast screen must go the same way.
void suiteRates()
{
    const float rates[] = { 30.0f, 60.0f, 90.0f, 144.0f };
    float       kills[4] = {}, gained[4] = {}, broken[4] = {};
    for ( int i = 0; i < 4; i++ )
    {
        for ( unsigned seed = 1; seed <= 3; seed++ )
        {
            // First the squad stands on the left, then in the middle, then before the barrier.
            LevelS l = graded( campaign()[5], GradeE::NORMAL );
            l.m_hard = 1.0f;
            World world;
            world.start( l, {}, seed );
            InputS in;
            in.m_hasTarget = true;
            in.m_target = -ChannelX;
            while ( world.time() < 14.0f ) world.step( 1.0f / rates[i], in );
            gained[i] += float( world.count() ) / 3.0f;
            world.setCount( 400 );
            in.m_target = 0.0f;
            while ( world.time() < 34.0f && world.state() == StateE::RUNNING ) world.step( 1.0f / rates[i], in );
            kills[i] += float( world.kills() ) / 3.0f;
            in.m_target = ChannelX;
            const float       before = world.time();
            const size_t      barriers = world.right().size();
            while ( world.time() < before + 40.0f && world.right().size() == barriers && world.state() == StateE::RUNNING ) world.step( 1.0f / rates[i], in );
            broken[i] += ( world.time() - before ) / 3.0f;
        }
        std::printf( "  %3.0f fps: %.0f comrades, %.0f enemies beaten, first change on the right after %.2f s\n", rates[i], gained[i], kills[i], broken[i] );
    }
    for ( int i : { 0, 2, 3 } )
    {
        check( std::fabs( gained[i] - gained[1] ) <= 1.0f, "gates give more or less at another frame rate", rates[i] );
        check( std::fabs( kills[i] / kills[1] - 1.0f ) < 0.08f, "the fire is stronger or weaker at another frame rate", kills[i] / kills[1] );
        check( std::fabs( broken[i] - broken[1] ) < 0.6f, "the right channel runs differently at another frame rate", broken[i] - broken[1] );
    }
}

void suiteSettings( const std::string &dir )
{
    const std::string file = settingsFolder( dir ) + "/check.ini";
    SettingsS         a;
    a.m_music = 3;
    a.m_language = 1;
    a.m_grade = 2;
    a.m_stars[0][0] = 3;
    a.m_stars[0][1] = 1;
    a.m_stars[1][2] = 1;
    a.m_bestCount[1][2] = 777;
    a.m_upgrade[2] = 2;
    a.m_totalKills = 12345678901LL;
    check( a.save( file ), "the settings cannot be written" );
    SettingsS b;
    check( b.load( file ), "the settings cannot be read" );
    check( b.m_music == 3 && b.m_language == 1 && b.m_grade == 2 && b.m_stars[0][0] == 3 && b.m_stars[1][2] == 1 && b.m_bestCount[1][2] == 777, "the settings changed" );
    check( b.m_upgrade[2] == 2 && b.m_totalKills == 12345678901LL, "the progress changed" );
    check( b.open( 20 ) == 3 && b.starsWon() == 5 && b.starsSpent() == 3 && b.price( 2 ) == 3, "stars and prices" );
    a.m_upgrade[0] = 4;   // more than was won
    a.save( file );
    SettingsS c;
    c.load( file );
    check( c.starsSpent() == 0, "equipment nobody paid for" );
    check( !c.load( file + ".none" ), "a file that is not there" );
}

/// The hardest factor on the hit points a player still masters in most of the games (bisection).
float hardest( LevelS l, SkillE skill, int seeds, const UpgradesS &up )
{
    float low = 0.6f, high = 20.0f;
    for ( int i = 0; i < 6; i++ )
    {
        l.m_hard = std::sqrt( low * high );
        int wins = 0;
        for ( const ResultS &r : playAll( l, skill, seeds, up ) ) wins += r.m_won ? 1 : 0;
        ( wins * 6 >= seeds * 5 ? low : high ) = l.m_hard;
    }
    return low;
}

} // namespace

/// About the equipment a player owns when a level comes up.
UpgradesS usualUpgrades( int level )
{
    UpgradesS up;
    const int step = std::min( 4, level / 5 + ( level > 2 ? 1 : 0 ) );
    up.m_start = up.m_rate = step;
    up.m_pierce = up.m_strike = up.m_crowbar = std::max( 0, step - 1 );
    return up;
}

int printTune( int only, int seeds )
{
    for ( const LevelS &l : campaign() )
    {
        if ( only && l.m_number != only ) continue;
        const float good = hardest( l, SkillE::GOOD, seeds, {} ), casual = hardest( l, SkillE::CASUAL, seeds, {} );
        std::printf( "%2d %-20s casual %5.2f  good %5.2f   (in use %5.2f %5.2f)\n", l.m_number, l.m_en, casual, good, l.m_casualLimit, l.m_goodLimit );
        std::fflush( stdout );
    }
    return 0;
}

int runChecks( const std::string &suite, const std::string &settingsDir )
{
    auto wanted = [&suite]( const char *name ) { return suite.empty() || suite == name; };
    bool any = false;
    auto run = [&]( const char *name, auto f )
    {
        if ( !wanted( name ) ) return;
        any = true;
        const int bad = g_bad, done = g_done;
        f();
        std::printf( "%-10s %s, %d checks\n", name, g_bad == bad ? "ok" : "FAILED", g_done - done );
        std::fflush( stdout );
    };
    run( "rules", suiteRules );
    run( "crowd", suiteCrowd );
    run( "rates", suiteRates );
    // The campaign in five parts, so they can run beside each other.
    for ( int part = 1; part <= 5; part++ )
    {
        const std::string name = "campaign" + std::to_string( part );
        run( name.c_str(), [part]() { suiteCampaign( 4 * part - 3, 4 * part ); } );
    }
    run( "endless", suiteEndless );
    run( "settings", [&settingsDir]() { suiteSettings( settingsDir ); } );
    if ( !any )
    {
        std::printf( "no suite named %s\n", suite.c_str() );
        return 2;
    }
    return g_bad ? 1 : 0;
}

int printPar( int only, int seeds )
{
    std::printf( " level                 grade   | good: won survivors fallen time front | casual: won survivors fallen | with equipment | crowd ms/step worst | par\n" );
    std::vector<LevelS> levels = campaign();
    levels.push_back( endlessLevel() );
    levels.back().m_number = int( levels.size() );
    for ( const LevelS &base : levels )
    {
        if ( only && base.m_number != only ) continue;
        for ( int g = 0; g < Grades; g++ )
        {
            const LevelS l = graded( base, GradeE( g ) );
            struct SumS
            {
                int   m_wins = 0, m_count = 0, m_fallen = 0;
                float m_time = 0.0f, m_scare = 0.0f;
            };
            size_t crowd = 0;
            double ms = 0.0, worst = 0.0;
            auto   sum = [&]( SkillE skill, const UpgradesS &up )
            {
                SumS             s;
                std::vector<int> counts, fallen;
                for ( const ResultS &r : playAll( l, skill, seeds, up ) )
                {
                    s.m_wins += r.m_won ? 1 : 0;
                    if ( r.m_won || l.m_endless ) counts.push_back( l.m_endless ? r.m_wave : r.m_count );
                    fallen.push_back( r.m_fallen );
                    s.m_time += r.m_time / float( seeds );
                    s.m_scare += r.m_scare / float( seeds );
                    crowd = std::max( crowd, r.m_crowd );
                    ms = std::max( ms, r.m_ms );
                    worst = std::max( worst, r.m_worst );
                }
                s.m_count = median( counts );
                s.m_fallen = median( fallen );
                return s;
            };
            const SumS a = sum( SkillE::GOOD, {} ), b = sum( SkillE::CASUAL, {} ), c = sum( SkillE::CASUAL, usualUpgrades( l.m_number ) );
            static const char *const Names[Grades] = { "easy", "normal", "hard" };
            std::printf( "%2d %-20s %-6s %d %8d %6d %4.0fs %5.1f | %d %8d %6d %4.0fs | %d %8d | %6d %5.2f %5.1f | %d\n", l.m_number, l.m_en, Names[g], a.m_wins, a.m_count,
                         a.m_fallen, a.m_time, a.m_scare, b.m_wins, b.m_count, b.m_fallen, b.m_time, c.m_wins, c.m_count, int( crowd ), ms, worst, l.m_par );
            std::fflush( stdout );
        }
    }
    return 0;
}

} // namespace headcount
