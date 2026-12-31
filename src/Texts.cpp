/**
 * @file Texts.cpp
 * @brief Names, tasks and the cards' pictures; see Texts.h.
 * @author Rene Weller
 */
#include "Texts.h"

#include "Lang.h"
#include "Ui.h"

#include <cmath>
#include <cstdio>
#include <ctime>

namespace adinfantry
{

const char *gradeName( int g )
{
    return g == 0 ? L( "Leicht", "Easy" ) : g == 1 ? L( "Normal", "Normal" ) : L( "Schwer", "Hard" );
}

Color gradeColor( int g )
{
    return g == 0 ? Green : g == 1 ? Blue : Red;
}

const char *themeName( ThemeE t )
{
    switch ( t )
    {
    case ThemeE::CANYON: return L( "Schlucht", "Canyon" );
    case ThemeE::DESERT: return L( "Wüste", "Desert" );
    case ThemeE::GLACIER: return L( "Gletscher", "Glacier" );
    default: return L( "Glut", "Embers" );
    }
}

Color themeColor( ThemeE t )
{
    switch ( t )
    {
    case ThemeE::CANYON: return { 128, 134, 150, 255 };
    case ThemeE::DESERT: return { 206, 142, 70, 255 };
    case ThemeE::GLACIER: return { 96, 162, 220, 255 };
    default: return { 176, 60, 40, 255 };
    }
}

const char *giantName( GiantE giant )
{
    switch ( giant )
    {
    case GiantE::STONE: return L( "Steinriese", "Stone giant" );
    case GiantE::SAND: return L( "Sandriese", "Sand giant" );
    case GiantE::ICE: return L( "Eisriese", "Ice giant" );
    default: return L( "Feuerriese", "Fire giant" );
    }
}

const char *giantText( GiantE giant )
{
    switch ( giant )
    {
    case GiantE::STONE: return L( "Er wirft Felsen: raus aus dem roten Kreis!", "He throws rocks: get out of the red circle!" );
    case GiantE::SAND: return L( "Er taucht ab: Unten trifft ihn nichts. Der Sandhügel zeigt, wo er hochkommt.", "He dives: nothing hits him below. The mound of sand shows where he comes up." );
    case GiantE::ICE: return L( "Er friert Tore ein. Schieß das Eis herunter, sonst bringen sie nichts!", "He freezes gates. Shoot the ice off or they bring nothing!" );
    default: return L( "Er legt eine Feuerspur: zur Seite! Auch die Roten verbrennen darin.", "He lays a trail of fire: step aside! The reds burn in it too." );
    }
}

const char *routeName( RouteE route )
{
    switch ( route )
    {
    case RouteE::SNIPER: return L( "Über den Grat", "Over the ridge" );
    case RouteE::FLAMER: return L( "Durch die Köhlerei", "Past the charcoal kilns" );
    case RouteE::MEDIC: return L( "Am Lazarett vorbei", "Past the field hospital" );
    case RouteE::RECRUITS: return L( "Durch die Dörfer", "Through the villages" );
    case RouteE::STRIKE: return L( "Am Flugplatz vorbei", "Past the airfield" );
    default: return L( "Der ruhige Weg", "The quiet way" );
    }
}

std::string routeGain( const MarchS &march, RouteE route )
{
    PackS now[MaxPlayers];
    packFor( march, route, now );
    int more = -march.soldiers();
    for ( int p = 0; p < march.m_players; p++ ) more += now[p].m_soldiers;
    switch ( route )
    {
    case RouteE::SNIPER: return march.m_players > 1 ? L( "ein Scharfschütze für jeden Trupp", "a sharpshooter for each squad" ) : L( "ein Scharfschütze", "a sharpshooter" );
    case RouteE::FLAMER: return march.m_players > 1 ? L( "ein Flammenwerfer für jeden Trupp", "a flamethrower for each squad" ) : L( "ein Flammenwerfer", "a flamethrower" );
    case RouteE::MEDIC: return march.m_players > 1 ? L( "ein Sanitäter für jeden Trupp", "a medic for each squad" ) : L( "ein Sanitäter", "a medic" );
    case RouteE::RECRUITS: return grouped( more ) + L( " neue Kameraden", " new comrades" );
    case RouteE::STRIKE: return L( "Luftschlag sofort bereit, lädt schneller", "air strike ready at once, loads faster" );
    default: return more == 1 ? std::string( L( "1 Gefallener kommt zurück", "1 fallen comrade comes back" ) )
                  : more > 1 ? grouped( more ) + L( " Gefallene kommen zurück", " fallen come back" ) : std::string( L( "niemand ist gefallen, niemand kommt zurück", "nobody fell, nobody comes back" ) );
    }
}

const char *routeCost( RouteE route )
{
    switch ( route )
    {
    case RouteE::SNIPER: return L( "viel mehr Gegner", "many more enemies" );
    case RouteE::FLAMER: return L( "viele Ausbrecher", "many runners" );
    case RouteE::MEDIC: return L( "viele Schildträger", "many shield bearers" );
    case RouteE::RECRUITS: return L( "viele dicke Brocken", "many big lads" );
    case RouteE::STRIKE: return L( "ein kleinerer Riese mehr", "one more, smaller giant" );
    default: return L( "kein Haken", "no catch" );
    }
}

CardE routeCard( RouteE route )
{
    switch ( route )
    {
    case RouteE::SNIPER: return CardE::SNIPER;
    case RouteE::FLAMER: return CardE::FLAMER;
    case RouteE::MEDIC: return CardE::MEDIC;
    case RouteE::RECRUITS: return CardE::RECRUITS;
    case RouteE::STRIKE: return CardE::BOMBS;
    default: return CardE::FLAG;
    }
}

const char *cardName( CardE card )
{
    switch ( card )
    {
    case CardE::RECRUITS: return L( "Verstärkung", "Recruits" );
    case CardE::RATE: return L( "Heiße Läufe", "Hot barrels" );
    case CardE::PIERCE: return L( "Stahlkerne", "Steel cores" );
    case CardE::RADIO: return L( "Zweites Funkgerät", "Second radio" );
    case CardE::CROWBAR: return L( "Schneidbrenner", "Cutting torch" );
    case CardE::SNIPER: return L( "Scharfschütze", "Sharpshooter" );
    case CardE::FLAMER: return L( "Flammenwerfer", "Flamethrower" );
    case CardE::MEDIC: return L( "Sanitäter", "Medic" );
    case CardE::SUPPLY: return L( "Blaue Welle", "Blue wave" );
    case CardE::BOUNTY: return L( "Goldrausch", "Gold rush" );
    case CardE::BOMBS: return L( "Schwere Bomben", "Heavy bombs" );
    case CardE::POWDER: return L( "Mehr Pulver", "More powder" );
    case CardE::MUD: return L( "Schlamm", "Mud" );
    case CardE::RANGE: return L( "Lange Läufe", "Long barrels" );
    case CardE::RAPID: return L( "Dauerfeuer", "Sustained fire" );
    default: return L( "Fahne", "Colours" );
    }
}

const char *cardText( CardE card )
{
    switch ( card )
    {
    case CardE::RECRUITS: return L( "Sofort ein Viertel mehr Kameraden, mindestens 15.", "A quarter more comrades at once, 15 at least." );
    case CardE::RATE: return L( "Alle schießen 12 % schneller.", "Everybody shoots 12 % faster." );
    case CardE::PIERCE: return L( "Kugeln fliegen öfter durch den ersten Gegner hindurch.", "Bullets go through the first enemy more often." );
    case CardE::RADIO: return L( "Der Luftschlag ist 30 % schneller bereit.", "The air strike loads 30 % faster." );
    case CardE::CROWBAR: return L( "Sperren halten 25 % weniger aus.", "Barriers withstand 25 % less." );
    case CardE::SNIPER: return L( "Schießt durch ganze Reihen und durch Schilde. Trifft zuerst die Großen.", "Shoots through whole rows and through shields. Picks the big ones first." );
    case CardE::FLAMER: return L( "Verbrennt alles, was dicht vor dem Trupp steht.", "Burns everything close to the squad." );
    case CardE::MEDIC: return L( "Holt Gefallene nach und nach zurück.", "Brings the fallen back bit by bit." );
    case CardE::SUPPLY: return L( "Blaue Tore bringen 40 % mehr.", "Blue gates bring 40 % more." );
    case CardE::BOUNTY: return L( "Gelbe Tore bringen 30 % mehr.", "Yellow gates bring 30 % more." );
    case CardE::BOMBS: return L( "Die Bomben des Luftschlags reißen größere Löcher.", "The air strike's bombs tear larger holes." );
    case CardE::POWDER: return L( "Pulverfässer explodieren viel stärker.", "Powder barrels go off much harder." );
    case CardE::MUD: return L( "Die Roten kommen 7 % langsamer voran.", "The reds march 7 % slower." );
    case CardE::RANGE: return L( "Kugeln fliegen 12 % weiter.", "Bullets fly 12 % farther." );
    case CardE::RAPID: return L( "Lila Tore wirken 40 % länger.", "Purple gates last 40 % longer." );
    default: return L( "Wird der Trupp überrannt, steht er einmal wieder auf.", "When the squad is overrun it stands up again, once." );
    }
}

Color cardColor( CardE card )
{
    switch ( card )
    {
    case CardE::RECRUITS:
    case CardE::SUPPLY: return Blue;
    case CardE::BOUNTY:
    case CardE::FLAG: return Color{ 214, 150, 20, 255 };
    case CardE::MEDIC: return Green;
    case CardE::FLAMER:
    case CardE::POWDER: return Color{ 226, 96, 30, 255 };
    case CardE::RAPID: return Color{ 150, 70, 230, 255 };
    case CardE::SNIPER: return Color{ 30, 150, 160, 255 };
    case CardE::MUD: return Color{ 126, 88, 56, 255 };
    case CardE::RADIO:
    case CardE::BOMBS: return Color{ 176, 50, 60, 255 };
    default: return Color{ 84, 100, 140, 255 };
    }
}

void cardIcon( CardE card, float x, float y, float r )
{
    const float k = uiScale();
    auto        at = [&]( float u, float v ) { return Vector2{ ( x + u * r ) * k, ( y + v * r ) * k }; };
    auto        disc = [&]( float u, float v, float d, Color c ) { DrawCircleV( at( u, v ), d * r * k, c ); };
    auto        bar = [&]( float u0, float v0, float u1, float v1, float w, Color c ) { DrawLineEx( at( u0, v0 ), at( u1, v1 ), w * r * k, c ); };
    auto        tri = [&]( float u0, float v0, float u1, float v1, float u2, float v2, Color c )
    {
        // raylib wants them counter-clockwise.
        const Vector2 a = at( u0, v0 ), b = at( u1, v1 ), d = at( u2, v2 );
        if ( ( b.x - a.x ) * ( d.y - a.y ) - ( b.y - a.y ) * ( d.x - a.x ) < 0.0f ) DrawTriangle( a, b, d, c );
        else DrawTriangle( a, d, b, c );
    };
    auto gate = [&]( Color c, const char *sign )
    {
        panel( x - 0.8f * r, y - 0.55f * r, 1.6f * r, 1.1f * r, c, 0.12f * r, WHITE, 0.09f * r );
        write( sign, x, y - 0.48f * r, 0.9f * r, WHITE, AlignE::CENTER, 0.8f );
    };
    auto soldier = [&]( float u, float v, float d )
    {
        disc( u, v, 0.26f * d, Color{ 250, 200, 160, 255 } );
        DrawCircleSector( at( u, v - 0.02f ), 0.34f * d * r * k, 180.0f, 360.0f, 24, Blue );
        bar( u - 0.42f * d, v - 0.02f, u + 0.42f * d, v - 0.02f, 0.1f * d, Color{ 24, 76, 180, 255 } );
        DrawCircleSector( at( u, v + 0.75f * d ), 0.42f * d * r * k, 180.0f, 360.0f, 24, Blue );
    };
    auto bullet = [&]( float u, float v, Color c )
    {
        bar( u - 0.35f, v, u + 0.05f, v, 0.2f, c );
        tri( u + 0.05f, v - 0.1f, u + 0.05f, v + 0.1f, u + 0.32f, v, c );
        bar( u - 0.75f, v, u - 0.42f, v, 0.06f, Fade( c, 0.6f ) );
    };
    const Color metal{ 214, 220, 232, 255 }, dark{ 30, 34, 50, 255 };
    switch ( card )
    {
    case CardE::RECRUITS:
        soldier( -0.52f, 0.05f, 0.8f );
        soldier( 0.52f, 0.05f, 0.8f );
        soldier( 0.0f, -0.15f, 1.1f );
        break;
    case CardE::RATE:
        bullet( 0.05f, -0.5f, Gold );
        bullet( 0.35f, 0.0f, Gold );
        bullet( 0.05f, 0.5f, Gold );
        break;
    case CardE::PIERCE:
        disc( -0.25f, 0.0f, 0.42f, Red );
        disc( 0.42f, 0.0f, 0.34f, Fade( Red, 0.75f ) );
        bar( -0.95f, 0.0f, 0.75f, 0.0f, 0.13f, metal );
        tri( 0.7f, -0.2f, 0.7f, 0.2f, 1.02f, 0.0f, metal );
        break;
    case CardE::RADIO:
        panel( x - 0.5f * r, y - 0.1f * r, 1.0f * r, 0.8f * r, metal, 0.1f * r );
        disc( -0.18f, 0.32f, 0.2f, dark );
        bar( 0.12f, 0.2f, 0.38f, 0.2f, 0.08f, dark );
        bar( 0.12f, 0.42f, 0.38f, 0.42f, 0.08f, dark );
        bar( 0.3f, -0.1f, 0.3f, -0.8f, 0.07f, metal );
        for ( int i = 1; i < 4; i++ ) DrawRing( at( 0.3f, -0.8f ), ( 0.16f * float( i ) - 0.03f ) * r * k, ( 0.16f * float( i ) + 0.03f ) * r * k, 140.0f, 220.0f, 16, Gold );
        break;
    case CardE::CROWBAR:
        panel( x - 0.85f * r, y - 0.4f * r, 1.7f * r, 0.8f * r, Color{ 78, 82, 92, 255 }, 0.08f * r );
        for ( float u : { -0.7f, -0.2f, 0.3f } ) bar( u, 0.36f, u + 0.35f, -0.36f, 0.16f, Color{ 255, 196, 30, 255 } );
        tri( 0.02f, -0.45f, 0.2f, -0.45f, -0.02f, 0.1f, dark );
        tri( -0.12f, 0.45f, 0.08f, 0.45f, 0.04f, -0.12f, dark );
        break;
    case CardE::SNIPER:
        DrawRing( at( 0, 0 ), 0.58f * r * k, 0.7f * r * k, 0.0f, 360.0f, 48, metal );
        for ( int i = 0; i < 4; i++ )
        {
            const float a = 0.5f * PI * float( i );
            bar( 0.3f * std::cos( a ), 0.3f * std::sin( a ), 0.95f * std::cos( a ), 0.95f * std::sin( a ), 0.09f, metal );
        }
        disc( 0.0f, 0.0f, 0.13f, Red );
        break;
    case CardE::FLAMER:
        disc( 0.0f, 0.3f, 0.52f, Color{ 255, 110, 30, 255 } );
        tri( -0.49f, 0.14f, 0.49f, 0.14f, 0.1f, -0.95f, Color{ 255, 110, 30, 255 } );
        tri( -0.52f, 0.3f, -0.1f, 0.1f, -0.5f, -0.4f, Color{ 255, 110, 30, 255 } );
        disc( 0.02f, 0.42f, 0.32f, Gold );
        tri( -0.28f, 0.3f, 0.32f, 0.3f, 0.08f, -0.3f, Gold );
        break;
    case CardE::MEDIC:
        panel( x - 0.7f * r, y - 0.7f * r, 1.4f * r, 1.4f * r, WHITE, 0.2f * r );
        bar( -0.48f, 0.0f, 0.48f, 0.0f, 0.32f, Red );
        bar( 0.0f, -0.48f, 0.0f, 0.48f, 0.32f, Red );
        break;
    case CardE::SUPPLY: gate( Blue, "+" ); break;
    case CardE::BOUNTY: gate( Color{ 240, 170, 20, 255 }, "+" ); break;
    case CardE::BOMBS:
        DrawEllipse( int( x * k ), int( ( y + 0.12f * r ) * k ), 0.42f * r * k, 0.7f * r * k, dark );
        bar( -0.38f, 0.1f, 0.38f, 0.1f, 0.16f, Red );
        bar( -0.45f, -0.75f, 0.45f, -0.75f, 0.2f, metal );
        bar( 0.0f, -0.8f, 0.0f, -0.45f, 0.14f, metal );
        break;
    case CardE::POWDER:
        panel( x - 0.5f * r, y - 0.62f * r, 1.0f * r, 1.3f * r, Color{ 255, 188, 46, 255 }, 0.25f * r );
        for ( float v : { -0.38f, 0.03f, 0.44f } ) bar( -0.53f, v, 0.53f, v, 0.11f, dark );
        bar( 0.1f, -0.62f, 0.3f, -0.9f, 0.06f, metal );
        disc( 0.33f, -0.93f, 0.13f, Color{ 255, 120, 30, 255 } );
        break;
    case CardE::MUD:
        for ( int i = 0; i < 3; i++ )
        {
            const float v = -0.35f + 0.42f * float( i );
            for ( int j = 0; j < 8; j++ )
            {
                const float u = -0.85f + 0.2125f * float( j );
                bar( u, v + 0.09f * std::sin( 3.0f * u * PI ), u + 0.2125f, v + 0.09f * std::sin( 3.0f * ( u + 0.2125f ) * PI ), 0.16f, Color{ 196, 150, 104, 255 } );
            }
        }
        break;
    case CardE::RANGE:
        bar( -0.95f, 0.15f, 0.55f, 0.15f, 0.14f, metal );
        tri( 0.5f, -0.12f, 0.5f, 0.42f, 0.98f, 0.15f, metal );
        for ( int i = 0; i < 6; i++ ) bar( -0.9f + 0.28f * float( i ), -0.1f, -0.9f + 0.28f * float( i ), i % 2 ? -0.25f : -0.42f, 0.06f, Gold );
        break;
    case CardE::RAPID:
        for ( float u : { -0.6f, 0.0f, 0.6f } )
        {
            bar( u - 0.25f, -0.5f, u + 0.2f, 0.02f, 0.2f, WHITE );
            bar( u - 0.25f, 0.5f, u + 0.2f, -0.02f, 0.2f, WHITE );
        }
        break;
    default:
        bar( -0.45f, -0.85f, -0.45f, 0.9f, 0.1f, Color{ 160, 110, 66, 255 } );
        tri( -0.4f, -0.8f, -0.4f, 0.1f, 0.85f, -0.35f, Blue );
        disc( -0.45f, -0.88f, 0.1f, Gold );
        break;
    }
}

const char *modName( int mod )
{
    static const char *const De[Mods] = { "Ausbrecherjagd", "Riesenalarm", "Pulverzug", "Schildwall", "Qual der Wahl", "Eilmarsch" };
    static const char *const En[Mods] = { "Runner hunt", "Giant alert", "Powder train", "Shield wall", "Spoilt for choice", "Forced march" };
    return L( De[mod], En[mod] );
}

const char *modText( int mod )
{
    static const char *const De[Mods] = { "Dreimal so viele Ausbrecher kommen durch die Seitenkanäle.", "In jeder dritten Welle stapft ein Riese mit.", "Die Kolonne ist voller Pulverfässer.",
                                          "Fast jede Welle versteckt sich hinter Schilden.", "Doppelt so viele Doppeltore.", "Alle Roten marschieren ein Fünftel schneller." };
    static const char *const En[Mods] = { "Three times as many runners come down the side channels.", "A giant stomps along in every third wave.", "The column is full of powder barrels.",
                                          "Nearly every wave hides behind shields.", "Twice as many double gates.", "All reds march a fifth faster." };
    return L( De[mod], En[mod] );
}

std::string modNames( unsigned mods )
{
    std::string s;
    for ( int m = 0; m < Mods; m++ )
    {
        if ( !( mods >> m & 1u ) ) continue;
        if ( !s.empty() ) s += L( " und ", " and " );
        s += modName( m );
    }
    return s;
}

std::string lossText( const LevelS &level )
{
    return std::string( L( "höchstens ", "no more than " ) ) + grouped( level.m_lossLimit ) + L( " Gefallene", " fallen" );
}

std::string taskText( const LevelS &level )
{
    const std::string n = taskValue( level, level.m_goal );
    switch ( level.m_task.m_type )
    {
    case TaskE::TIME: return L( "Sieg in ", "win within " ) + n;
    case TaskE::SIZE: return n + L( " Kameraden auf einmal", " comrades at once" );
    case TaskE::BARRIERS: return n + L( " Sperren zerschießen", " barriers shot down" );
    case TaskE::BARRELS: return n + L( " Gegner mit Fässern erwischen", " enemies felled by barrels" );
    case TaskE::GIANT: return L( "jeden Riesen in ", "every giant within " ) + n + L( " besiegen", "" );
    case TaskE::NO_STRIKE: return L( "Sieg ohne Luftschlag", "win without the air strike" );
    case TaskE::RUNNERS: return level.m_goal == 0 ? std::string( L( "kein Ausbrecher kommt durch", "no runner gets through" ) ) : L( "höchstens ", "no more than " ) + n + L( " Ausbrecher durchlassen", " runners get through" );
    default: return n + L( " Gegner mit einem Fass", " enemies with one barrel" );
    }
}

std::string taskValue( const LevelS &level, int value )
{
    if ( level.m_task.m_type == TaskE::TIME ) return clockText( value );
    if ( level.m_task.m_type == TaskE::GIANT ) return std::to_string( value ) + " s";
    return grouped( value );
}

bool taskIsLimit( TaskE task )
{
    return task == TaskE::TIME || task == TaskE::GIANT || task == TaskE::NO_STRIKE || task == TaskE::RUNNERS;
}

std::string dailyText( int day, const RunS &run, int players )
{
    std::string s = "Ad Infantry " + dayText( day ) + L( ": Welle ", ": wave " ) + std::to_string( run.m_wave );
    if ( players > 1 ) s += L( " zu zweit", ", two players" );
    return s + "\n" + grouped( run.m_kills ) + L( " Gegner in ", " enemies in " ) + clockText( run.m_time ) + "  (" + modNames( dailyLevel( day ).m_mods ) + ")";
}

std::string clockText( int seconds )
{
    char t[16];
    std::snprintf( t, sizeof t, "%d:%02d", seconds / 60, seconds % 60 );
    return t;
}

std::string dayText( int day )
{
    static const char *const Months[] = { "", "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    const int   d = day % 100, m = day / 100 % 100 % 13, y = day / 10000;
    char        t[32];
    if ( g_language == 0 ) std::snprintf( t, sizeof t, "%d.%d.%d", d, m, y );
    else std::snprintf( t, sizeof t, "%d %s %d", d, Months[m], y );
    return t;
}

int today()
{
    const std::time_t now = std::time( nullptr );
    std::tm           t{};
#ifdef _WIN32
    localtime_s( &t, &now );
#else
    localtime_r( &now, &t );
#endif
    return ( t.tm_year + 1900 ) * 10000 + ( t.tm_mon + 1 ) * 100 + t.tm_mday;
}

} // namespace adinfantry
