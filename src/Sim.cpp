/**
 * @file Sim.cpp
 * @brief The checks of the rules and the balance table; see Sim.h.
 * @author Rene Weller
 */
#include "Sim.h"

#include "Bot.h"
#include "Deeds.h"
#include "Governor.h"
#include "Lang.h"
#include "Platform.h"
#include "Settings.h"
#include "Texts.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>

namespace adinfantry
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
    int    m_stars = 0, m_progress = 0;
    float  m_time = 0.0f;
    float  m_scare = 1e9f;       ///< the nearest the crowd's front came
    TallyS m_tally;
    MarchS m_march;              ///< a march after the stage
    size_t m_crowd = 0;          ///< most enemies at once
    double m_ms = 0.0;           ///< mean time of a step
    double m_worst = 0.0;        ///< longest step
};

/// Who plays, with what.
struct TeamS
{
    SkillE    m_skill = SkillE::GOOD;
    int       m_players = 1;
    UpgradesS m_up;
    float     m_limit = 600.0f;
};

ResultS play( const LevelS &level, const TeamS &team, unsigned seed, const MarchS *march = nullptr )
{
    World world;
    Bot   first( team.m_skill, seed * 7 + 1, 0 ), second( team.m_skill, seed * 7 + 2, 1 );
    world.start( level, team.m_up, seed, team.m_players );
    ResultS   r;
    const float dt = 1.0f / 50.0f;
    int         steps = 0;
    while ( world.state() == StateE::RUNNING && world.time() < team.m_limit )
    {
        if ( !world.offer().empty() ) world.choose( first.pick( world ) );
        const InputS a = first.play( world, dt ), b = team.m_players > 1 ? second.play( world, dt ) : InputS{};
        const auto   t0 = std::chrono::steady_clock::now();
        world.step( dt, a, b );
        const double ms = std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - t0 ).count();
        r.m_ms += ms;
        r.m_worst = std::max( r.m_worst, ms );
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
    r.m_tally = world.tally();
    r.m_stars = r.m_won ? world.stars() : 0;
    r.m_progress = world.progress();
    if ( march )
    {
        r.m_march = *march;
        arrive( r.m_march, world );
    }
    return r;
}

/// Plays many games at once, one thread each (at most eight).
std::vector<ResultS> playAll( const LevelS &level, const TeamS &team, int seeds )
{
    std::vector<ResultS> out( static_cast<size_t>( seeds ) );
    for ( int first = 0; first < seeds; first += 8 )
    {
        std::vector<std::thread> threads;
        for ( int i = first; i < std::min( seeds, first + 8 ); i++ )
        {
            threads.emplace_back( [&, i]() { out[size_t( i )] = play( level, team, unsigned( i + 1 ) ); } );
        }
        for ( std::thread &t : threads ) t.join();
    }
    return out;
}

int winsOf( const std::vector<ResultS> &all )
{
    int n = 0;
    for ( const ResultS &r : all ) n += r.m_won ? 1 : 0;
    return n;
}

/**
 * Plays the next stage of many marches at once.
 * @param[in] all the marches before the stage
 * @param[in] team who plays
 * @param[in] way the route everybody takes, COUNT: the bot chooses
 * @return one result per march
 */
std::vector<ResultS> playStage( const std::vector<MarchS> &all, const TeamS &team, RouteE way = RouteE::COUNT )
{
    std::vector<ResultS> out( all.size() );
    for ( size_t first = 0; first < all.size(); first += 8 )
    {
        std::vector<std::thread> threads;
        for ( size_t i = first; i < std::min( all.size(), first + 8 ); i++ )
        {
            threads.emplace_back( [&, i]()
            {
                const MarchS &m = all[i];
                RouteE        r = way;
                const auto    offers = routesOf( m );
                Bot           bot( team.m_skill, m.m_seed * 31u + unsigned( m.m_stage ) );
                if ( way == RouteE::COUNT && !offers.empty() ) r = offers[size_t( bot.route( m ) )];
                out[i] = play( marchLevel( m, offers.empty() ? RouteE::COUNT : r ), team, m.m_seed * 11u + unsigned( m.m_stage ), &m );
            } );
        }
        for ( std::thread &t : threads ) t.join();
    }
    return out;
}

/// @return the value a share of the numbers stays below. @param[in] v the numbers @param[in] share 0..1
int quantile( std::vector<int> v, float share = 0.5f )
{
    if ( v.empty() ) return 0;
    std::sort( v.begin(), v.end() );
    return v[std::min( v.size() - 1, size_t( share * float( v.size() ) ) )];
}

/// An empty stage: one far segment, so nothing disturbs what is looked at.
LevelS stage()
{
    LevelS l;
    l.m_start = 5;
    l.m_left = ".";
    l.m_column = { SegmentS{ 200, 1.0f, 0.6f } };
    l.m_distance = 150.0f;
    l.m_lossLimit = 1000000;
    return l;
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
    LevelS l = stage();
    l.m_left = "+-";
    l.m_leftValue = 3;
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

/// Steps until something happens. @return the first event of a type, or one of type SHOT when it never came
EventS await( World &world, EventE type, float seconds, const InputS &in = {} )
{
    for ( float t = 0.0f; t < seconds && world.state() == StateE::RUNNING; t += 1.0f / 60.0f )
    {
        world.step( 1.0f / 60.0f, in );
        for ( const EventS &e : world.events() )
        {
            if ( e.m_type != type ) continue;
            const EventS found = e;
            world.events().clear();
            return found;
        }
        world.events().clear();
    }
    return { EventE::SHOT };
}

/// What came with version 0.2: double gates, specialists, shields, runners, barrels, stones, cards, stars.
void suiteNews()
{
    World  world;
    InputS in;
    in.m_hasTarget = true;

    // A pair gives one of two: outside the first, inside the second.
    for ( int inner = 0; inner < 2; inner++ )
    {
        LevelS l = stage();
        l.m_left = "(P%).2";
        l.m_leftValue = 2;
        world.start( l, {}, 3 );
        world.setCount( 100 );
        in.m_target = inner ? -PairInnerX : -SquadReach;
        const EventS e = await( world, EventE::GATE, 9.0f, in );
        check( e.m_type == EventE::GATE && e.m_kind == ( inner ? GateE::PERCENT : GateE::PLUS ), "a pair gives the wrong gate", inner );
        check( world.count() == ( inner ? 115 : 124 ), "a pair gives the wrong number", world.count() );
        int more = 0;
        for ( int i = 0; i < 30; i++ )
        {
            world.step( 1.0f / 60.0f, in );
            for ( const EventS &o : world.events() ) more += o.m_type == EventE::GATE ? 1 : 0;
            world.events().clear();
        }
        check( more == 0, "both halves of a pair were taken" );
    }

    // Specialists come through their gates, never more than four of a trade, and a medic brings people back.
    {
        LevelS l = stage();
        l.m_left = "S";
        world.start( l, {}, 3 );
        world.setCount( 100 );
        in.m_target = -ChannelX;
        for ( int i = 0; i < 60 * 9; i++ ) world.step( 1.0f / 60.0f, in );
        world.events().clear();
        check( world.squad().trade( TradeE::SNIPER ) == MaxTrade && world.squad().m_specialists.size() == size_t( MaxTrade ), "sharpshooters", world.squad().trade( TradeE::SNIPER ) );
        check( world.count() > 100, "a fifth sharpshooter gives nothing", world.count() );
    }

    // Shields hold bullets off; the bearer falls afterwards. Sharpshooters shoot through.
    float need[3] = {};
    for ( int kind = 0; kind < 3; kind++ )
    {
        LevelS   l = stage();
        SegmentS s{ 1, 1.0f, 0.6f };
        s.m_shields = kind == 0 ? 0 : 14;
        if ( kind == 0 ) s.m_count = 15;
        l.m_column = { s };
        l.m_distance = 44.0f;
        world.start( l, {}, 5 );
        world.setCount( 30 );
        if ( kind == 2 ) for ( int i = 0; i < MaxTrade; i++ ) world.hire( TradeE::SNIPER );
        bool broken = false;
        while ( world.state() == StateE::RUNNING && world.time() < 60.0f )
        {
            in.m_target = 0.0f;
            for ( const EnemyS &e : world.enemies() ) in.m_target = e.m_x;
            world.step( 1.0f / 60.0f, in );
            for ( const EventS &e : world.events() ) broken = broken || e.m_type == EventE::SHIELD_BREAK;
            world.events().clear();
        }
        need[kind] = world.time();
        if ( kind == 1 ) check( broken, "no shield broke" );
    }
    check( need[1] > need[0] + 1.0f, "shields hold nothing off", need[1] - need[0] );
    check( need[2] < need[1], "sharpshooters do not help against shields", need[2] - need[1] );

    // Runners leave the lane and reach a squad that does not look after them.
    {
        LevelS   l = stage();
        SegmentS s{ 300, 1.0f, 0.6f };
        s.m_runners = 16;
        l.m_column = { s };
        l.m_distance = 60.0f;
        world.start( l, {}, 5 );
        world.setCount( 3 );
        bool outside = false;
        while ( world.state() == StateE::RUNNING && world.time() < 40.0f )
        {
            world.step( 1.0f / 60.0f, {} );
            for ( const EnemyS &e : world.enemies() ) outside = outside || ( e.m_kind == EnemyE::RUNNER && std::fabs( e.m_x ) > LaneHalf && e.m_s > 20.0f );
            world.events().clear();
        }
        check( outside, "the runners stay in the lane" );
        check( world.tally().m_runners > 0, "no runner gets through to somebody who does nothing" );
    }

    // A barrel takes its neighbours along and sets off the next one.
    {
        LevelS   l = stage();
        SegmentS s{ 600, 1.0f, 0.46f };
        s.m_barrels = 6;
        l.m_column = { s };
        l.m_distance = 40.0f;
        world.start( l, {}, 5 );
        world.setCount( 60 );
        in.m_target = 0.0f;
        const EventS e = await( world, EventE::BARREL, 30.0f, in );
        check( e.m_type == EventE::BARREL && e.m_value >= 10, "a barrel fells nobody", e.m_value );
        check( world.tally().m_barrels >= 1 && world.tally().m_blast >= e.m_value, "a barrel does not count" );
    }

    // A giant's stone hits who stays and misses who walks on.
    int fell[2] = {};
    for ( int run = 0; run < 2; run++ )
    {
        LevelS   l = stage();
        SegmentS s{ 1, 1.0f, 0.6f };
        s.m_boss = 100000000;
        l.m_column = { s };
        l.m_distance = 60.0f;
        world.start( l, {}, 5 );
        world.setCount( 100 );
        in.m_target = 0.0f;
        int stones = 0;
        while ( world.state() == StateE::RUNNING && stones < 3 && world.time() < 60.0f )
        {
            if ( run ) for ( const RockS &r : world.rocks() ) in.m_target = r.m_x > 0.0f ? r.m_x - 5.5f : r.m_x + 5.5f;
            world.step( 1.0f / 60.0f, in );
            for ( const EventS &e : world.events() ) stones += e.m_type == EventE::ROCK ? 1 : 0;
            world.events().clear();
        }
        check( stones == 3, "the giant throws no stones", stones );
        fell[run] = world.tally().m_fallen;
        check( run == 0 || world.tally().m_rocks == 0, "a stone hits who has run away", world.tally().m_rocks );
    }
    check( fell[0] >= 40 && fell[1] == 0, "stones", fell[0] );

    // The endless mode deals a card after a wave and waits for the choice.
    {
        LevelS l = graded( endlessLevel(), GradeE::EASY );
        world.start( l, {}, 9 );
        world.setCount( 3000 );
        while ( world.offer().empty() && world.time() < 120.0f ) world.step( 1.0f / 50.0f, {} );
        check( world.offer().size() == 3 && world.wave() == 2, "no cards after the first wave", world.wave() );
        const std::vector<CardE> offer = world.offer();
        check( offer.size() == 3 && offer[0] != offer[1] && offer[1] != offer[2] && offer[0] != offer[2], "the same card twice" );
        const float before = world.time();
        world.step( 1.0f, {} );
        check( world.time() == before, "the game runs on behind the cards" );
        world.choose( 1 );
        check( world.offer().empty() && world.card( offer[1] ) == 1, "the card was not taken" );
        world.step( 0.1f, {} );
        check( world.time() > before, "the game stands still after the choice" );
        // The flag: a beaten squad stands up once.
        world.take( CardE::FLAG );
        world.setCount( 40 );
        const EventS e = await( world, EventE::RETURN, 200.0f );
        check( e.m_type == EventE::RETURN && world.card( CardE::FLAG ) == 0 && world.count() > 0, "the flag does not help" );
        // Every card can be taken as often as it says, and nothing breaks.
        for ( int c = 0; c < Cards; c++ ) for ( int i = 0; i < std::min( cardMax( CardE( c ) ), 6 ); i++ ) world.take( CardE( c ) );
        for ( int i = 0; i < 200; i++ ) world.step( 1.0f / 50.0f, {} );
    }

    // The same day is the same run, another day another one.
    {
        const LevelS a = dailyLevel( 20261230 ), b = dailyLevel( 20261230 );
        check( a.m_left == b.m_left && a.m_mods == b.m_mods && a.m_theme == b.m_theme && a.m_speed == b.m_speed, "the same day, another run" );
        int other = 0;
        for ( int d = 20270101; d <= 20270131; d++ )
        {
            const LevelS l = dailyLevel( d );
            other += l.m_mods != a.m_mods || l.m_theme != a.m_theme ? 1 : 0;
            check( SettingsS::countStars( int( l.m_mods & 7u ) ) + SettingsS::countStars( int( l.m_mods >> 3 ) ) == 2, "a day without two special rules", d );
        }
        check( other > 25, "the days are all alike", other );
        World x, y;
        x.start( graded( a, GradeE::NORMAL ), {}, 20261230 );
        y.start( graded( b, GradeE::NORMAL ), {}, 20261230 );
        for ( int i = 0; i < 1500; i++ ) x.step( 1.0f / 50.0f, {} );
        for ( int i = 0; i < 3600; i++ ) y.step( 1.0f / 120.0f, {} );
        x.take( CardE::SUPPLY );
        check( x.left().size() > 5, "no gates in the daily run" );
    }

    // Two players: + gates are shared, a beaten squad comes back, both beaten is the end.
    {
        LevelS l = stage();
        l.m_left = "+";
        l.m_leftValue = 10;
        world.start( l, {}, 3, 2 );
        const int a = world.squad( 0 ).m_count, b = world.squad( 1 ).m_count;
        InputS    left;
        left.m_hasTarget = true;
        left.m_target = -ChannelX;
        in.m_target = 0.0f;
        int gates = 0;
        while ( gates < 3 && world.time() < 20.0f )
        {
            world.step( 1.0f / 60.0f, in, left );
            for ( const EventS &e : world.events() ) gates += e.m_type == EventE::GATE ? 1 : 0;
            world.events().clear();
        }
        check( world.squad( 0 ).m_count == a + 15 && world.squad( 1 ).m_count == b + 15, "the gates are not shared", world.squad( 0 ).m_count );
        l.m_column = { SegmentS{ 4000, 1.0f, 0.6f } };
        l.m_left = ".";
        l.m_distance = 30.0f;
        world.start( l, {}, 3, 2 );
        world.setCount( 1, 0 );
        world.setCount( 5000, 1 );
        world.events().clear();
        in.m_target = 4.0f;
        left.m_target = -8.4f;
        bool back = false;
        while ( !back && world.time() < 60.0f && world.state() == StateE::RUNNING )
        {
            world.step( 1.0f / 60.0f, in, left );
            for ( const EventS &e : world.events() ) back = back || e.m_type == EventE::RETURN;
            world.events().clear();
        }
        check( back, "a beaten squad does not come back" );
        world.start( l, {}, 3, 2 );
        while ( world.time() < 90.0f && world.state() == StateE::RUNNING ) world.step( 1.0f / 60.0f, {}, {} );
        check( world.state() == StateE::LOST, "two squads that do nothing win" );
        const float end = world.time();
        for ( int i = 0; i < 60; i++ ) world.step( 1.0f / 60.0f, {} );
        check( world.time() == end, "the clock runs on after the end" );
    }

    // Stars: every task can be told from a game.
    {
        LevelS l = stage();
        l.m_lossLimit = 0;
        l.m_task.m_type = TaskE::NO_STRIKE;
        l.m_goal = 0;
        world.start( l, {}, 3 );
        check( world.stars() == ( STAR_WIN | STAR_LOSSES | STAR_TASK ), "all three stars at the start", world.stars() );
        l.m_task.m_type = TaskE::SIZE;
        l.m_goal = 50;
        world.start( l, {}, 3 );
        check( world.stars() == ( STAR_WIN | STAR_LOSSES ), "a star for nothing", world.stars() );
        world.setCount( 50 );
        check( world.stars() & STAR_TASK, "no star for the size" );
    }
}

/// A giant alone on the stage, near enough to act at once.
LevelS stageOf( GiantE kind, int hp )
{
    LevelS   l = stage();
    SegmentS s{ 0, 1.0f, 0.6f };
    s.m_boss = hp;
    s.m_giant = int( kind );
    l.m_column = { s };
    l.m_distance = 52.0f;
    return l;
}

/// Every giant keeps his own rule.
void suiteGiants()
{
    World        world;
    const float  dt = 1.0f / 60.0f;
    InputS       in;
    in.m_hasTarget = true;
    auto         game = [&]( const LevelS &l, int count, float seconds, auto each )
    {
        world.start( l, {}, 5 );
        world.setCount( count );
        world.events().clear();
        while ( world.time() < seconds && world.state() == StateE::RUNNING )
        {
            world.step( dt, in );
            each();
            world.events().clear();
        }
    };

    // Sand: he goes under, nothing hits him there, he comes up elsewhere and falls in the end.
    {
        int   dives = 0, rises = 0, hits = 0, before = -1;
        float from = 0.0f, moved = 0.0f;
        game( stageOf( GiantE::SAND, 9000 ), 400, 60.0f, [&]()
        {
            for ( const EventS &e : world.events() )
            {
                if ( e.m_type == EventE::BOSS_DIVE ) { dives++; from = e.m_x; }
                if ( e.m_type == EventE::BOSS_RISE ) { rises++; moved = std::max( moved, std::fabs( e.m_x - from ) ); }
            }
            if ( world.bosses().empty() ) return;
            const BossS &b = world.bosses().front();
            in.m_target = b.m_x;
            const bool under = b.m_down > 0.6f;
            if ( under && before >= 0 && b.m_hp != before ) hits++;
            before = under ? int( b.m_hp ) : -1;
        } );
        check( dives > 0 && rises > 0, "the sand giant does not dive", dives );
        check( hits == 0, "the sand giant is hit under the ground", hits );
        check( moved > 1.5f, "the sand giant comes up where he went down", moved );
        check( world.state() == StateE::WON && world.tally().m_giants[int( GiantE::SAND )] == 1, "the sand giant cannot be beaten" );
    }

    // Ice: a frozen gate gives nothing; the squad's fire frees it again.
    for ( int stay = 0; stay < 2; stay++ )
    {
        LevelS l = stageOf( GiantE::ICE, 1000000 );
        l.m_left = "+";
        l.m_leftValue = 1;
        int freezes = 0, iced = 0, thawed = 0, worse = 0, last = 0;
        in.m_target = 0.0f;
        game( l, 60, 14.0f, [&]()
        {
            for ( const EventS &e : world.events() )
            {
                freezes += e.m_type == EventE::FREEZE;
                iced += e.m_type == EventE::ICED;
                thawed += e.m_type == EventE::THAW;
                // Nothing else gives or takes anybody in the step in which ice breaks.
                if ( e.m_type == EventE::ICED && world.count() != last ) worse++;
            }
            last = world.count();
            float frozen = 99.0f;
            for ( const GateS &g : world.left() ) if ( !g.m_done && g.m_ice > 0.0f && g.m_s > -0.5f ) frozen = std::min( frozen, g.m_s );
            // Stands there from the beginning, or comes only when the ice is before the door.
            in.m_target = stay || frozen < 1.8f ? -ChannelX : 0.0f;
        } );
        check( freezes > 0, "the ice giant freezes nothing" );
        check( worse == 0, "a frozen gate gives something", worse );
        if ( stay ) check( thawed > 2, "the squad's fire frees no gate", thawed );
        else check( iced > 0, "nobody ran into the ice" );
    }

    // Fire: whoever stays in the trail burns, whoever leaves it does not; the crowd in it burns as well.
    int left[2] = {}, burnt = 0, fires = 0;
    for ( int run = 0; run < 2; run++ )
    {
        in.m_target = 0.0f;
        game( stageOf( GiantE::FIRE, 1000000 ), 200, 13.0f, [&]()
        {
            for ( const EventS &e : world.events() ) fires += e.m_type == EventE::FIRE;
            if ( !run ) return;
            // To the place farthest from all the flames.
            auto room = [&]( float x )
            {
                float d = 99.0f;
                for ( const RockS &r : world.rocks() ) d = std::min( d, std::fabs( x - r.m_x ) );
                for ( const FireS &f : world.fires() ) d = std::min( d, std::fabs( x - f.m_x ) );
                return d;
            };
            if ( room( in.m_target ) > 3.9f ) return;
            for ( float x = -7.0f; x <= 7.0f; x += 1.0f ) if ( room( x ) > room( in.m_target ) + 0.5f ) in.m_target = x;
        } );
        left[run] = world.count();
    }
    check( fires > 0, "the fire giant lights nothing" );
    check( left[0] < 180, "somebody who stays in the fire does not burn", left[0] );
    check( left[1] > left[0] + 20 && left[1] >= 190, "somebody who leaves the fire burns", left[1] );
    {
        LevelS   l = stageOf( GiantE::FIRE, 1000000 );
        SegmentS s{ 1200, 1.0f, 0.6f };
        l.m_column.insert( l.m_column.begin(), s );
        l.m_distance = 24.0f;
        in.m_target = 0.0f;
        game( l, 900, 40.0f, []() {} );
        burnt = world.tally().m_burnt;
    }
    check( burnt > 0, "the crowd does not burn in its giant's fire", burnt );
}

/// The march: who goes along, what the ways bring and cost, how it ends.
void suiteMarch()
{
    MarchS m = newMarch( GradeE::NORMAL, 1, 4 );
    check( routesOf( m ).empty(), "a way to choose before the first stage" );
    World world;
    world.start( marchLevel( m, RouteE::COUNT ), {}, 1 );
    check( world.count() == marchStage( 1, 4 ).m_start && !world.squad().trade( TradeE::MEDIC ), "the march begins with somebody else", world.count() );

    // Between two stages: always the quiet way last, two others, never a specialist nobody has room for.
    m.m_stage = 2;
    m.m_pack[0] = { 100, { MaxTrade, 1, 0 } };
    m.m_back = 30;
    for ( unsigned seed = 1; seed <= 200; seed++ )
    {
        m.m_seed = seed;
        const auto r = routesOf( m );
        check( r.size() == 3 && r[2] == RouteE::REST && r[0] != r[1] && r[0] != RouteE::REST && r[1] != RouteE::REST, "wrong ways", seed );
        check( r[0] != RouteE::SNIPER && r[1] != RouteE::SNIPER, "a fifth sharpshooter is offered", seed );
        check( r == routesOf( m ), "the ways change when one looks again", seed );
    }
    // What every way brings and what it costs.
    auto sum = []( const LevelS &l, auto field ) { int n = 0; for ( const SegmentS &s : l.m_column ) n += field( s ); return n; };
    const LevelS quiet = marchLevel( m, RouteE::REST );
    for ( int way = 0; way < Routes; way++ )
    {
        const LevelS l = marchLevel( m, RouteE( way ) );
        world.start( l, {}, 1 );
        const int n = world.count(), heads = sum( l, []( const SegmentS &s ) { return s.m_count; } ) - sum( quiet, []( const SegmentS &s ) { return s.m_count; } );
        const int runners = sum( l, []( const SegmentS &s ) { return s.m_runners; } ) - sum( quiet, []( const SegmentS &s ) { return s.m_runners; } );
        const int shields = sum( l, []( const SegmentS &s ) { return s.m_shields; } ) - sum( quiet, []( const SegmentS &s ) { return s.m_shields; } );
        const int brutes = sum( l, []( const SegmentS &s ) { return s.m_brutes; } ) - sum( quiet, []( const SegmentS &s ) { return s.m_brutes; } );
        const int giants = sum( l, []( const SegmentS &s ) { return s.m_boss > 0; } ) - sum( quiet, []( const SegmentS &s ) { return s.m_boss > 0; } );
        check( n == ( way == int( RouteE::REST ) ? 130 : way == int( RouteE::RECRUITS ) ? 125 : 100 ), "a way brings the wrong number of soldiers", way * 1000 + n );
        check( world.squad().trade( TradeE::SNIPER ) == MaxTrade, "a sharpshooter stayed behind", way );
        check( world.squad().trade( TradeE::FLAMER ) == ( way == int( RouteE::FLAMER ) ? 2 : 1 ), "flamethrowers", way );
        check( world.squad().trade( TradeE::MEDIC ) == ( way == int( RouteE::MEDIC ) ? 1 : 0 ), "medics", way );
        check( ( heads > 0 ) == ( way == int( RouteE::SNIPER ) ), "more enemies on the wrong way", way );
        check( ( runners > 0 ) == ( way == int( RouteE::FLAMER ) ), "runners on the wrong way", way );
        check( ( shields > 0 ) == ( way == int( RouteE::MEDIC ) ), "shields on the wrong way", way );
        check( ( brutes > 0 ) == ( way == int( RouteE::RECRUITS ) ), "brutes on the wrong way", way );
        check( ( giants > 0 ) == ( way == int( RouteE::STRIKE ) ), "a giant on the wrong way", way );
        check( ( world.strikeCharge() > 0.9f ) == ( way == int( RouteE::STRIKE ) ), "a full strike on the wrong way", way );
    }

    // A stage that is won: the survivors go on, two squads share them out; one that is lost ends it.
    for ( int players = 1; players <= 2; players++ )
    {
        MarchS march = newMarch( GradeE::EASY, players, 9 );
        LevelS l = stage();
        l.m_column = { SegmentS{ 30, 1.0f, 0.6f } };
        l.m_distance = 40.0f;
        world.start( l, {}, 3, players );
        world.setCount( 41, 0 );
        if ( players > 1 ) world.setCount( 20, 1 );
        world.hire( TradeE::MEDIC, players - 1 );
        while ( world.state() == StateE::RUNNING && world.time() < 60.0f ) world.step( 1.0f / 60.0f, {}, {} );
        const int all = world.count();
        arrive( march, world );
        check( world.state() == StateE::WON && march.m_stage == 2 && march.m_kills == 30, "the stage does not count", march.m_kills );
        check( march.soldiers() == all && std::abs( march.m_pack[0].m_soldiers - ( players > 1 ? march.m_pack[1].m_soldiers : all ) ) <= 1, "the survivors are not all there", march.soldiers() );
        check( march.m_pack[players - 1].m_trade[int( TradeE::MEDIC )] == 1, "the medic stayed behind" );
        l.m_column = { SegmentS{ 3000, 50.0f, 0.5f } };
        world.start( l, {}, 3, players );
        while ( world.state() == StateE::RUNNING && world.time() < 90.0f ) world.step( 1.0f / 60.0f, {}, {} );
        arrive( march, world );
        check( world.state() == StateE::LOST && march.m_stage == 2 && march.m_fallen > 0, "a lost stage goes on", march.m_stage );
    }

    // From the first to the last stage with a beginner on easy, and with somebody who does nothing.
    TeamS team;
    team.m_skill = SkillE::CASUAL;
    std::vector<MarchS> all;
    for ( int i = 0; i < 8; i++ ) all.push_back( newMarch( GradeE::EASY, 1, unsigned( 40 + i ) ) );
    const size_t begun = all.size();
    for ( int s = 1; s <= Stages; s++ )
    {
        std::vector<MarchS> next;
        for ( const ResultS &r : playStage( all, team ) ) if ( r.m_won ) next.push_back( r.m_march );
        all = next;
    }
    check( all.size() * 8 >= begun * 6, "beginners lose the march on easy", double( all.size() ) );
    for ( const MarchS &one : all ) check( one.m_stage == Stages + 1 && one.soldiers() > 0, "a march without an end", one.m_stage );
    team.m_skill = SkillE::IDLE;
    check( !playStage( { newMarch( GradeE::EASY, 1, 5 ) }, team )[0].m_won, "somebody who does nothing wins a stage" );
}

/// The automatic graphics level against made-up times.
void suiteGovernor()
{
    constexpr float Frame = 1.0f / 60.0f;
    // A card that needs so many seconds for the three levels; with vertical sync every picture takes whole frames.
    auto run = []( const float ( &need )[3], int from, float seconds, int *changes )
    {
        Governor g;
        g.start( from );
        for ( float t = 0.0f; t < seconds; )
        {
            const int   l = g.level();
            const float work = need[l], dt = Frame * std::ceil( work / Frame );
            g.frame( dt, work, Frame );
            if ( g.level() != l ) ( *changes )++;
            t += dt;
        }
        return g.level();
    };
    int changes = 0;
    check( run( { 0.002f, 0.003f, 0.005f }, 2, 120.0f, &changes ) == 2 && changes == 0, "a fast card loses its level", changes );
    changes = 0;
    check( run( { 0.002f, 0.003f, 0.005f }, 0, 60.0f, &changes ) == 2, "a fast card stays low" );
    changes = 0;
    check( run( { 0.006f, 0.011f, 0.024f }, 2, 60.0f, &changes ) == 1 && changes == 1, "a card for the middle level", changes );
    changes = 0;
    check( run( { 0.012f, 0.020f, 0.030f }, 2, 60.0f, &changes ) == 0 && changes == 2, "a weak card", changes );
    // The nasty one: the middle leaves so much room that high looks possible, and high fails. It must not flicker.
    changes = 0;
    run( { 0.004f, 0.007f, 0.020f }, 2, 900.0f, &changes );
    check( changes <= 9, "the level goes up and down", changes );
    // Single hitches change nothing.
    Governor g;
    g.start( 2 );
    for ( int i = 0; i < 6000; i++ ) g.frame( i % 100 == 0 ? 0.2f : Frame, 0.012f, Frame );
    check( g.level() == 2, "hitches lower the level" );
    // Without a clock on the card it still goes down.
    g.start( 2 );
    for ( int i = 0; i < 300; i++ ) g.frame( 2.0f * Frame, 0.0f, Frame );
    check( g.level() < 2, "slow pictures alone do not count" );
}

void suiteCrowd()
{
    for ( int n : { 2, 6, 13 } )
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
                if ( e.m_s > 20.0f && e.m_kind != EnemyE::RUNNER ) check( std::fabs( e.m_x ) <= LaneHalf, "the crowd left its lane", e.m_x );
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
            const auto   all = playAll( l, { skill }, 4 );
            const int    wins = winsOf( all );
            check( wins >= ( g == 0 ? 4 : 3 ), g == 0 ? "a beginner loses on easy, level" : g == 1 ? "a beginner loses on normal, level" : "a practised player loses on hard, level", l.m_number );
            // All three stars must be within reach of a practised player, though not in every game.
            int stars = 0;
            for ( const ResultS &r : g < 2 ? playAll( l, { SkillE::GOOD }, 4 ) : all ) stars |= r.m_stars;
            check( stars == 7, g == 0 ? "a star out of reach on easy, level" : g == 1 ? "a star out of reach on normal, level" : "a star out of reach on hard, level", l.m_number + 0.1 * stars );
        }
        // Two players: a level that one masters is no wall for two.
        check( winsOf( playAll( graded( base, GradeE::NORMAL, 2 ), { SkillE::CASUAL, 2 }, 4 ) ) >= 3, "two beginners lose on normal, level", base.m_number );
        check( !play( graded( base, GradeE::EASY ), { SkillE::IDLE }, 1 ).m_won, "somebody who does nothing wins level", base.m_number );
    }
}

void suiteEndless()
{
    // Alone, with two, and some days' daily runs.
    auto look = []( const LevelS &l, int players, int games )
    {
        TeamS team;
        team.m_players = players;
        team.m_limit = 1500.0f;
        for ( const ResultS &r : playAll( l, team, games ) )
        {
            check( !r.m_won, "the endless mode ended with a victory" );
            check( r.m_time > 150.0f, "the endless mode is over at once", l.m_day + r.m_time );
            check( r.m_time < 1200.0f, "the endless mode never gets hard", l.m_day + r.m_time );
            check( r.m_wave > 5, "hardly a wave", r.m_wave );
        }
    };
    look( graded( endlessLevel(), GradeE::NORMAL ), 1, 4 );
    look( graded( endlessLevel(), GradeE::HARD ), 1, 2 );
    look( graded( endlessLevel(), GradeE::NORMAL, 2 ), 2, 2 );
    for ( int d = 20270101; d <= 20270106; d++ ) look( graded( dailyLevel( d ), GradeE::NORMAL ), 1, 1 );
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
    a.m_stars[0][0] = 7;
    a.m_stars[0][1] = 1;
    a.m_stars[1][2] = 1;
    a.m_endless[1][2] = { 5000, 300, 9 };
    for ( int d = 1; d <= 20; d++ ) a.keepDay( 20270100 + d, 1 + d % 2, { 1000 + d, 60, 4 } );
    check( !a.keepDay( 20270120, 1, { 5, 1, 1 } ) && a.keepDay( 20270120, 1, { 2000, 90, 7 } ), "a day's best" );
    a.m_bestCount[1][2] = 777;
    a.m_upgrade[2] = 2;
    a.m_totalKills = 12345678901LL;
    check( a.save( file ), "the settings cannot be written" );
    SettingsS b;
    check( b.load( file ), "the settings cannot be read" );
    check( b.m_music == 3 && b.m_language == 1 && b.m_grade == 2 && b.m_stars[0][0] == 7 && b.m_stars[1][2] == 1 && b.m_bestCount[1][2] == 777, "the settings changed" );
    check( b.m_upgrade[2] == 2 && b.m_totalKills == 12345678901LL, "the progress changed" );
    check( b.open( 20 ) == 3 && b.starsWon() == 5 && b.starsSpent() == 3 && b.price( 2 ) == 3, "stars and prices" );
    check( b.m_endless[1][2].m_kills == 5000 && b.m_endless[1][2].m_wave == 9 && b.m_endless[0][2].m_kills == 0, "the endless records changed" );
    check( b.m_days.size() == size_t( KeptDays ) && b.day( 20270120, 1 ).m_kills == 2000 && b.day( 20270120, 1 ).m_time == 90 && b.day( 20270119, 2 ).m_wave == 4, "the daily runs changed", double( b.m_days.size() ) );
    check( b.day( 20270101, 2 ).m_kills == 0, "a day long gone is still there" );
    check( germanLocale( "de" ) && germanLocale( "de_DE.UTF-8" ) && germanLocale( "de-AT" ) && germanLocale( "DE" ), "German is not known" );
    check( !germanLocale( "" ) && !germanLocale( "C" ) && !germanLocale( "en_US.UTF-8" ) && !germanLocale( "den" ) && !germanLocale( "nl_DE" ), "taken for German" );
    // A file of version 0.1: its stars, equipment and records stay.
    {
        std::FILE *f = std::fopen( ( file + ".old" ).c_str(), "w" );
        check( f != nullptr, "no file" );
        if ( f )
        {
            std::fputs( "music=0\nsound=2\ngraphics=2\nstars_easy1=3\nstars_normal2=2\nupgrade_start=2\nendless_kills_normal=156337\nendless_time_normal=834\nendless_wave_normal=42\ntotal_kills=99\n", f );
            std::fclose( f );
        }
        SettingsS d;
        check( d.load( file + ".old" ) && d.m_music == 0 && d.m_sound == 2 && d.m_graphics == 2, "an old file's options" );
        check( d.m_stars[0][0] == 7 && d.m_stars[1][1] == 3 && d.starsWon() == 5 && d.m_upgrade[0] == 2, "an old file's stars", d.starsWon() );
        check( d.m_old[1].m_kills == 156337 && d.m_old[1].m_wave == 42 && d.m_endless[0][1].m_kills == 0, "an old file's record" );
        d.save( file + ".old" );
        SettingsS e;
        e.load( file + ".old" );
        check( e.starsWon() == 5 && e.m_old[1].m_kills == 156337, "an old file changes when written again", e.starsWon() );
    }
    a.m_upgrade[0] = 4;   // more than was won
    a.save( file );
    SettingsS c;
    c.load( file );
    check( c.starsSpent() == 0, "equipment nobody paid for" );
    check( !c.load( file + ".none" ), "a file that is not there" );
}

/// Achievements and statistics: what a game adds, what an old file is worth already, the text to pass on.
void suiteDeeds( const std::string &dir )
{
    const std::string file = settingsFolder( dir ) + "/deeds.ini";
    SettingsS         s;
    check( newDeeds( s, s ).empty(), "an achievement out of nothing" );
    // A record of version 0.1 counts at once, and only once.
    s.m_old[1] = { 156337, 834, 42 };
    const std::vector<DeedE> old = newDeeds( s, s );
    check( old.size() == 2 && old[0] == DeedE::WAVES && old[1] == DeedE::FAR, "wave 42 of an old file", double( old.size() ) );
    check( newDeeds( s, s ).empty(), "an achievement twice" );
    // Every achievement has a name, a text in both languages and a goal its own value reaches.
    const int before = g_language;
    for ( int d = 0; d < Deeds; d++ )
    {
        const DeedE deed = DeedE( d );
        check( deedGoal( deed ) > 0 && deedValue( deed, SettingsS{} ) == 0 && !deedDone( deed, SettingsS{} ), "an achievement without a goal", d );
        g_language = 0;
        const std::string name = deedName( deed ), text = deedText( deed );
        g_language = 1;
        check( !name.empty() && !text.empty() && name != deedName( deed ) && text != deedText( deed ), "an achievement without a translation", d );
        for ( int e = 0; e < d; e++ ) check( std::string( deedName( deed ) ) != deedName( DeedE( e ) ), "two achievements of the same name", d );
    }
    g_language = before;
    {
        // Everything done: all of them, none left out.
        SettingsS all;
        for ( auto &l : all.m_stars ) for ( int &g : l ) g = 7;
        for ( long long &v : all.m_stat ) v = 2000000;
        all.m_totalKills = 2000000;
        all.m_marches[0][2] = { Stages, 100, 1000 };
        SettingsS none;
        const int won = int( newDeeds( none, all ).size() );
        check( won == Deeds, "an achievement nobody can win", won );
    }
    // A real game: the world's numbers arrive in the statistics.
    {
        World  world;
        Bot    bot( SkillE::GOOD, 3 );
        world.start( graded( campaign()[5], GradeE::EASY ), {}, 9 );
        while ( world.state() == StateE::RUNNING && world.time() < 400.0f )
        {
            world.step( 1.0f / 60.0f, bot.play( world, 1.0f / 60.0f ) );
            world.events().clear();
        }
        check( world.state() == StateE::WON, "the test's game is lost" );
        SettingsS g;
        addGame( g, world );
        const TallyS &t = world.tally();
        check( g.m_stat[int( StatE::GAMES )] == 1 && g.m_stat[int( StatE::WINS )] == 1 && g.m_totalKills == world.kills() && world.kills() > 100, "a game's kills", double( g.m_totalKills ) );
        check( g.m_stat[int( StatE::BARRIERS )] == t.m_barriers && t.m_barriers > 0 && g.m_stat[int( StatE::GATES )] == t.m_gates && t.m_gates > 0, "a game's barriers and gates", t.m_gates );
        check( g.m_stat[int( StatE::BEST_SQUAD )] == world.best() && g.m_stat[int( StatE::FALLEN )] == t.m_fallen, "a game's soldiers", world.best() );
        check( g.m_stat[int( StatE::HANDMADE )] == ( t.m_strikes == 0 ? 1 : 0 ) && g.m_stat[int( StatE::CLEAN )] == ( t.m_fallen == 0 ? 1 : 0 ), "a victory without help" );
        addGame( g, world );
        check( g.m_stat[int( StatE::GAMES )] == 2 && g.m_totalKills == 2 * world.kills() && g.m_stat[int( StatE::BEST_SQUAD )] == world.best(), "sums and maxima", double( g.m_totalKills ) );
        g.m_deeds[3] = 1;
        check( g.save( file ), "the statistics cannot be written" );
        SettingsS h;
        h.load( file );
        bool same = h.m_totalKills == g.m_totalKills;
        for ( int i = 0; i < Stats; i++ ) same = same && h.m_stat[i] == g.m_stat[i];
        for ( int i = 0; i < MaxDeeds; i++ ) same = same && h.m_deeds[i] == g.m_deeds[i];
        check( same, "the statistics changed on their way through the file" );
        check( statLines( h ).size() == 20, "lines of the statistics", double( statLines( h ).size() ) );
    }
    // The text of the daily run.
    g_language = 0;
    const std::string text = dailyText( 20261230, { 2345, 221, 14 }, 1 ), two = dailyText( 20261230, { 2345, 221, 14 }, 2 );
    check( text.rfind( "Ad Infantry 30.12.2026: Welle 14\n2.345 Gegner in 3:41  (", 0 ) == 0 && text.back() == ')', "the daily run's text" );
    check( two.find( "Welle 14 zu zweit\n" ) != std::string::npos, "the daily run's text for two" );
    g_language = before;
}

/// A march in the settings.
void suiteMarchFile( const std::string &dir )
{
    const std::string file = settingsFolder( dir ) + "/march.ini";
    SettingsS         a;
    MarchS           &m = a.m_march = newMarch( GradeE::HARD, 2, 4000000123u );
    m.m_stage = 3;
    m.m_pack[0] = { 400, { 1, 0, 2 } };
    m.m_pack[1] = { 399, { 0, 1, 0 } };
    m.m_route = RouteE::MEDIC;
    m.m_back = 55;
    m.m_fallen = 91;
    m.m_kills = 12000;
    m.m_time = 333;
    check( a.keepMarch( m ), "the first march is a record" );
    MarchS less = m;
    less.m_stage = 2;
    check( !a.keepMarch( less ), "a shorter march beats a longer one" );
    a.save( file );
    SettingsS b;
    b.load( file );
    const MarchS &n = b.m_march;
    check( n.m_stage == 3 && n.m_grade == GradeE::HARD && n.m_players == 2 && n.m_seed == 4000000123u && n.m_route == RouteE::MEDIC && n.m_back == 55 && n.m_fallen == 91 && n.m_kills == 12000 && n.m_time == 333, "the march changed" );
    check( n.m_pack[0].m_soldiers == 400 && n.m_pack[1].m_soldiers == 399 && n.m_pack[0].m_trade[2] == 2 && n.m_pack[1].m_trade[1] == 1, "the march's squads changed" );
    check( b.m_marches[1][2].m_stages == 2 && b.m_marches[1][2].m_kills == 12000, "the march's record changed", b.m_marches[1][2].m_stages );
    // Nonsense in the file: no march rather than a broken one.
    for ( const char *bad : { "march_now_stage=9", "march_now_stage=3\nmarch_now_players=7", "march_now_stage=3\nmarch_now_grade=5", "march_now_stage=3\nmarch_now_players=1\nmarch_now_soldiers1=-4" } )
    {
        std::FILE *f = std::fopen( file.c_str(), "w" );
        if ( f )
        {
            std::fprintf( f, "%s\n", bad );
            std::fclose( f );
        }
        SettingsS c;
        c.load( file );
        check( c.m_march.m_stage == 0, "a broken march is taken" );
    }
}

/// The hardest factor on the hit points a player still masters in most of the games, searched from a guess on.
float hardest( LevelS l, const TeamS &team, int seeds, float guess )
{
    auto works = [&]( float hard )
    {
        l.m_hard = hard;
        return winsOf( playAll( l, team, seeds ) ) * 6 >= seeds * 5;
    };
    float low = guess, high = guess;
    if ( works( guess ) ) while ( high < 60.0f && works( high *= 1.5f ) ) low = high;
    else while ( low > 0.3f && !works( low /= 1.5f ) ) high = low;
    for ( int i = 0; i < 2; i++ )
    {
        const float middle = std::sqrt( low * high );
        ( works( middle ) ? low : high ) = middle;
    }
    return low;
}

} // namespace

int printTune( int only, int seeds )
{
    for ( const LevelS &l : campaign() )
    {
        if ( only && l.m_number != only ) continue;
        const float good = hardest( l, { SkillE::GOOD }, seeds, l.m_goodLimit ), casual = hardest( l, { SkillE::CASUAL }, seeds, l.m_casualLimit );
        const float good2 = hardest( l, { SkillE::GOOD, 2 }, seeds, good * l.m_duo ), casual2 = hardest( l, { SkillE::CASUAL, 2 }, seeds, casual * l.m_duo );
        const float duo = std::min( std::max( std::min( good2 / good, casual2 / casual ), 1.0f ), 4.0f );
        std::printf( "%2d %-20s casual %5.2f  good %5.2f  duo %4.2f  (in use %5.2f %5.2f %4.2f; duo of both x%.2f x%.2f)\n", l.m_number, l.m_en, casual, good, duo,
                     l.m_casualLimit, l.m_goodLimit, l.m_duo, casual2 / casual, good2 / good );
        std::fflush( stdout );
    }
    return 0;
}

int tuneMarch( int players, int grade, int games )
{
    static const char *const Names[Grades] = { "easy", "normal", "hard" };
    for ( int g = 0; g < Grades; g++ )
    {
        if ( grade >= 0 && g != grade ) continue;
        // Nine of ten who come to a stage shall master it: beginners on normal, practised players on hard.
        TeamS team;
        team.m_skill = g == 2 ? SkillE::GOOD : SkillE::CASUAL;
        team.m_players = players;
        const float         wanted = g == 0 ? 0.97f : 0.89f, slack = g == 0 ? 0.8f : 1.0f;
        std::vector<MarchS> all;
        for ( int i = 0; i < games; i++ ) all.push_back( newMarch( GradeE( g ), players, unsigned( 1000 + 17 * i ) ) );
        std::printf( "%d players, %s:", players, Names[g] );
        for ( int stage = 1; stage <= Stages; stage++ )
        {
            float &hard = marchHard( players, GradeE( g ), stage );
            auto   works = [&]( float h )
            {
                hard = h;
                return float( winsOf( playStage( all, team ) ) ) >= wanted * float( games );
            };
            // From the last measured value on, so little is to be searched.
            const float guess = hard / slack;
            float       low = guess, high = guess;
            if ( works( guess ) ) while ( high < 90.0f && works( high *= 1.4f ) ) low = high;
            else while ( low > 0.1f && !works( low /= 1.4f ) ) high = low;
            for ( int i = 0; i < 3; i++ )
            {
                const float middle = std::sqrt( low * high );
                ( works( middle ) ? low : high ) = middle;
            }
            hard = slack * low;
            std::vector<MarchS> next;
            std::vector<int>    counts, fallen;
            for ( const ResultS &r : playStage( all, team ) )
            {
                if ( !r.m_won ) continue;
                next.push_back( r.m_march );
                counts.push_back( r.m_count );
                fallen.push_back( r.m_tally.m_fallen );
            }
            std::printf( " %.2ff,", hard );
            std::fprintf( stderr, "  stage %d: %d of %d, %d left (%d .. %d), fallen %d %d %d\n", stage, int( next.size() ), games, quantile( counts ), quantile( counts, 0.1f ), quantile( counts, 0.9f ),
                          quantile( fallen, 0.2f ), quantile( fallen ), quantile( fallen, 0.8f ) );
            if ( next.empty() ) return 1;
            // Those who were lost are made up for by others who came through, so the next stage is measured as well.
            for ( size_t i = 0; int( next.size() ) < games; i++ )
            {
                next.push_back( next[i] );
                next.back().m_seed += 5000u + unsigned( i );
            }
            all = next;
        }
        std::printf( "\n" );
        std::fflush( stdout );
    }
    return 0;
}

int printMarch( int players, int games )
{
    static const char *const Names[Grades] = { "easy", "normal", "hard" };
    static const char *const Ways[Routes + 1] = { "rest", "sniper", "flamer", "medic", "recruits", "strike", "by choice" };
    std::printf( "players grade  who    way       | all five | came through each stage | soldiers at the end (10 50 90%%) | fallen (10 50 90%%) | minutes\n" );
    for ( int g = 0; g < Grades; g++ )
    {
        for ( SkillE skill : { SkillE::CASUAL, SkillE::GOOD } )
        {
            // The single ways only where they are compared: a beginner on normal.
            for ( int way = g == 1 && skill == SkillE::CASUAL && players == 1 ? 0 : Routes; way <= Routes; way++ )
            {
                TeamS team;
                team.m_skill = skill;
                team.m_players = players;
                std::vector<MarchS> all;
                for ( int i = 0; i < games; i++ ) all.push_back( newMarch( GradeE( g ), players, unsigned( 777 + 13 * i ) ) );
                std::vector<int> counts, fallen, times;
                int              through[Stages] = {};
                for ( int stage = 1; stage <= Stages && !all.empty(); stage++ )
                {
                    std::vector<MarchS> next;
                    for ( const ResultS &r : playStage( all, team, RouteE( way ) ) )
                    {
                        if ( !r.m_won ) continue;
                        next.push_back( r.m_march );
                        through[stage - 1]++;
                        if ( stage < Stages ) continue;
                        counts.push_back( r.m_march.soldiers() );
                        fallen.push_back( r.m_march.m_fallen );
                        times.push_back( r.m_march.m_time );
                    }
                    all = next;
                }
                std::printf( "%d       %-6s %-6s %-9s | %3d of %d | %3d %3d %3d %3d %3d | %6d %6d %6d | %5d %5d %5d | %.1f\n", players, Names[g], skill == SkillE::GOOD ? "good" : "casual", Ways[way], through[Stages - 1], games,
                             through[0], through[1], through[2], through[3], through[4], quantile( counts, 0.1f ), quantile( counts ), quantile( counts, 0.9f ), quantile( fallen, 0.1f ), quantile( fallen ),
                             quantile( fallen, 0.9f ), float( quantile( times ) ) / 60.0f );
                std::fflush( stdout );
            }
        }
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
    run( "news", suiteNews );
    run( "giants", suiteGiants );
    run( "march", suiteMarch );
    run( "crowd", suiteCrowd );
    run( "governor", suiteGovernor );
    run( "rates", suiteRates );
    // The campaign in five parts, so they can run beside each other.
    for ( int part = 1; part <= 5; part++ )
    {
        const std::string name = "campaign" + std::to_string( part );
        run( name.c_str(), [part]() { suiteCampaign( 4 * part - 3, 4 * part ); } );
    }
    run( "endless", suiteEndless );
    run( "settings", [&settingsDir]()
    {
        suiteSettings( settingsDir );
        suiteMarchFile( settingsDir );
    } );
    run( "deeds", [&settingsDir]() { suiteDeeds( settingsDir ); } );
    if ( !any )
    {
        std::printf( "no suite named %s\n", suite.c_str() );
        return 2;
    }
    return g_bad ? 1 : 0;
}

int printPar( int only, int seeds )
{
    static const char *const Tasks[] = { "time", "size", "barriers", "barrels", "giant", "no strike", "runners", "blast" };
    static const char *const Names[Grades] = { "easy", "normal", "hard" };
    std::printf( " level                grade  | good: won left fallen(20 50 80%%) time front task      (20 50 80%%) stars | casual: won left fallen(20 50 80%%) time task(20 50 80%%) stars | crowd ms/step worst\n" );
    std::vector<LevelS> levels = campaign();
    levels.push_back( endlessLevel() );
    levels.back().m_number = int( levels.size() );
    levels.push_back( dailyLevel( 20270103 ) );
    levels.back().m_number = int( levels.size() );
    for ( const LevelS &base : levels )
    {
        if ( only && base.m_number != only ) continue;
        for ( int g = 0; g < Grades; g++ )
        {
            const LevelS l = graded( base, GradeE( g ) );
            size_t       crowd = 0;
            double       ms = 0.0, worst = 0.0;
            for ( SkillE skill : { SkillE::GOOD, SkillE::CASUAL } )
            {
                std::vector<int> counts, fallen, task;
                int              wins = 0, stars[3] = {};
                float            time = 0.0f, scare = 0.0f;
                for ( const ResultS &r : playAll( l, { skill, 1, {}, 1800.0f }, seeds ) )
                {
                    time += r.m_time / float( seeds );
                    scare += r.m_scare / float( seeds );
                    crowd = std::max( crowd, r.m_crowd );
                    ms = std::max( ms, r.m_ms );
                    worst = std::max( worst, r.m_worst );
                    if ( !r.m_won && !l.m_endless ) continue;
                    wins += r.m_won ? 1 : 0;
                    counts.push_back( l.m_endless ? r.m_wave : r.m_count );
                    fallen.push_back( r.m_tally.m_fallen );
                    task.push_back( l.m_endless ? r.m_kills : r.m_progress );
                    for ( int i = 0; i < 3; i++ ) stars[i] += r.m_stars >> i & 1;
                }
                if ( skill == SkillE::GOOD ) std::printf( "%2d %-19s %-6s |", l.m_number, l.m_en, Names[g] );
                std::printf( " %2d %6d %5d %5d %5d %4.0fs", wins, quantile( counts ), quantile( fallen, 0.2f ), quantile( fallen ), quantile( fallen, 0.8f ), time );
                if ( skill == SkillE::GOOD ) std::printf( " %5.1f %-9s", scare, l.m_endless ? "kills" : Tasks[int( l.m_task.m_type )] );
                std::printf( " %5d %5d %5d  %d/%d |", quantile( task, 0.2f ), quantile( task ), quantile( task, 0.8f ), stars[1], stars[2] );
            }
            std::printf( " %6d %5.2f %5.1f\n", int( crowd ), ms, worst );
            std::fflush( stdout );
        }
    }
    return 0;
}

} // namespace adinfantry
