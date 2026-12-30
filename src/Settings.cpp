/**
 * @file Settings.cpp
 * @brief Reading and writing the options and the progress; see Settings.h.
 * @author Rene Weller
 */
#include "Settings.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

namespace headcount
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
    f( "graphics", s.m_graphics, 0, 2 );
    f( "fullscreen", s.m_fullscreen, -1, 1 );
    f( "fps", s.m_fps, 0, 1 );
    f( "shake", s.m_shake, 0, 1 );
    f( "rumble", s.m_rumble, 0, 1 );
    f( "grade", s.m_grade, 0, Grades - 1 );
    static const char *const GradeNames[Grades] = { "easy", "normal", "hard" };
    for ( int g = 0; g < Grades; g++ )
    {
        const std::string name = GradeNames[g];
        f( "endless_kills_" + name, s.m_endlessKills[g], 0, 2000000000 );
        f( "endless_time_" + name, s.m_endlessTime[g], 0, 2000000000 );
        f( "endless_wave_" + name, s.m_endlessWave[g], 0, 2000000000 );
        for ( int i = 0; i < MaxLevels; i++ )
        {
            f( "stars_" + name + std::to_string( i + 1 ), s.m_stars[i][g], 0, 3 );
            f( "best_" + name + std::to_string( i + 1 ), s.m_bestCount[i][g], 0, 2000000000 );
        }
    }
    static const char *const Names[Upgrades] = { "start", "rate", "pierce", "strike", "crowbar" };
    for ( int i = 0; i < Upgrades; i++ ) f( std::string( "upgrade_" ) + Names[i], s.m_upgrade[i], 0, UpgradeMax );
}

} // namespace

int SettingsS::starsWon() const
{
    int sum = 0;
    for ( const auto &s : m_stars ) sum += std::max( { s[0], s[1], s[2] } ) + ( s[2] > 0 ? 1 : 0 );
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
    if ( values.count( "total_kills" ) ) m_totalKills = std::max( 0LL, values["total_kills"] );
    // More spent than won (an edited file): the equipment goes back.
    if ( starsSpent() > starsWon() ) std::fill( std::begin( m_upgrade ), std::end( m_upgrade ), 0 );
    return true;
}

bool SettingsS::save( const std::string &file ) const
{
    std::ostringstream out;
    out << "# Headcount " << HEADCOUNT_VERSION << "\n";
    eachNumber( *this, [&out]( const std::string &key, const int &v, int, int )
    {
        if ( v != 0 || ( key.rfind( "stars", 0 ) != 0 && key.rfind( "best", 0 ) != 0 ) ) out << key << "=" << v << "\n";
    } );
    out << "total_kills=" << m_totalKills << "\n";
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
    if ( dir.empty() && std::getenv( "HEADCOUNT_SETTINGS_DIR" ) ) dir = std::getenv( "HEADCOUNT_SETTINGS_DIR" );
    if ( dir.empty() )
    {
#ifdef _WIN32
        wchar_t     *appdata = _wgetenv( L"APPDATA" );
        const auto   base = appdata ? std::filesystem::path( appdata ) : std::filesystem::path( "." );
        const auto   u8 = ( base / "Headcount" ).u8string();
        dir.assign( u8.begin(), u8.end() );
#else
        const char *config = std::getenv( "XDG_CONFIG_HOME" );
        const char *home = std::getenv( "HOME" );
        dir = config && *config ? std::string( config ) + "/headcount" : std::string( home ? home : "." ) + "/.config/headcount";
#endif
    }
    std::error_code ec;
    std::filesystem::create_directories( pathOf( dir ), ec );
    return dir;
}

} // namespace headcount
