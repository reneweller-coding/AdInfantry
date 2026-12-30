/**
 * @file Mesh.cpp
 * @brief Building the figures; see Mesh.h.
 * @author Rene Weller
 */
#include "Mesh.h"

#include <algorithm>
#include <cmath>

namespace headcount
{

namespace
{

constexpr float Pi = 3.14159265f;

Vec3S operator+( Vec3S a, Vec3S b ) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
Vec3S operator-( Vec3S a, Vec3S b ) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
Vec3S operator*( Vec3S a, float k ) { return { a.x * k, a.y * k, a.z * k }; }

Vec3S cross( Vec3S a, Vec3S b )
{
    return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

Vec3S unit( Vec3S a )
{
    const float l = std::sqrt( a.x * a.x + a.y * a.y + a.z * a.z );
    return l > 1e-6f ? a * ( 1.0f / l ) : Vec3S{ 0.0f, 1.0f, 0.0f };
}

const ColorS Skin{ 238, 178, 134 };
const ColorS Boot{ 74, 50, 38 };
const ColorS Iron{ 92, 98, 110 };
const ColorS Dark{ 44, 46, 54 };
const ColorS Wood{ 132, 88, 52 };
const ColorS Eye{ 26, 22, 26 };
const ColorS Tint{ 255, 255, 255, 255 };          ///< the instance's colour itself
const ColorS TintDark{ 172, 172, 186, 255 };      ///< a shade darker

} // namespace

uint32_t MeshBuilder::add( Vec3S p, Vec3S n, ColorS color, JointS joint )
{
    VertexS v;
    v.m_pos[0] = p.x;
    v.m_pos[1] = p.y;
    v.m_pos[2] = p.z;
    v.m_normal[0] = n.x;
    v.m_normal[1] = n.y;
    v.m_normal[2] = n.z;
    v.m_color[0] = color.m_r;
    v.m_color[1] = color.m_g;
    v.m_color[2] = color.m_b;
    v.m_color[3] = color.m_tint;
    v.m_part[0] = float( joint.m_part );
    v.m_part[1] = joint.m_y;
    v.m_part[2] = joint.m_z;
    m_vertices.push_back( v );
    return uint32_t( m_vertices.size() - 1 );
}

void MeshBuilder::ellipsoid( Vec3S c, Vec3S r, int segments, int rings, ColorS color, JointS joint, float from, float to )
{
    const uint32_t first = uint32_t( m_vertices.size() );
    for ( int i = 0; i <= rings; i++ )
    {
        const float t = Pi * ( from + ( to - from ) * float( i ) / float( rings ) );
        for ( int j = 0; j <= segments; j++ )
        {
            const float p = 2.0f * Pi * float( j ) / float( segments );
            const Vec3S d{ std::sin( t ) * std::cos( p ), std::cos( t ), std::sin( t ) * std::sin( p ) };
            add( { c.x + r.x * d.x, c.y + r.y * d.y, c.z + r.z * d.z }, unit( { d.x / r.x, d.y / r.y, d.z / r.z } ), color, joint );
        }
    }
    const uint32_t w = uint32_t( segments + 1 );
    for ( int i = 0; i < rings; i++ )
    {
        for ( int j = 0; j < segments; j++ )
        {
            const uint32_t a = first + uint32_t( i ) * w + uint32_t( j ), b = a + w;
            if ( i > 0 || from > 0.0f ) m_indices.insert( m_indices.end(), { a, a + 1, b + 1 } );
            if ( i < rings - 1 || to < 1.0f ) m_indices.insert( m_indices.end(), { a, b + 1, b } );
        }
    }
}

void MeshBuilder::tube( Vec3S a, Vec3S b, float ra, float rb, int segments, ColorS color, JointS joint )
{
    const Vec3S axis = unit( b - a );
    const Vec3S side = unit( cross( std::fabs( axis.y ) > 0.9f ? Vec3S{ 1.0f, 0.0f, 0.0f } : Vec3S{ 0.0f, 1.0f, 0.0f }, axis ) );
    const Vec3S up = cross( axis, side );
    const uint32_t first = uint32_t( m_vertices.size() );
    for ( int j = 0; j <= segments; j++ )
    {
        const float p = 2.0f * Pi * float( j ) / float( segments );
        const Vec3S n = side * std::cos( p ) + up * std::sin( p );
        add( a + n * ra, n, color, joint );
        add( b + n * rb, n, color, joint );
    }
    for ( int j = 0; j < segments; j++ )
    {
        const uint32_t k = first + 2 * uint32_t( j );
        m_indices.insert( m_indices.end(), { k, k + 2, k + 3, k, k + 3, k + 1 } );
    }
    for ( int end = 0; end < 2; end++ )
    {
        const float r = end ? rb : ra;
        if ( r < 0.004f ) continue;
        const Vec3S    n = axis * ( end ? 1.0f : -1.0f ), c = end ? b : a;
        const uint32_t mid = add( c, n, color, joint );
        for ( int j = 0; j <= segments; j++ )
        {
            const float p = 2.0f * Pi * float( j ) / float( segments );
            add( c + ( side * std::cos( p ) + up * std::sin( p ) ) * r, n, color, joint );
        }
        for ( int j = 0; j < segments; j++ )
        {
            const uint32_t k = mid + 1 + uint32_t( j );
            if ( end ) m_indices.insert( m_indices.end(), { mid, k, k + 1 } );
            else m_indices.insert( m_indices.end(), { mid, k + 1, k } );
        }
    }
}

void MeshBuilder::quad( Vec3S a, Vec3S b, Vec3S c, Vec3S d, ColorS color, JointS joint )
{
    const Vec3S    n = unit( cross( b - a, d - a ) );
    const uint32_t k = add( a, n, color, joint );
    add( b, n, color, joint );
    add( c, n, color, joint );
    add( d, n, color, joint );
    m_indices.insert( m_indices.end(), { k, k + 1, k + 2, k, k + 2, k + 3 } );
}

void MeshBuilder::box( Vec3S c, Vec3S h, ColorS color, JointS joint, float bevel )
{
    // Six faces; with a bevel each one is a little smaller and the twelve edges are quads between them.
    const float bv = std::min( bevel, 0.45f * std::min( { h.x, h.y, h.z } ) );
    auto        corner = [&]( int sx, int sy, int sz, int axis )
    {
        Vec3S p{ c.x + float( sx ) * ( h.x - ( axis == 0 ? 0.0f : bv ) ), c.y + float( sy ) * ( h.y - ( axis == 1 ? 0.0f : bv ) ),
                 c.z + float( sz ) * ( h.z - ( axis == 2 ? 0.0f : bv ) ) };
        return p;
    };
    auto facing = [&]( Vec3S p, Vec3S q, Vec3S r, Vec3S s, Vec3S out )
    {
        const Vec3S n = cross( q - p, s - p );
        if ( n.x * out.x + n.y * out.y + n.z * out.z >= 0.0f ) quad( p, q, r, s, color, joint );
        else quad( p, s, r, q, color, joint );
    };
    for ( int axis = 0; axis < 3; axis++ )
    {
        for ( int s : { -1, 1 } )
        {
            auto at = [&]( int u, int v ) { return axis == 0 ? corner( s, u, v, 0 ) : axis == 1 ? corner( u, s, v, 1 ) : corner( u, v, s, 2 ); };
            const Vec3S out{ axis == 0 ? float( s ) : 0.0f, axis == 1 ? float( s ) : 0.0f, axis == 2 ? float( s ) : 0.0f };
            facing( at( -1, -1 ), at( 1, -1 ), at( 1, 1 ), at( -1, 1 ), out );
        }
    }
    if ( bv <= 0.0f ) return;
    for ( int s : { -1, 1 } )
    {
        for ( int t : { -1, 1 } )
        {
            const float a = float( s ), b = float( t );
            facing( corner( s, t, -1, 0 ), corner( s, t, 1, 0 ), corner( s, t, 1, 1 ), corner( s, t, -1, 1 ), { a, b, 0.0f } );
            facing( corner( s, -1, t, 0 ), corner( s, 1, t, 0 ), corner( s, 1, t, 2 ), corner( s, -1, t, 2 ), { a, 0.0f, b } );
            facing( corner( -1, s, t, 1 ), corner( 1, s, t, 1 ), corner( 1, s, t, 2 ), corner( -1, s, t, 2 ), { 0.0f, a, b } );
        }
    }
}

MeshBuilder squadMesh( int rank )
{
    MeshBuilder  m;
    const JointS legL{ PART_LEG_L, 0.33f, 0.0f }, legR{ PART_LEG_R, 0.33f, 0.0f };
    const JointS head{ PART_HEAD, 0.62f, 0.0f }, gun{ PART_GUN, 0.5f, 0.0f };
    if ( rank <= 1 )
    {
        // A toy soldier: big helmet, round face, backpack, both hands at the gun.
        const ColorS pack = rank ? ColorS{ 120, 84, 44 } : ColorS{ 92, 104, 78 };
        for ( int s : { -1, 1 } )
        {
            const JointS &leg = s < 0 ? legL : legR;
            const float   x = 0.085f * float( s );
            m.tube( { x, 0.09f, 0.0f }, { x, 0.36f, 0.0f }, 0.066f, 0.082f, 8, TintDark, leg );
            m.ellipsoid( { x, 0.06f, -0.03f }, { 0.078f, 0.062f, 0.115f }, 9, 5, Boot, leg );
        }
        m.ellipsoid( { 0.0f, 0.47f, 0.0f }, { 0.175f, 0.195f, 0.145f }, 14, 9, Tint );
        m.tube( { 0.0f, 0.375f, 0.0f }, { 0.0f, 0.415f, 0.0f }, 0.172f, 0.176f, 14, Boot );
        m.box( { 0.0f, 0.5f, 0.165f }, { 0.115f, 0.125f, 0.065f }, pack, {}, 0.03f );
        m.tube( { -0.1f, 0.655f, 0.165f }, { 0.1f, 0.655f, 0.165f }, 0.042f, 0.042f, 8, ColorS{ 196, 178, 132 } );
        m.ellipsoid( { 0.0f, 0.76f, 0.0f }, { 0.165f, 0.16f, 0.16f }, 14, 9, Skin, head );
        m.ellipsoid( { 0.0f, 0.785f, 0.005f }, { 0.2f, 0.2f, 0.205f }, 16, 7, Tint, head, 0.0f, 0.5f );
        m.ellipsoid( { 0.0f, 0.785f, 0.005f }, { 0.232f, 0.035f, 0.238f }, 16, 5, TintDark, head );
        if ( rank )
        {
            m.tube( { 0.0f, 0.815f, 0.005f }, { 0.0f, 0.85f, 0.005f }, 0.207f, 0.199f, 16, ColorS{ 255, 206, 74 }, head );
            m.ellipsoid( { 0.0f, 0.99f, 0.005f }, { 0.035f, 0.05f, 0.035f }, 8, 5, ColorS{ 255, 206, 74 }, head );
        }
        for ( int s : { -1, 1 } ) m.ellipsoid( { 0.06f * float( s ), 0.745f, -0.152f }, { 0.02f, 0.03f, 0.014f }, 6, 4, Eye, head );
        m.tube( { 0.17f, 0.56f, 0.0f }, { 0.13f, 0.47f, -0.2f }, 0.06f, 0.048f, 8, Tint, gun );
        m.tube( { -0.17f, 0.56f, 0.0f }, { 0.05f, 0.48f, -0.33f }, 0.06f, 0.046f, 8, Tint, gun );
        m.ellipsoid( { 0.13f, 0.47f, -0.21f }, { 0.05f, 0.05f, 0.05f }, 7, 5, Skin, gun );
        m.ellipsoid( { 0.06f, 0.48f, -0.34f }, { 0.05f, 0.05f, 0.05f }, 7, 5, Skin, gun );
        if ( rank == 0 )
        {
            m.box( { 0.1f, 0.51f, -0.24f }, { 0.024f, 0.036f, 0.17f }, Dark, gun, 0.008f );
            m.box( { 0.1f, 0.48f, -0.06f }, { 0.02f, 0.045f, 0.07f }, Wood, gun, 0.008f );
            m.tube( { 0.1f, 0.52f, -0.38f }, { 0.1f, 0.52f, -0.62f }, 0.016f, 0.016f, 7, Iron, gun );
        }
        else
        {
            m.box( { 0.1f, 0.5f, -0.2f }, { 0.06f, 0.06f, 0.14f }, Dark, gun, 0.015f );
            for ( int k = 0; k < 5; k++ )
            {
                const float a = 2.0f * Pi * float( k ) / 5.0f;
                const float x = 0.1f + 0.042f * std::cos( a ), y = 0.5f + 0.042f * std::sin( a );
                m.tube( { x, y, -0.33f }, { x, y, -0.7f }, 0.017f, 0.017f, 6, Iron, gun );
            }
            m.tube( { 0.1f, 0.5f, -0.6f }, { 0.1f, 0.5f, -0.64f }, 0.07f, 0.07f, 10, ColorS{ 255, 206, 74 }, gun );
        }
        return m;
    }

    // Armour: a round walking machine with a glass cockpit and cannons on its shoulders; the colossus carries four.
    const ColorS steel{ 206, 214, 226 }, glass{ 120, 226, 255 };
    for ( int s : { -1, 1 } )
    {
        const JointS leg{ s < 0 ? PART_LEG_L : PART_LEG_R, 0.42f, 0.0f };
        const float  x = 0.17f * float( s );
        m.tube( { x, 0.12f, 0.0f }, { x, 0.44f, 0.0f }, 0.075f, 0.09f, 10, steel, leg );
        m.ellipsoid( { x, 0.27f, -0.01f }, { 0.1f, 0.08f, 0.1f }, 10, 6, Tint, leg );
        m.box( { x, 0.07f, -0.04f }, { 0.1f, 0.07f, 0.16f }, TintDark, leg, 0.03f );
    }
    m.ellipsoid( { 0.0f, 0.62f, 0.0f }, { 0.27f, 0.26f, 0.24f }, 18, 11, Tint );
    m.tube( { 0.0f, 0.47f, 0.0f }, { 0.0f, 0.53f, 0.0f }, 0.235f, 0.262f, 18, steel );
    m.ellipsoid( { 0.0f, 0.74f, -0.1f }, { 0.165f, 0.13f, 0.15f }, 14, 8, glass, head );
    m.box( { 0.0f, 0.64f, 0.23f }, { 0.15f, 0.15f, 0.07f }, steel, {}, 0.04f );
    for ( int s : { -1, 1 } )
    {
        m.tube( { 0.08f * float( s ), 0.78f, 0.25f }, { 0.08f * float( s ), 0.92f, 0.27f }, 0.035f, 0.045f, 8, Dark );
        const float x = 0.31f * float( s );
        m.ellipsoid( { x, 0.7f, 0.0f }, { 0.11f, 0.11f, 0.12f }, 12, 7, steel );
        for ( int k = 0; k < ( rank == 3 ? 2 : 1 ); k++ )
        {
            const float y = 0.72f + 0.17f * float( k ), xx = x + 0.05f * float( s );
            m.tube( { xx, y, 0.14f }, { xx, y, -0.3f }, 0.075f, 0.07f, 10, k ? steel : TintDark, gun );
            m.tube( { xx, y, -0.3f }, { xx, y, -0.5f }, 0.052f, 0.058f, 10, Dark, gun );
            m.tube( { xx, y, -0.46f }, { xx, y, -0.52f }, 0.07f, 0.07f, 10, ColorS{ 255, 206, 74 }, gun );
        }
    }
    if ( rank == 3 )
    {
        m.ellipsoid( { 0.0f, 0.86f, 0.0f }, { 0.12f, 0.1f, 0.12f }, 12, 6, ColorS{ 255, 206, 74 }, head );
        m.tube( { 0.0f, 0.9f, 0.05f }, { 0.0f, 1.2f, 0.09f }, 0.012f, 0.006f, 6, Iron, head );
        m.ellipsoid( { 0.0f, 1.21f, 0.09f }, { 0.03f, 0.03f, 0.03f }, 8, 5, ColorS{ 255, 96, 70 }, head );
    }
    return m;
}

MeshBuilder crowdMesh( int detail )
{
    MeshBuilder  m;
    const ColorS tunic{ 150, 34, 30 }, belt{ 74, 46, 32 }, beard{ 116, 60, 34 };
    if ( detail == 0 )
    {
        // Far away only the helmet, a face and a body are left.
        m.ellipsoid( { 0.0f, 0.36f, 0.0f }, { 0.17f, 0.36f, 0.14f }, 5, 3, tunic );
        m.ellipsoid( { 0.0f, 0.72f, -0.03f }, { 0.15f, 0.13f, 0.15f }, 5, 2, Skin, {}, 0.3f, 0.9f );
        m.ellipsoid( { 0.0f, 0.75f, 0.0f }, { 0.215f, 0.2f, 0.215f }, 6, 2, Tint, {}, 0.0f, 0.55f );
        return m;
    }
    const int    s0 = detail == 2 ? 10 : 6, r0 = detail == 2 ? 6 : 4;
    const JointS legL{ PART_LEG_L, 0.3f, 0.0f }, legR{ PART_LEG_R, 0.3f, 0.0f };
    const JointS armL{ PART_ARM_L, 0.55f, 0.0f }, armR{ PART_ARM_R, 0.55f, 0.0f };
    const JointS head{ PART_HEAD, 0.62f, 0.0f };
    for ( int s : { -1, 1 } )
    {
        const JointS &leg = s < 0 ? legL : legR;
        const float   x = 0.085f * float( s );
        m.tube( { x, 0.0f, 0.0f }, { x, 0.33f, 0.0f }, 0.075f, 0.085f, detail == 2 ? 7 : 4, ColorS{ 88, 58, 44 }, leg );
        if ( detail == 2 ) m.ellipsoid( { x, 0.05f, -0.045f }, { 0.076f, 0.055f, 0.115f }, 7, 4, Boot, leg );
    }
    m.ellipsoid( { 0.0f, 0.43f, 0.0f }, { 0.185f, 0.215f, 0.155f }, s0, r0, tunic );
    if ( detail == 2 ) m.tube( { 0.0f, 0.34f, 0.0f }, { 0.0f, 0.385f, 0.0f }, 0.182f, 0.189f, s0, belt );
    // Left arm swings, the right one holds the club up.
    m.tube( { -0.18f, 0.55f, 0.0f }, { -0.25f, 0.34f, -0.05f }, 0.058f, 0.05f, detail == 2 ? 7 : 4, tunic, armL );
    m.tube( { 0.18f, 0.55f, 0.0f }, { 0.27f, 0.43f, -0.16f }, 0.058f, 0.05f, detail == 2 ? 7 : 4, tunic, armR );
    m.tube( { 0.27f, 0.4f, -0.16f }, { 0.3f, 0.78f, -0.24f }, 0.022f, 0.055f, detail == 2 ? 7 : 4, Wood, armR );
    if ( detail == 2 )
    {
        m.ellipsoid( { -0.255f, 0.32f, -0.055f }, { 0.05f, 0.05f, 0.05f }, 6, 4, Skin, armL );
        m.ellipsoid( { 0.275f, 0.42f, -0.17f }, { 0.052f, 0.052f, 0.052f }, 6, 4, Skin, armR );
        for ( float a : { 0.0f, 2.1f, 4.2f } )
        {
            m.tube( { 0.298f + 0.04f * std::cos( a ), 0.72f, -0.227f + 0.04f * std::sin( a ) }, { 0.298f + 0.095f * std::cos( a ), 0.735f, -0.227f + 0.095f * std::sin( a ) },
                    0.018f, 0.0f, 4, Iron, armR );
        }
    }
    m.ellipsoid( { 0.0f, 0.715f, -0.01f }, { 0.16f, 0.15f, 0.155f }, s0, r0, Skin, head );
    m.ellipsoid( { 0.0f, 0.655f, -0.06f }, { 0.125f, 0.09f, 0.115f }, detail == 2 ? 9 : 5, detail == 2 ? 5 : 3, beard, head );
    if ( detail == 2 )
    {
        for ( int s : { -1, 1 } )
        {
            const float x = 0.058f * float( s );
            m.ellipsoid( { x, 0.735f, -0.156f }, { 0.024f, 0.027f, 0.013f }, 6, 4, ColorS{ 250, 246, 236 }, head );
            m.ellipsoid( { x * 0.92f, 0.732f, -0.168f }, { 0.012f, 0.015f, 0.008f }, 5, 3, Eye, head );
            // Brows drawn down to the middle: angry.
            m.tube( { x * 0.35f, 0.752f, -0.168f }, { x * 1.75f, 0.79f, -0.15f }, 0.014f, 0.011f, 4, Eye, head );
        }
        m.ellipsoid( { 0.0f, 0.705f, -0.175f }, { 0.028f, 0.026f, 0.03f }, 6, 4, ColorS{ 222, 138, 104 }, head );
    }
    m.ellipsoid( { 0.0f, 0.765f, 0.0f }, { 0.205f, 0.195f, 0.205f }, detail == 2 ? 12 : 7, detail == 2 ? 5 : 3, Tint, head, 0.0f, 0.5f );
    m.ellipsoid( { 0.0f, 0.765f, 0.0f }, { 0.235f, 0.032f, 0.235f }, detail == 2 ? 12 : 7, 2, TintDark, head );
    m.tube( { 0.0f, 0.945f, 0.0f }, { 0.0f, 1.03f, 0.0f }, 0.03f, 0.0f, detail == 2 ? 6 : 4, ColorS{ 230, 214, 180 }, head );
    return m;
}

MeshBuilder bruteMesh( int detail )
{
    MeshBuilder  m;
    const int    hi = detail ? 12 : 6, lo = detail ? 7 : 4;
    const ColorS hide{ 122, 40, 34 }, bone{ 236, 222, 190 }, beard{ 84, 44, 30 };
    const JointS armL{ PART_ARM_L, 0.6f, 0.0f }, armR{ PART_ARM_R, 0.6f, 0.0f }, head{ PART_HEAD, 0.66f, 0.0f };
    for ( int s : { -1, 1 } )
    {
        const JointS leg{ s < 0 ? PART_LEG_L : PART_LEG_R, 0.27f, 0.0f };
        const float  x = 0.13f * float( s );
        m.tube( { x, 0.0f, 0.0f }, { x, 0.3f, 0.0f }, 0.1f, 0.12f, lo, ColorS{ 80, 54, 42 }, leg );
        if ( detail ) m.ellipsoid( { x, 0.055f, -0.05f }, { 0.11f, 0.065f, 0.15f }, 9, 4, Boot, leg );
    }
    m.ellipsoid( { 0.0f, 0.46f, 0.0f }, { 0.31f, 0.27f, 0.25f }, hi, lo, hide );
    m.tube( { 0.0f, 0.33f, 0.0f }, { 0.0f, 0.4f, 0.0f }, 0.285f, 0.308f, hi, ColorS{ 60, 40, 30 } );
    if ( detail ) m.box( { 0.0f, 0.365f, -0.3f }, { 0.055f, 0.045f, 0.02f }, ColorS{ 255, 206, 74 }, {}, 0.012f );
    for ( int s : { -1, 1 } ) m.ellipsoid( { 0.3f * float( s ), 0.62f, 0.0f }, { 0.125f, 0.1f, 0.13f }, hi, lo, Tint, s < 0 ? armL : armR );
    m.tube( { -0.31f, 0.6f, 0.0f }, { -0.42f, 0.3f, -0.08f }, 0.085f, 0.075f, lo, Skin, armL );
    m.tube( { 0.31f, 0.6f, 0.0f }, { 0.42f, 0.4f, -0.22f }, 0.085f, 0.075f, lo, Skin, armR );
    m.ellipsoid( { -0.425f, 0.27f, -0.09f }, { 0.085f, 0.085f, 0.085f }, lo, 5, Skin, armL );
    m.ellipsoid( { 0.425f, 0.38f, -0.24f }, { 0.085f, 0.085f, 0.085f }, lo, 5, Skin, armR );
    m.tube( { 0.42f, 0.22f, -0.2f }, { 0.46f, 0.92f, -0.36f }, 0.03f, 0.034f, lo, Wood, armR );
    m.box( { 0.46f, 0.96f, -0.37f }, { 0.12f, 0.085f, 0.19f }, Iron, armR, 0.03f );
    m.ellipsoid( { 0.0f, 0.77f, -0.05f }, { 0.165f, 0.155f, 0.155f }, hi, lo, Skin, head );
    m.ellipsoid( { 0.0f, 0.68f, -0.13f }, { 0.155f, 0.13f, 0.12f }, hi, lo, beard, head );
    if ( detail )
    {
        for ( int s : { -1, 1 } )
        {
            const float x = 0.062f * float( s );
            m.ellipsoid( { x, 0.795f, -0.195f }, { 0.027f, 0.026f, 0.014f }, 7, 4, ColorS{ 255, 232, 130 }, head );
            m.ellipsoid( { x * 0.92f, 0.79f, -0.208f }, { 0.012f, 0.015f, 0.008f }, 5, 3, Eye, head );
            m.tube( { x * 0.3f, 0.812f, -0.207f }, { x * 1.8f, 0.86f, -0.18f }, 0.02f, 0.014f, 5, beard, head );
        }
        m.ellipsoid( { 0.0f, 0.765f, -0.21f }, { 0.036f, 0.032f, 0.036f }, 7, 5, ColorS{ 222, 138, 104 }, head );
    }
    m.ellipsoid( { 0.0f, 0.825f, -0.03f }, { 0.205f, 0.18f, 0.2f }, hi, lo, Tint, head, 0.0f, 0.5f );
    m.ellipsoid( { 0.0f, 0.825f, -0.03f }, { 0.232f, 0.035f, 0.226f }, hi, 3, TintDark, head );
    for ( int s : { -1, 1 } )
    {
        const float x = float( s );
        m.tube( { 0.17f * x, 0.88f, -0.03f }, { 0.31f * x, 0.94f, -0.05f }, 0.052f, 0.042f, lo, bone, head );
        m.tube( { 0.31f * x, 0.94f, -0.05f }, { 0.37f * x, 1.1f, -0.08f }, 0.042f, 0.0f, lo, bone, head );
    }
    return m;
}

MeshBuilder bossMesh()
{
    // The brute once more, with a cloak, a crown of spikes and an iron chest.
    MeshBuilder  m = bruteMesh( 1 );
    const JointS head{ PART_HEAD, 0.66f, 0.0f };
    const ColorS gold{ 255, 200, 70 };
    for ( int k = 0; k < 7; k++ )
    {
        const float a = Pi * ( 0.08f + 0.84f * float( k ) / 6.0f ) + Pi;
        m.tube( { 0.16f * std::cos( a ), 0.93f, -0.03f + 0.16f * std::sin( a ) }, { 0.2f * std::cos( a ), 1.08f, -0.03f + 0.2f * std::sin( a ) }, 0.03f, 0.0f, 6, gold, head );
    }
    m.ellipsoid( { 0.0f, 0.52f, -0.13f }, { 0.2f, 0.15f, 0.16f }, 14, 8, Iron );
    m.ellipsoid( { 0.0f, 0.52f, -0.27f }, { 0.055f, 0.055f, 0.03f }, 10, 5, ColorS{ 255, 96, 70 } );
    // The cloak hangs from the shoulders behind him.
    const int cols = 8, rows = 6;
    for ( int side = 0; side < 2; side++ )
    {
        auto at = [&]( int i, int j )
        {
            const float u = -1.0f + 2.0f * float( i ) / cols, v = float( j ) / rows;
            return Vec3S{ u * ( 0.3f + 0.13f * v ), 0.68f - 0.6f * v, 0.2f + 0.14f * v + 0.05f * std::cos( u * 7.0f ) * v - 0.06f * u * u + ( side ? 0.012f : 0.0f ) };
        };
        for ( int i = 0; i < cols; i++ )
        {
            for ( int j = 0; j < rows; j++ )
            {
                const JointS cloth{ PART_CLOTH, 0.68f, 0.2f };
                if ( side ) m.quad( at( i, j ), at( i, j + 1 ), at( i + 1, j + 1 ), at( i + 1, j ), ColorS{ 150, 26, 30 }, cloth );
                else m.quad( at( i, j ), at( i + 1, j ), at( i + 1, j + 1 ), at( i, j + 1 ), ColorS{ 70, 18, 24 }, cloth );
            }
        }
    }
    return m;
}

MeshBuilder gateMesh()
{
    MeshBuilder  m;
    const JointS still{ PART_STILL };
    m.box( { 0.0f, 0.92f, 0.0f }, { 1.78f, 0.72f, 0.05f }, Tint, still, 0.03f );
    // A lighter frame, feet at the sides.
    const ColorS frame{ 235, 240, 255, 150 };
    m.box( { 0.0f, 1.62f, 0.0f }, { 1.86f, 0.055f, 0.09f }, frame, still, 0.02f );
    m.box( { 0.0f, 0.22f, 0.0f }, { 1.86f, 0.055f, 0.09f }, frame, still, 0.02f );
    for ( int s : { -1, 1 } )
    {
        m.box( { 1.83f * float( s ), 0.86f, 0.0f }, { 0.055f, 0.82f, 0.09f }, frame, still, 0.02f );
        m.box( { 1.83f * float( s ), 0.05f, 0.0f }, { 0.12f, 0.05f, 0.26f }, TintDark, still, 0.02f );
    }
    return m;
}

MeshBuilder steelMesh( float width, float height )
{
    MeshBuilder  m;
    const JointS still{ PART_STILL };
    const ColorS plate{ 78, 82, 92 }, edge{ 58, 61, 70 }, black{ 30, 30, 34 }, yellow{ 255, 196, 30 };
    const float  w = 0.5f * width;
    m.box( { 0.0f, 0.5f * height, 0.0f }, { w, 0.5f * height, 0.14f }, plate, still, 0.03f );
    for ( int s : { -1, 1 } )
    {
        m.box( { ( w - 0.1f ) * float( s ), 0.5f * height, 0.0f }, { 0.13f, 0.5f * height + 0.06f, 0.21f }, edge, still, 0.04f );
        for ( int k = 0; k < 3; k++ )
        {
            m.ellipsoid( { ( w - 0.1f ) * float( s ), height * ( 0.2f + 0.3f * float( k ) ), 0.21f }, { 0.055f, 0.055f, 0.03f }, 8, 4, ColorS{ 140, 146, 158 }, still );
        }
    }
    // Warning stripes along the top and the bottom.
    for ( float y : { 0.02f, height - 0.27f } )
    {
        const float h = 0.25f, z = 0.155f, step = 0.3f;
        m.box( { 0.0f, y + 0.5f * h, 0.0f }, { w - 0.22f, 0.5f * h, z - 0.004f }, black, still );
        for ( float x = -w + 0.26f; x < w - 0.24f - 1.4f * step; x += 2.0f * step )
        {
            m.quad( { x, y, z }, { x + step, y, z }, { x + step + 0.4f * step + 0.05f, y + h, z }, { x + 0.4f * step + 0.05f, y + h, z }, yellow, still );
        }
    }
    return m;
}

MeshBuilder bannerMesh()
{
    MeshBuilder  m;
    const JointS still{ PART_STILL }, cloth{ PART_CLOTH, 0.0f, 0.0f };
    m.tube( { -1.15f, 0.0f, 0.1f }, { 1.15f, 0.0f, 0.1f }, 0.07f, 0.07f, 8, Wood, still );
    for ( int s : { -1, 1 } ) m.ellipsoid( { 1.2f * float( s ), 0.0f, 0.1f }, { 0.12f, 0.12f, 0.12f }, 8, 5, ColorS{ 255, 206, 74 }, still );
    const int cols = 6, rows = 8;
    auto      at = [&]( int i, int j )
    {
        const float u = -1.0f + 2.0f * float( i ) / cols, v = float( j ) / rows;
        // Swallow-tailed at the bottom.
        return Vec3S{ u, -v * ( 3.6f + ( j == rows ? 0.75f * std::fabs( u ) : 0.0f ) ), 0.1f + 0.06f * std::sin( 3.0f * u ) };
    };
    for ( int i = 0; i < cols; i++ )
    {
        for ( int j = 0; j < rows; j++ )
        {
            const bool band = j == 1 || i == 0 || i == cols - 1;
            m.quad( at( i, j + 1 ), at( i + 1, j + 1 ), at( i + 1, j ), at( i, j ), band ? ColorS{ 255, 214, 110, 60 } : Tint, cloth );
        }
    }
    return m;
}

MeshBuilder bombMesh()
{
    MeshBuilder  m;
    const JointS still{ PART_STILL };
    m.ellipsoid( { 0.0f, 0.0f, 0.0f }, { 0.22f, 0.5f, 0.22f }, 12, 8, ColorS{ 70, 78, 92 }, still );
    m.tube( { 0.0f, -0.12f, 0.0f }, { 0.0f, -0.02f, 0.0f }, 0.226f, 0.228f, 12, ColorS{ 255, 96, 70 }, still );
    m.box( { 0.0f, 0.5f, 0.0f }, { 0.24f, 0.13f, 0.015f }, Iron, still );
    m.box( { 0.0f, 0.5f, 0.0f }, { 0.015f, 0.13f, 0.24f }, Iron, still );
    return m;
}

} // namespace headcount
