/**
 * @file Settings.cpp
 * @brief Reading and writing the options and the progress; see Settings.h.
 * @author Rene Weller
 */
#include "Settings.h"

#include "Platform.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace adinfantry
{

namespace
{

/// @return a path from UTF-8 text
std::filesystem::path pathOf( const std::string &text )
{
    return std::filesystem::path( std::u8string( text.begin(), text.end() ) );
}

/**
 * @brief Calls f( key, value, lowest, highest ) for every number of the file, for reading and writing alike.
 * @param[in,out] s the settings
 * @param[in] f the function
 */
template <typename S, typename F>
void eachNumber( S &s, F f )
{
    f( "music", s.m_music, 0, 10 );
    f( "sound", s.m_sound, 0, 10 );
    f( "language", s.m_language, 0, 1 );
    f( "graphics", s.m_graphics, 0, 3 );
    f( "graphics_auto", s.m_auto, 0, 2 );
    f( "fullscreen", s.m_fullscreen, -1, 1 );
    f( "fps", s.m_fps, 0, 1 );
    f( "shake", s.m_shake, 0, 1 );
    f( "rumble", s.m_rumble, 0, 1 );
    f( "grade", s.m_grade, 0, Grades - 1 );
    f( "players", s.m_players, 1, MaxPlayers );
    constexpr int Most = 2000000000;
    static const char *const GradeNames[Grades] = { "easy", "normal", "hard" };
    for ( int g = 0; g < Grades; g++ )
    {
        const std::string name = GradeNames[g];
        f( "endless_kills_" + name, s.m_old[g].m_kills, 0, Most );
        f( "endless_time_" + name, s.m_old[g].m_time, 0, Most );
        f( "endless_wave_" + name, s.m_old[g].m_wave, 0, Most );
        for ( int p = 0; p < MaxPlayers; p++ )
        {
            const std::string run = ( p ? "duo_" : "solo_" ) + name;
            f( run + "_kills", s.m_endless[p][g].m_kills, 0, Most );
            f( run + "_time", s.m_endless[p][g].m_time, 0, Most );
            f( run + "_wave", s.m_endless[p][g].m_wave, 0, Most );
        }
        for ( int i = 0; i < MaxLevels; i++ )
        {
            f( "tasks_" + name + std::to_string( i + 1 ), s.m_stars[i][g], 0, 7 );
            f( "best_" + name + std::to_string( i + 1 ), s.m_bestCount[i][g], 0, Most );
        }
    }
    for ( int g = 0; g < Grades; g++ )
    {
        for ( int p = 0; p < MaxPlayers; p++ )
        {
            const std::string best = std::string( "march_" ) + ( p ? "duo_" : "solo_" ) + GradeNames[g];
            f( best + "_stages", s.m_marches[p][g].m_stages, 0, Stages );
            f( best + "_soldiers", s.m_marches[p][g].m_soldiers, 0, Most );
            f( best + "_kills", s.m_marches[p][g].m_kills, 0, Most );
        }
    }
    for ( int i = 0; i < MaxDeeds; i++ ) f( "done_" + std::to_string( i + 1 ), s.m_deeds[i], 0, 1 );
    static const char *const Names[Upgrades] = { "start", "rate", "pierce", "strike", "crowbar" };
    for ( int i = 0; i < Upgrades; i++ ) f( std::string( "upgrade_" ) + Names[i], s.m_upgrade[i], 0, UpgradeMax );
}

const char *const StatNames[Stats] = { "games", "time", "wins", "gates", "barriers", "barrels", "powdered", "strikes", "fallen", "saved", "thawed", "burnt", "stone_giants", "sand_giants", "ice_giants", "fire_giants",
                                       "days", "clean", "handmade", "duo", "best_squad", "best_blast", "best_wave", "best_crew" };

/// The march that waits: f( key, value ) for each of its numbers.
template <typename M, typename F>
void eachMarch( M &m, F f )
{
    f( "stage", m.m_stage );
    f( "players", m.m_players );
    f( "back", m.m_back );
    f( "fallen", m.m_fallen );
    f( "kills", m.m_kills );
    f( "time", m.m_time );
    for ( int p = 0; p < MaxPlayers; p++ )
    {
        const std::string squad = "squad" + std::to_string( p + 1 );
        f( squad, m.m_pack[p].m_soldiers );
        for ( int t = 0; t < Trades; t++ ) f( squad + "_trade" + std::to_string( t + 1 ), m.m_pack[p].m_trade[t] );
    }
}

} // namespace

int SettingsS::starsWon() const
{
    int sum = 0;
    for ( const auto &s : m_stars ) sum += countStars( s[0] | s[1] | s[2] ) + ( s[2] ? 1 : 0 );
    return sum;
}

int SettingsS::starsSpent() const
{
    int sum = 0;
    for ( int u : m_upgrade ) sum += u * ( u + 1 ) / 2;
    return sum;
}

int SettingsS::price( int upgrade ) const
{
    return m_upgrade[upgrade] >= UpgradeMax ? 0 : m_upgrade[upgrade] + 1;
}

int SettingsS::open( int levels ) const
{
    int n = 1;
    while ( n < levels && m_stars[n - 1][0] + m_stars[n - 1][1] + m_stars[n - 1][2] > 0 ) n++;
    return n;
}

RunS SettingsS::day( int day, int players ) const
{
    for ( const DayS &d : m_days ) if ( d.m_day == day ) return d.m_best[players - 1];
    return {};
}

bool SettingsS::keepDay( int day, int players, const RunS &run )
{
    auto it = std::find_if( m_days.begin(), m_days.end(), [day]( const DayS &d ) { return d.m_day == day; } );
    if ( it == m_days.end() )
    {
        DayS d;
        d.m_day = day;
        m_days.push_back( d );
        std::sort( m_days.begin(), m_days.end(), []( const DayS &a, const DayS &b ) { return a.m_day > b.m_day; } );
        it = std::find_if( m_days.begin(), m_days.end(), [day]( const DayS &d ) { return d.m_day == day; } );
    }
    RunS      &best = it->m_best[players - 1];
    const bool better = run.m_kills > best.m_kills;
    if ( better ) best = run;
    if ( m_days.size() > size_t( KeptDays ) ) m_days.resize( size_t( KeptDays ) );
    return better;
}

bool SettingsS::keepMarch( const MarchS &march )
{
    MarchBestS now;
    now.m_stages = std::min( march.m_stage - 1, Stages );
    now.m_soldiers = march.soldiers();
    now.m_kills = march.m_kills;
    MarchBestS &best = m_marches[march.m_players - 1][int( march.m_grade )];
    const bool  better = now.m_stages > best.m_stages || ( now.m_stages == best.m_stages && ( now.m_soldiers > best.m_soldiers || ( now.m_soldiers == best.m_soldiers && now.m_kills > best.m_kills ) ) );
    if ( better ) best = now;
    return better;
}

UpgradesS SettingsS::upgrades() const
{
    UpgradesS u;
    u.m_start = m_upgrade[0];
    u.m_rate = m_upgrade[1];
    u.m_pierce = m_upgrade[2];
    u.m_strike = m_upgrade[3];
    u.m_crowbar = m_upgrade[4];
    return u;
}

bool SettingsS::load( const std::string &file )
{
    std::ifstream in( pathOf( file ) );
    if ( !in ) return false;
    std::map<std::string, long long> values;
    std::string                      line;
    while ( std::getline( in, line ) )
    {
        const size_t eq = line.find( '=' );
        if ( eq == std::string::npos ) continue;
        char           *end = nullptr;
        const long long v = std::strtoll( line.c_str() + eq + 1, &end, 10 );
        if ( end != line.c_str() + eq + 1 ) values[line.substr( 0, eq )] = v;
    }
    eachNumber( *this, [&values]( const std::string &key, int &v, int low, int high )
    {
        const auto it = values.find( key );
        if ( it != values.end() ) v = int( std::min<long long>( std::max<long long>( it->second, low ), high ) );
    } );
    // Version 0.1 counted one to three stars for a victory without tasks.
    static const char *const GradeNames[Grades] = { "easy", "normal", "hard" };
    for ( int g = 0; g < Grades; g++ )
    {
        for ( int i = 0; i < MaxLevels; i++ )
        {
            const auto it = values.find( std::string( "stars_" ) + GradeNames[g] + std::to_string( i + 1 ) );
            if ( it != values.end() ) m_stars[i][g] |= ( 1 << std::min( std::max( int( it->second ), 0 ), 3 ) ) - 1;
        }
    }
    // The daily runs: day_20261230_solo_kills and so on.
    m_days.clear();
    for ( const auto &[key, value] : std::map<std::string, long long>( values ) )
    {
        int  day = 0;
        char who[8] = {}, what[8] = {};
        if ( std::sscanf( key.c_str(), "day_%8d_%7[a-z]_%7[a-z]", &day, who, what ) != 3 || std::string( what ) != "kills" ) continue;
        const std::string head = key.substr( 0, key.size() - 5 );
        const int         most = 2000000000;
        RunS              r;
        r.m_kills = int( std::min<long long>( value, most ) );
        r.m_time = int( std::min<long long>( values[head + "time"], most ) );
        r.m_wave = int( std::min<long long>( values[head + "wave"], most ) );
        if ( day > 20000000 && r.m_kills > 0 ) keepDay( day, std::string( who ) == "duo" ? 2 : 1, r );
    }
    if ( values.count( "total_kills" ) ) m_totalKills = std::max( 0LL, values["total_kills"] );
    for ( int i = 0; i < Stats; i++ )
    {
        const auto it = values.find( std::string( "stat_" ) + StatNames[i] );
        if ( it != values.end() ) m_stat[i] = std::min( std::max( 0LL, it->second ), 1000000000000000LL );
    }
    // The march that waits; one that makes no sense is none.
    MarchS m;
    eachMarch( m, [&values]( const std::string &key, int &v )
    {
        const auto it = values.find( "march_now_" + key );
        if ( it != values.end() ) v = int( std::min( std::max( it->second, 0LL ), 2000000000LL ) );
    } );
    const long long grade = values.count( "march_now_grade" ) ? values["march_now_grade"] : -1, route = values.count( "march_now_route" ) ? values["march_now_route"] : -1;
    m.m_grade = GradeE( std::min( std::max( grade, 0LL ), (long long)Grades - 1 ) );
    m.m_route = RouteE( std::min( std::max( route, 0LL ), (long long)Routes ) );
    m.m_seed = unsigned( values.count( "march_now_seed" ) ? values["march_now_seed"] : 1 );
    for ( PackS &p : m.m_pack ) for ( int &t : p.m_trade ) t = std::min( t, MaxTrade );
    bool good = m.m_stage >= 1 && m.m_stage <= Stages && m.m_players >= 1 && m.m_players <= MaxPlayers && grade >= 0;
    for ( int p = 0; p < m.m_players && good && m.m_stage > 1; p++ ) good = m.m_pack[p].m_soldiers > 0;
    if ( good ) m_march = m;
    // More spent than won (an edited file): the equipment goes back.
    if ( starsSpent() > starsWon() ) std::fill( std::begin( m_upgrade ), std::end( m_upgrade ), 0 );
    return true;
}

bool SettingsS::save( const std::string &file ) const
{
    std::ostringstream out;
    out << "# Ad Infantry " << ADINFANTRY_VERSION << "\n";
    eachNumber( *this, [&out]( const std::string &key, const int &v, int, int )
    {
        if ( v != 0 || ( key.rfind( "tasks", 0 ) != 0 && key.rfind( "best", 0 ) != 0 && key.rfind( "march", 0 ) != 0 && key.rfind( "done", 0 ) != 0 ) ) out << key << "=" << v << "\n";
    } );
    for ( const DayS &d : m_days )
    {
        for ( int p = 0; p < MaxPlayers; p++ )
        {
            if ( d.m_best[p].m_kills == 0 ) continue;
            const std::string head = "day_" + std::to_string( d.m_day ) + ( p ? "_duo_" : "_solo_" );
            out << head << "kills=" << d.m_best[p].m_kills << "\n" << head << "time=" << d.m_best[p].m_time << "\n" << head << "wave=" << d.m_best[p].m_wave << "\n";
        }
    }
    out << "total_kills=" << m_totalKills << "\n";
    for ( int i = 0; i < Stats; i++ ) if ( m_stat[i] ) out << "stat_" << StatNames[i] << "=" << m_stat[i] << "\n";
    if ( m_march.m_stage > 0 )
    {
        eachMarch( m_march, [&out]( const std::string &key, const int &v ) { out << "march_now_" << key << "=" << v << "\n"; } );
        out << "march_now_grade=" << int( m_march.m_grade ) << "\nmarch_now_route=" << int( m_march.m_route ) << "\nmarch_now_seed=" << m_march.m_seed << "\n";
    }
    const std::filesystem::path path = pathOf( file ), fresh = pathOf( file + ".new" );
    {
        std::ofstream f( fresh, std::ios::binary );
        f << out.str();
        if ( !f.good() ) return false;
    }
    std::error_code ec;
    std::filesystem::rename( fresh, path, ec );
    return !ec;
}

std::string settingsFolder( const std::string &given )
{
    std::string dir = given;
    if ( dir.empty() && std::getenv( "ADINFANTRY_SETTINGS_DIR" ) ) dir = std::getenv( "ADINFANTRY_SETTINGS_DIR" );
    if ( dir.empty() ) dir = appFolder();   // Android's place for it
    if ( dir.empty() )
    {
#ifdef _WIN32
        wchar_t     *appdata = _wgetenv( L"APPDATA" );
        const auto   base = appdata ? std::filesystem::path( appdata ) : std::filesystem::path( "." );
        const auto   u8 = ( base / "AdInfantry" ).u8string();
        dir.assign( u8.begin(), u8.end() );
#else
        const char *config = std::getenv( "XDG_CONFIG_HOME" );
        const char *home = std::getenv( "HOME" );
        dir = config && *config ? std::string( config ) + "/adinfantry" : std::string( home ? home : "." ) + "/.config/adinfantry";
#endif
    }
    std::error_code ec;
    std::filesystem::create_directories( pathOf( dir ), ec );
    return dir;
}

} // namespace adinfantry
