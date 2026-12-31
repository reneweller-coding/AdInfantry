/**
 * @file Stones.cpp
 * @brief Laying the masonry; see Stones.h.
 * @author Rene Weller
 */
#include "Stones.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <thread>

namespace adinfantry
{

namespace
{

float hash( int x, int y, unsigned seed )
{
    uint32_t h = uint32_t( x ) * 374761393u + uint32_t( y ) * 668265263u + seed * 2246822519u;
    h = ( h ^ ( h >> 13 ) ) * 1274126177u;
    return float( ( h ^ ( h >> 16 ) ) & 0xffffffu ) / float( 0xffffff );
}

float smooth( float a, float b, float v )
{
    const float t = std::min( std::max( ( v - a ) / ( b - a ), 0.0f ), 1.0f );
    return t * t * ( 3.0f - 2.0f * t );
}

/// Value noise with a period, 0..1.
float noise( float x, float y, int period, unsigned seed )
{
    const float fx = std::floor( x ), fy = std::floor( y );
    const int   ix = int( fx ), iy = int( fy );
    const float u = smooth( 0.0f, 1.0f, x - fx ), v = smooth( 0.0f, 1.0f, y - fy );
    auto        wrap = [period]( int i ) { return ( i % period + period ) % period; };
    const int   x0 = wrap( ix ), x1 = wrap( ix + 1 ), y0 = wrap( iy ), y1 = wrap( iy + 1 );
    const float a = hash( x0, y0, seed ), b = hash( x1, y0, seed ), c = hash( x0, y1, seed ), d = hash( x1, y1, seed );
    return ( a + ( b - a ) * u ) * ( 1.0f - v ) + ( c + ( d - c ) * u ) * v;
}

float clouds( float x, float y, int period, int octaves, unsigned seed )
{
    float sum = 0.0f, gain = 0.5f, total = 0.0f;
    for ( int o = 0; o < octaves; o++ )
    {
        sum += gain * noise( x * float( period ), y * float( period ), period, seed + unsigned( o ) );
        total += gain;
        gain *= 0.5f;
        period *= 2;
    }
    return sum / total;
}

} // namespace

void layStones( int size, const MasonryS &masonry, PictureS &color, PictureS &normal )
{
    // The courses: block borders per row, going round.
    std::mt19937                          rng( masonry.m_seed );
    std::uniform_real_distribution<float> uni( 0.0f, 1.0f );
    const int                             rows = masonry.m_rows;
    std::vector<std::vector<float>>       borders( static_cast<size_t>( rows ) );
    for ( auto &row : borders )
    {
        const float  mean = masonry.m_length / float( rows );
        const int    n = std::max( 2, int( std::lround( 1.0f / mean ) ) );
        const float  start = uni( rng );
        for ( int i = 0; i < n; i++ ) row.push_back( start + ( float( i ) + 0.55f * ( uni( rng ) - 0.5f ) ) / float( n ) );
    }

    const size_t       count = size_t( size ) * size_t( size );
    std::vector<float> height( count );
    color.m_size = normal.m_size = size;
    color.m_pixels.resize( 4 * count );
    normal.m_pixels.resize( 4 * count );

    auto lay = [&]( int y0, int y1 )
    {
        for ( int py = y0; py < y1; py++ )
        {
            for ( int px = 0; px < size; px++ )
            {
                const float u = ( float( px ) + 0.5f ) / float( size ), v = ( float( py ) + 0.5f ) / float( size );
                // Edges are never quite straight.
                const float wu = u + 0.006f * ( clouds( u, v, 12, 2, 11 ) - 0.5f ), wv = v + 0.006f * ( clouds( u, v, 12, 2, 23 ) - 0.5f );
                const float rv = wv * float( rows );
                const int   row = ( int( std::floor( rv ) ) % rows + rows ) % rows;
                const float inRow = rv - std::floor( rv );
                const auto &b = borders[size_t( row )];
                const int   n = int( b.size() );
                float       left = 1.0f, right = 1.0f;
                int         block = 0;
                for ( int i = 0; i < n; i++ )
                {
                    float d = wu - b[size_t( i )];
                    d -= std::floor( d );
                    if ( d < left )
                    {
                        left = d;
                        block = i;
                    }
                    right = std::min( right, 1.0f - d );
                }
                const float edgeV = std::min( inRow, 1.0f - inRow ) / float( rows ), edgeU = std::min( left, right );
                // Rounded corners: the two distances flow into each other.
                const float round = masonry.m_bevel;
                const float ex = std::max( 0.0f, round - edgeU ), ey = std::max( 0.0f, round - edgeV );
                const float edge = round - std::sqrt( ex * ex + ey * ey );
                const float face = smooth( masonry.m_joint * 0.35f, masonry.m_joint + masonry.m_bevel * 0.6f, edge );
                const float own = hash( block, row, masonry.m_seed + 77u ), own2 = hash( block, row, masonry.m_seed + 154u );
                const float grain = clouds( u, v, 32, 4, masonry.m_seed + 5u ), broad = clouds( u, v, 5, 4, masonry.m_seed + 9u );
                const float pits = smooth( 0.66f, 0.82f, clouds( u, v, 48, 2, masonry.m_seed + 31u ) );
                // Cracks run where a broad noise crosses its middle, on a few blocks only.
                const float crack = own2 > 0.84f ? 1.0f - smooth( 0.0f, 0.02f, std::fabs( clouds( u, v, 9, 3, masonry.m_seed + 41u ) - 0.5f ) ) : 0.0f;
                const float tilt = ( own - 0.5f ) * ( left - right ) * 6.0f + ( own2 - 0.5f ) * ( inRow - 0.5f ) * 0.5f;
                const size_t at = size_t( py ) * size_t( size ) + size_t( px );
                height[at] = face * ( 1.0f + 0.25f * own + 0.3f * tilt ) + masonry.m_rough * ( 0.16f * grain + 0.1f * broad ) - 0.2f * pits * masonry.m_rough - 0.16f * crack;
                float tone = ( 0.76f + 0.24f * own ) * ( 0.82f + 0.36f * ( grain - 0.5f ) + 0.32f * broad );
                tone *= 1.0f - 0.1f * pits - 0.2f * crack;
                tone *= 0.6f + 0.4f * face;
                // Worn edges are lighter than the faces.
                tone *= 1.0f + 0.16f * face * ( 1.0f - smooth( 0.0f, 2.2f * masonry.m_bevel, std::min( edgeU, edgeV ) ) );
                const float warm = 0.05f * ( own2 - 0.5f );
                auto        byte = []( float f ) { return uint8_t( std::min( std::max( f, 0.0f ), 1.0f ) * 255.0f + 0.5f ); };
                color.m_pixels[4 * at] = byte( tone * ( 0.86f + warm ) );
                color.m_pixels[4 * at + 1] = byte( tone * 0.85f );
                color.m_pixels[4 * at + 2] = byte( tone * ( 0.84f - warm ) );
                color.m_pixels[4 * at + 3] = byte( face );
                normal.m_pixels[4 * at + 3] = byte( 0.6f * broad + 0.4f * grain );
            }
        }
    };
    auto bend = [&]( int y0, int y1 )
    {
        const float k = 3.4f * float( size ) / 1024.0f;
        for ( int py = y0; py < y1; py++ )
        {
            for ( int px = 0; px < size; px++ )
            {
                auto  h = [&]( int x, int y ) { return height[size_t( ( y + size ) % size ) * size_t( size ) + size_t( ( x + size ) % size )]; };
                float nx = ( h( px - 1, py ) - h( px + 1, py ) ) * k, ny = ( h( px, py - 1 ) - h( px, py + 1 ) ) * k;
                const float  l = 1.0f / std::sqrt( nx * nx + ny * ny + 1.0f );
                const size_t at = 4 * ( size_t( py ) * size_t( size ) + size_t( px ) );
                normal.m_pixels[at] = uint8_t( ( nx * l * 0.5f + 0.5f ) * 255.0f + 0.5f );
                normal.m_pixels[at + 1] = uint8_t( ( ny * l * 0.5f + 0.5f ) * 255.0f + 0.5f );
                normal.m_pixels[at + 2] = uint8_t( ( l * 0.5f + 0.5f ) * 255.0f + 0.5f );
            }
        }
    };
    // Four bands at once.
    auto inBands = [size]( auto f )
    {
        std::thread bands[4];
        for ( int i = 0; i < 4; i++ ) bands[i] = std::thread( f, size * i / 4, size * ( i + 1 ) / 4 );
        for ( std::thread &t : bands ) t.join();
    };
    inBands( lay );
    inBands( bend );
}

} // namespace adinfantry
