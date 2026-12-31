/**
 * @file Ui.cpp
 * @brief Drawing text and shapes; see Ui.h.
 * @author Rene Weller
 */
#include "Ui.h"

#include "Lang.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace adinfantry
{

namespace
{

constexpr int Sizes[] = { 20, 30, 46, 76, 128 };
constexpr int Fonts   = 5;
Font          g_fonts[Fonts];
float         g_scale = 1.0f, g_left = 0.0f, g_width = 1280.0f;

/// The font just large enough for so many pixels.
const Font &fontFor( float pixels )
{
    for ( int i = 0; i < Fonts; i++ )
    {
        if ( float( Sizes[i] ) >= 0.92f * pixels ) return g_fonts[i];
    }
    return g_fonts[Fonts - 1];
}

} // namespace

void uiInit( const unsigned char *data, int size )
{
    // Latin letters with the accents of German, and a few signs.
    int codes[256], n = 0;
    for ( int c = 32; c < 127; c++ ) codes[n++] = c;
    for ( int c = 0xa0; c < 0x100; c++ ) codes[n++] = c;
    for ( int c : { 0x2013, 0x2014, 0x2018, 0x2019, 0x201c, 0x201d, 0x201e, 0x2022, 0x2026, 0x20ac } ) codes[n++] = c;
    for ( int i = 0; i < Fonts; i++ )
    {
        g_fonts[i] = LoadFontFromMemory( ".ttf", data, size, Sizes[i], codes, n );
        GenTextureMipmaps( &g_fonts[i].texture );
        SetTextureFilter( g_fonts[i].texture, TEXTURE_FILTER_TRILINEAR );
    }
}

void uiShutdown()
{
    for ( Font &f : g_fonts ) UnloadFont( f );
}

void uiFrame( float left, float right )
{
    // A narrow window (4:3) keeps 960 units of width.
    g_left = left;
    g_width = std::max( 100.0f, float( GetScreenWidth() ) - left - right );
    g_scale = std::max( std::min( float( GetScreenHeight() ) / 720.0f, g_width / 960.0f ), 0.2f );
}

void uiBegin()
{
    rlPushMatrix();
    rlTranslatef( g_left, 0.0f, 0.0f );
}

void uiEnd()
{
    rlPopMatrix();
}

void veil( Color color )
{
    DrawRectangleRec( { -g_left, 0.0f, float( GetScreenWidth() ), float( GetScreenHeight() ) }, color );
}

float uiLeft()
{
    return g_left;
}

float uiWidth()
{
    return g_width / g_scale;
}

float uiScale()
{
    return g_scale;
}

Vector2 uiMouse()
{
    const Vector2 m = GetMousePosition();
    return { ( m.x - g_left ) / g_scale, m.y / g_scale };
}

float textWidth( const std::string &text, float size )
{
    const float px = size * g_scale;
    return MeasureTextEx( fontFor( px ), text.c_str(), px, 0.0f ).x / g_scale;
}

void write( const std::string &text, float x, float y, float size, Color color, AlignE align, float outline )
{
    const float px = size * g_scale;
    const Font &f = fontFor( px );
    if ( align != AlignE::LEFT ) x -= textWidth( text, size ) * ( align == AlignE::CENTER ? 0.5f : 1.0f );
    const Vector2 p{ std::round( x * g_scale ), std::round( y * g_scale ) };
    if ( outline > 0.0f )
    {
        const float r = std::max( 1.0f, 0.065f * px * outline );
        const int   n = px > 40.0f ? 16 : 8;
        for ( int i = 0; i < n; i++ )
        {
            const float a = 2.0f * PI * float( i ) / float( n );
            DrawTextEx( f, text.c_str(), { p.x + r * std::cos( a ), p.y + r * std::sin( a ) + 0.35f * r }, px, 0.0f, Fade( Ink, float( color.a ) / 255.0f * ( n == 16 ? 0.8f : 0.6f ) ) );
        }
    }
    DrawTextEx( f, text.c_str(), p, px, 0.0f, color );
}

float writeWrapped( const std::string &text, float x, float y, float size, float width, Color color, float outline )
{
    std::string line, word;
    float       at = y;
    auto        flush = [&]()
    {
        write( line, x, at, size, color, AlignE::LEFT, outline );
        at += 1.28f * size;
        line.clear();
    };
    for ( size_t i = 0; i <= text.size(); i++ )
    {
        const char c = i < text.size() ? text[i] : ' ';
        if ( c != ' ' && c != '\n' )
        {
            word += c;
            continue;
        }
        const std::string longer = line.empty() ? word : line + " " + word;
        if ( !line.empty() && textWidth( longer, size ) > width )
        {
            flush();
            line = word;
        }
        else line = longer;
        word.clear();
        if ( c == '\n' ) flush();
    }
    if ( !line.empty() ) flush();
    return at - y;
}

void panel( float x, float y, float w, float h, Color fill, float radius, Color edge, float line )
{
    const Rectangle r{ x * g_scale, y * g_scale, w * g_scale, h * g_scale };
    const float     round = std::min( 1.0f, 2.0f * radius / std::max( 1.0f, std::min( w, h ) ) );
    DrawRectangleRounded( r, round, 10, fill );
    if ( edge.a ) DrawRectangleRoundedLinesEx( r, round, 10, line * g_scale, edge );
}

void star( float x, float y, float radius, bool full )
{
    auto fan = [&]( float r, Color c )
    {
        const Vector2 mid{ x * g_scale, y * g_scale };
        Vector2       p[10];
        for ( int i = 0; i < 10; i++ )
        {
            const float a = -0.5f * PI + PI * float( i ) / 5.0f, k = r * g_scale * ( i % 2 ? 0.5f : 1.0f );
            p[i] = { mid.x + k * std::cos( a ), mid.y + k * std::sin( a ) };
        }
        for ( int i = 0; i < 10; i++ ) DrawTriangle( mid, p[( i + 1 ) % 10], p[i], c );
    };
    fan( radius * 1.22f, Fade( Ink, 0.85f ) );
    fan( radius, full ? Gold : Color{ 70, 78, 100, 255 } );
    if ( full ) fan( radius * 0.55f, Color{ 255, 226, 120, 255 } );
}

std::string grouped( long long n )
{
    std::string s = std::to_string( std::llabs( n ) );
    for ( int i = int( s.size() ) - 3; i > 0; i -= 3 ) s.insert( size_t( i ), g_language == 0 ? "." : "," );
    return n < 0 ? "-" + s : s;
}

} // namespace adinfantry
