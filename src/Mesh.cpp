/**
 * @file Mesh.cpp
 * @brief Building the figures; see Mesh.h.
 * @author Rene Weller
 */
#include "Mesh.h"

#include <algorithm>
#include <cmath>

namespace adinfantry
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

const JointS LegL{ PART_LEG_L, 0.33f, 0.0f }, LegR{ PART_LEG_R, 0.33f, 0.0f };
const JointS Head{ PART_HEAD, 0.62f, 0.0f }, Gun{ PART_GUN, 0.5f, 0.0f };

/// What every toy soldier of the squad has: legs, tunic, face, both hands before the chest.
void soldier( MeshBuilder &m )
{
    for ( int s : { -1, 1 } )
    {
        const JointS &leg = s < 0 ? LegL : LegR;
        const float   x = 0.085f * float( s );
        m.tube( { x, 0.09f, 0.0f }, { x, 0.36f, 0.0f }, 0.066f, 0.082f, 8, TintDark, leg );
        m.ellipsoid( { x, 0.06f, -0.03f }, { 0.078f, 0.062f, 0.115f }, 9, 5, Boot, leg );
    }
    m.ellipsoid( { 0.0f, 0.47f, 0.0f }, { 0.175f, 0.195f, 0.145f }, 14, 9, Tint );
    m.tube( { 0.0f, 0.375f, 0.0f }, { 0.0f, 0.415f, 0.0f }, 0.172f, 0.176f, 14, Boot );
    m.ellipsoid( { 0.0f, 0.76f, 0.0f }, { 0.165f, 0.16f, 0.16f }, 14, 9, Skin, Head );
    for ( int s : { -1, 1 } ) m.ellipsoid( { 0.06f * float( s ), 0.745f, -0.152f }, { 0.02f, 0.03f, 0.014f }, 6, 4, Eye, Head );
    m.tube( { 0.17f, 0.56f, 0.0f }, { 0.13f, 0.47f, -0.2f }, 0.06f, 0.048f, 8, Tint, Gun );
    m.tube( { -0.17f, 0.56f, 0.0f }, { 0.05f, 0.48f, -0.33f }, 0.06f, 0.046f, 8, Tint, Gun );
    m.ellipsoid( { 0.13f, 0.47f, -0.21f }, { 0.05f, 0.05f, 0.05f }, 7, 5, Skin, Gun );
    m.ellipsoid( { 0.06f, 0.48f, -0.34f }, { 0.05f, 0.05f, 0.05f }, 7, 5, Skin, Gun );
}

/// The soldiers' round helmet. @param[in] top its colour @param[in] brim the brim's
void helmet( MeshBuilder &m, ColorS top, ColorS brim )
{
    m.ellipsoid( { 0.0f, 0.785f, 0.005f }, { 0.2f, 0.2f, 0.205f }, 16, 7, top, Head, 0.0f, 0.5f );
    m.ellipsoid( { 0.0f, 0.785f, 0.005f }, { 0.232f, 0.035f, 0.238f }, 16, 5, brim, Head );
}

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
    const JointS head = Head, gun = Gun;
    if ( rank <= 1 )
    {
        // A toy soldier: big helmet, round face, backpack, both hands at the gun.
        const ColorS pack = rank ? ColorS{ 120, 84, 44 } : ColorS{ 92, 104, 78 };
        soldier( m );
        helmet( m, Tint, TintDark );
        m.box( { 0.0f, 0.5f, 0.165f }, { 0.115f, 0.125f, 0.065f }, pack, {}, 0.03f );
        m.tube( { -0.1f, 0.655f, 0.165f }, { 0.1f, 0.655f, 0.165f }, 0.042f, 0.042f, 8, ColorS{ 196, 178, 132 } );
        if ( rank )
        {
            m.tube( { 0.0f, 0.815f, 0.005f }, { 0.0f, 0.85f, 0.005f }, 0.207f, 0.199f, 16, ColorS{ 255, 206, 74 }, head );
            m.ellipsoid( { 0.0f, 0.99f, 0.005f }, { 0.035f, 0.05f, 0.035f }, 8, 5, ColorS{ 255, 206, 74 }, head );
        }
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

MeshBuilder specialistMesh( int trade )
{
    MeshBuilder  m;
    const ColorS white{ 244, 246, 250 }, red{ 226, 40, 40 }, orange{ 255, 128, 34 };
    soldier( m );
    if ( trade == 0 )
    {
        // The sharpshooter: a hood, a short cape and a rifle longer than he is.
        const ColorS green{ 78, 112, 66 }, dark{ 56, 84, 50 };
        m.ellipsoid( { 0.0f, 0.79f, 0.03f }, { 0.2f, 0.21f, 0.2f }, 14, 7, green, Head, 0.0f, 0.62f );
        m.tube( { 0.0f, 0.95f, 0.06f }, { 0.0f, 1.02f, 0.2f }, 0.08f, 0.0f, 8, green, Head );
        m.tube( { 0.0f, 0.63f, 0.01f }, { 0.0f, 0.42f, 0.05f }, 0.13f, 0.215f, 14, dark );
        m.box( { 0.1f, 0.51f, -0.22f }, { 0.024f, 0.04f, 0.2f }, Wood, Gun, 0.008f );
        m.tube( { 0.1f, 0.525f, -0.4f }, { 0.1f, 0.525f, -1.05f }, 0.015f, 0.013f, 7, Iron, Gun );
        m.tube( { 0.1f, 0.525f, -1.0f }, { 0.1f, 0.525f, -1.09f }, 0.024f, 0.024f, 7, Dark, Gun );
        m.tube( { 0.1f, 0.6f, -0.14f }, { 0.1f, 0.6f, -0.34f }, 0.026f, 0.032f, 8, Dark, Gun );
        m.ellipsoid( { 0.1f, 0.6f, -0.342f }, { 0.026f, 0.026f, 0.008f }, 8, 4, ColorS{ 120, 226, 255 }, Gun );
        return m;
    }
    if ( trade == 1 )
    {
        // The flamethrower: two tanks, a welder's mask, a short thick barrel with a pilot light.
        helmet( m, orange, ColorS{ 96, 62, 44 } );
        m.box( { 0.0f, 0.735f, -0.15f }, { 0.12f, 0.075f, 0.035f }, Dark, Head, 0.02f );
        m.box( { 0.0f, 0.755f, -0.187f }, { 0.08f, 0.022f, 0.006f }, ColorS{ 255, 190, 70 }, Head );
        for ( int s : { -1, 1 } )
        {
            const float x = 0.085f * float( s );
            m.tube( { x, 0.36f, 0.2f }, { x, 0.68f, 0.2f }, 0.08f, 0.08f, 12, red );
            m.ellipsoid( { x, 0.68f, 0.2f }, { 0.08f, 0.06f, 0.08f }, 12, 5, red );
            m.tube( { x, 0.5f, 0.2f }, { x, 0.54f, 0.2f }, 0.084f, 0.084f, 12, ColorS{ 255, 206, 74 } );
        }
        m.tube( { 0.1f, 0.5f, 0.0f }, { 0.1f, 0.5f, -0.42f }, 0.045f, 0.045f, 9, Dark, Gun );
        m.tube( { 0.1f, 0.5f, -0.42f }, { 0.1f, 0.5f, -0.58f }, 0.038f, 0.062f, 9, Iron, Gun );
        m.ellipsoid( { 0.1f, 0.44f, -0.58f }, { 0.022f, 0.022f, 0.035f }, 7, 4, ColorS{ 255, 170, 60 }, Gun );
        return m;
    }
    // The medic: a white helmet and a white pack with red crosses, a short carbine.
    helmet( m, white, ColorS{ 214, 218, 226 } );
    m.box( { 0.0f, 0.9f, -0.155f }, { 0.055f, 0.018f, 0.02f }, red, Head );
    m.box( { 0.0f, 0.9f, -0.158f }, { 0.018f, 0.055f, 0.02f }, red, Head );
    m.box( { 0.0f, 0.51f, 0.18f }, { 0.15f, 0.15f, 0.08f }, white, {}, 0.03f );
    m.box( { 0.0f, 0.51f, 0.262f }, { 0.09f, 0.03f, 0.006f }, red );
    m.box( { 0.0f, 0.51f, 0.263f }, { 0.03f, 0.09f, 0.006f }, red );
    m.box( { -0.178f, 0.58f, 0.0f }, { 0.012f, 0.05f, 0.05f }, white );
    m.box( { 0.1f, 0.51f, -0.22f }, { 0.024f, 0.034f, 0.13f }, Dark, Gun, 0.008f );
    m.tube( { 0.1f, 0.52f, -0.34f }, { 0.1f, 0.52f, -0.48f }, 0.016f, 0.016f, 7, Iron, Gun );
    return m;
}

MeshBuilder crowdMesh( int detail, bool arms )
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
    if ( arms )
    {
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

MeshBuilder shieldMesh( int detail )
{
    MeshBuilder  m = crowdMesh( detail );
    const ColorS plate{ 128, 134, 148 }, rim{ 70, 74, 84 }, gold{ 255, 206, 74 };
    if ( detail == 0 )
    {
        m.box( { 0.0f, 0.4f, -0.3f }, { 0.27f, 0.36f, 0.03f }, plate );
        return m;
    }
    m.box( { 0.0f, 0.4f, -0.3f }, { 0.28f, 0.37f, 0.026f }, rim, {}, 0.012f );
    m.box( { 0.0f, 0.4f, -0.32f }, { 0.235f, 0.325f, 0.024f }, plate, {}, 0.012f );
    m.box( { 0.0f, 0.4f, -0.345f }, { 0.05f, 0.32f, 0.01f }, Tint );
    m.box( { 0.0f, 0.46f, -0.347f }, { 0.23f, 0.045f, 0.01f }, Tint );
    m.ellipsoid( { 0.0f, 0.46f, -0.35f }, { 0.085f, 0.085f, 0.05f }, detail == 2 ? 12 : 7, detail == 2 ? 6 : 4, gold );
    if ( detail == 2 )
    {
        for ( int s : { -1, 1 } ) for ( float y : { 0.12f, 0.68f } ) m.ellipsoid( { 0.2f * float( s ), y, -0.345f }, { 0.022f, 0.022f, 0.014f }, 6, 4, gold );
    }
    return m;
}

MeshBuilder runnerMesh( int detail )
{
    MeshBuilder  m;
    const int    hi = detail ? 10 : 6, lo = detail ? 6 : 3;
    const ColorS shirt{ 255, 176, 40 }, cloth{ 120, 30, 28 }, wing{ 250, 250, 244 }, hair{ 60, 34, 26 };
    const JointS armL{ PART_ARM_L, 0.54f, -0.04f }, armR{ PART_ARM_R, 0.54f, -0.04f }, head{ PART_HEAD, 0.6f, -0.05f };
    for ( int s : { -1, 1 } )
    {
        const JointS leg{ s < 0 ? PART_LEG_L : PART_LEG_R, 0.34f, 0.0f };
        const float  x = 0.075f * float( s );
        m.tube( { x, 0.02f, 0.03f }, { x, 0.2f, -0.02f }, 0.045f, 0.055f, detail ? 7 : 4, Skin, leg );
        m.tube( { x, 0.18f, -0.02f }, { x, 0.37f, 0.0f }, 0.06f, 0.075f, detail ? 7 : 4, cloth, leg );
        if ( detail ) m.ellipsoid( { x, 0.035f, -0.03f }, { 0.055f, 0.04f, 0.1f }, 7, 4, Boot, leg );
    }
    // Leaning into the run.
    m.ellipsoid( { 0.0f, 0.46f, -0.03f }, { 0.145f, 0.2f, 0.125f }, hi, lo, shirt );
    m.tube( { 0.0f, 0.35f, -0.01f }, { 0.0f, 0.4f, -0.015f }, 0.142f, 0.148f, hi, cloth );
    for ( int s : { -1, 1 } )
    {
        const JointS &arm = s < 0 ? armL : armR;
        const float   x = float( s );
        m.tube( { 0.14f * x, 0.56f, -0.04f }, { 0.22f * x, 0.42f, 0.1f }, 0.045f, 0.04f, detail ? 7 : 4, Skin, arm );
        m.tube( { 0.22f * x, 0.42f, 0.1f }, { 0.24f * x, 0.4f, 0.4f }, 0.024f, 0.0f, 4, Iron, arm );
    }
    m.ellipsoid( { 0.0f, 0.7f, -0.09f }, { 0.145f, 0.14f, 0.14f }, hi, lo, Skin, head );
    if ( detail )
    {
        m.ellipsoid( { 0.0f, 0.69f, -0.02f }, { 0.15f, 0.12f, 0.12f }, hi, 5, hair, head );
        for ( int s : { -1, 1 } )
        {
            const float x = 0.052f * float( s );
            m.ellipsoid( { x, 0.715f, -0.222f }, { 0.022f, 0.02f, 0.012f }, 6, 4, ColorS{ 250, 246, 236 }, head );
            m.ellipsoid( { x, 0.712f, -0.232f }, { 0.01f, 0.013f, 0.008f }, 5, 3, Eye, head );
            m.tube( { x * 0.35f, 0.728f, -0.234f }, { x * 1.75f, 0.76f, -0.215f }, 0.013f, 0.01f, 4, Eye, head );
        }
    }
    m.ellipsoid( { 0.0f, 0.735f, -0.07f }, { 0.175f, 0.165f, 0.175f }, hi, lo, Tint, head, 0.0f, 0.5f );
    for ( int s : { -1, 1 } )
    {
        // Wings on the helmet: the quick ones are known by them from afar.
        const float x = float( s );
        m.ellipsoid( { 0.2f * x, 0.87f, 0.0f }, { 0.025f, 0.16f, 0.07f }, detail ? 8 : 5, detail ? 5 : 3, wing, head );
        if ( detail ) m.ellipsoid( { 0.205f * x, 0.82f, 0.07f }, { 0.02f, 0.11f, 0.055f }, 8, 5, wing, head );
    }
    return m;
}

MeshBuilder carrierMesh( int detail )
{
    MeshBuilder  m = crowdMesh( detail ? 2 : 1, false );
    const ColorS stave{ 255, 188, 46 }, hoop{ 40, 38, 44 }, tunic{ 150, 34, 30 };
    const int    n = detail ? 14 : 8;
    for ( int s : { -1, 1 } )
    {
        const float x = float( s );
        m.tube( { 0.18f * x, 0.55f, 0.0f }, { 0.27f * x, 0.8f, -0.03f }, 0.058f, 0.05f, detail ? 7 : 4, tunic );
        m.tube( { 0.27f * x, 0.8f, -0.03f }, { 0.22f * x, 1.08f, -0.03f }, 0.048f, 0.045f, detail ? 7 : 4, Skin );
    }
    // The barrel lies across, thick in the middle, black hoops around it.
    const float y = 1.27f, z = -0.02f;
    m.tube( { -0.34f, y, z }, { 0.0f, y, z }, 0.19f, 0.235f, n, stave );
    m.tube( { 0.0f, y, z }, { 0.34f, y, z }, 0.235f, 0.19f, n, stave );
    for ( float x : { -0.27f, -0.02f, 0.23f } ) m.tube( { x, y, z }, { x + 0.05f, y, z }, x == -0.02f ? 0.242f : 0.215f, x == -0.02f ? 0.242f : 0.215f, n, hoop );
    if ( detail ) m.tube( { 0.1f, y + 0.2f, z }, { 0.16f, y + 0.36f, z + 0.03f }, 0.014f, 0.012f, 5, ColorS{ 236, 226, 200 } );
    return m;
}

namespace
{

/// What tells the big ones apart.
struct LookS
{
    ColorS m_skin = Skin, m_hide{ 122, 40, 34 }, m_belt{ 60, 40, 30 }, m_legs{ 80, 54, 42 }, m_beard{ 84, 44, 30 }, m_bone{ 236, 222, 190 };
    ColorS m_eyes{ 255, 232, 130 }, m_nose{ 222, 138, 104 }, m_shaft = Wood, m_hammer = Iron;
    bool   m_helmet = true;   ///< with horns
};

MeshBuilder brute( int detail, const LookS &look )
{
    MeshBuilder  m;
    const int    hi = detail ? 12 : 6, lo = detail ? 7 : 4;
    const ColorS hide = look.m_hide, bone = look.m_bone, beard = look.m_beard;
    const JointS armL{ PART_ARM_L, 0.6f, 0.0f }, armR{ PART_ARM_R, 0.6f, 0.0f }, head{ PART_HEAD, 0.66f, 0.0f };
    for ( int s : { -1, 1 } )
    {
        const JointS leg{ s < 0 ? PART_LEG_L : PART_LEG_R, 0.27f, 0.0f };
        const float  x = 0.13f * float( s );
        m.tube( { x, 0.0f, 0.0f }, { x, 0.3f, 0.0f }, 0.1f, 0.12f, lo, look.m_legs, leg );
        if ( detail ) m.ellipsoid( { x, 0.055f, -0.05f }, { 0.11f, 0.065f, 0.15f }, 9, 4, Boot, leg );
    }
    m.ellipsoid( { 0.0f, 0.46f, 0.0f }, { 0.31f, 0.27f, 0.25f }, hi, lo, hide );
    m.tube( { 0.0f, 0.33f, 0.0f }, { 0.0f, 0.4f, 0.0f }, 0.285f, 0.308f, hi, look.m_belt );
    if ( detail ) m.box( { 0.0f, 0.365f, -0.3f }, { 0.055f, 0.045f, 0.02f }, ColorS{ 255, 206, 74 }, {}, 0.012f );
    for ( int s : { -1, 1 } ) m.ellipsoid( { 0.3f * float( s ), 0.62f, 0.0f }, { 0.125f, 0.1f, 0.13f }, hi, lo, Tint, s < 0 ? armL : armR );
    m.tube( { -0.31f, 0.6f, 0.0f }, { -0.42f, 0.3f, -0.08f }, 0.085f, 0.075f, lo, look.m_skin, armL );
    m.tube( { 0.31f, 0.6f, 0.0f }, { 0.42f, 0.4f, -0.22f }, 0.085f, 0.075f, lo, look.m_skin, armR );
    m.ellipsoid( { -0.425f, 0.27f, -0.09f }, { 0.085f, 0.085f, 0.085f }, lo, 5, look.m_skin, armL );
    m.ellipsoid( { 0.425f, 0.38f, -0.24f }, { 0.085f, 0.085f, 0.085f }, lo, 5, look.m_skin, armR );
    m.tube( { 0.42f, 0.22f, -0.2f }, { 0.46f, 0.92f, -0.36f }, 0.03f, 0.034f, lo, look.m_shaft, armR );
    m.box( { 0.46f, 0.96f, -0.37f }, { 0.12f, 0.085f, 0.19f }, look.m_hammer, armR, 0.03f );
    m.ellipsoid( { 0.0f, 0.77f, -0.05f }, { 0.165f, 0.155f, 0.155f }, hi, lo, look.m_skin, head );
    m.ellipsoid( { 0.0f, 0.68f, -0.13f }, { 0.155f, 0.13f, 0.12f }, hi, lo, beard, head );
    if ( detail )
    {
        for ( int s : { -1, 1 } )
        {
            const float x = 0.062f * float( s );
            m.ellipsoid( { x, 0.795f, -0.195f }, { 0.027f, 0.026f, 0.014f }, 7, 4, look.m_eyes, head );
            m.ellipsoid( { x * 0.92f, 0.79f, -0.208f }, { 0.012f, 0.015f, 0.008f }, 5, 3, Eye, head );
            m.tube( { x * 0.3f, 0.812f, -0.207f }, { x * 1.8f, 0.86f, -0.18f }, 0.02f, 0.014f, 5, beard, head );
        }
        m.ellipsoid( { 0.0f, 0.765f, -0.21f }, { 0.036f, 0.032f, 0.036f }, 7, 5, look.m_nose, head );
    }
    if ( !look.m_helmet ) return m;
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

} // namespace

MeshBuilder bruteMesh( int detail )
{
    return brute( detail, {} );
}

MeshBuilder bossMesh( int kind )
{
    // The brute once more, each kind with its own skin, its own headgear and its own cloak.
    LookS  look;
    ColorS cloak{ 150, 26, 30 }, lining{ 70, 18, 24 }, chest = Iron, gem{ 255, 96, 70 };
    if ( kind == 1 )
    {
        look.m_skin = { 176, 112, 66 };
        look.m_hide = { 214, 160, 84 };
        look.m_belt = { 112, 52, 34 };
        look.m_legs = { 226, 196, 142 };
        look.m_beard = { 52, 34, 28 };
        look.m_nose = { 150, 88, 54 };
        look.m_hammer = { 196, 148, 82 };
        look.m_helmet = false;
        cloak = { 222, 172, 92 };
        lining = { 138, 66, 36 };
        chest = { 208, 156, 60 };
        gem = { 60, 200, 190 };
    }
    if ( kind == 2 )
    {
        look.m_skin = { 122, 178, 222 };
        look.m_hide = { 232, 240, 248 };
        look.m_belt = { 60, 92, 140 };
        look.m_legs = { 70, 108, 160 };
        look.m_beard = { 246, 250, 255 };
        look.m_eyes = { 210, 250, 255 };
        look.m_nose = { 92, 146, 206 };
        look.m_shaft = { 96, 130, 170 };
        look.m_hammer = { 168, 226, 250 };
        look.m_helmet = false;
        cloak = { 226, 236, 248 };
        lining = { 74, 120, 180 };
        chest = { 44, 92, 168 };
        gem = { 150, 244, 255 };
    }
    if ( kind == 3 )
    {
        look.m_skin = { 66, 52, 52 };
        look.m_hide = { 44, 36, 38 };
        look.m_belt = { 255, 120, 24 };
        look.m_legs = { 52, 42, 42 };
        look.m_beard = { 255, 138, 26 };
        look.m_eyes = { 255, 236, 120 };
        look.m_nose = { 92, 64, 58 };
        look.m_shaft = { 40, 34, 36 };
        look.m_hammer = { 255, 104, 20 };
        look.m_helmet = false;
        cloak = { 214, 62, 16 };
        lining = { 60, 24, 22 };
        chest = { 58, 50, 54 };
        gem = { 255, 214, 70 };
    }
    MeshBuilder  m = brute( 1, look );
    const JointS head{ PART_HEAD, 0.66f, 0.0f }, armL{ PART_ARM_L, 0.6f, 0.0f }, armR{ PART_ARM_R, 0.6f, 0.0f };
    if ( kind == 0 )
    {
        const ColorS gold{ 255, 200, 70 };
        for ( int k = 0; k < 7; k++ )
        {
            const float a = Pi * ( 0.08f + 0.84f * float( k ) / 6.0f ) + Pi;
            m.tube( { 0.16f * std::cos( a ), 0.93f, -0.03f + 0.16f * std::sin( a ) }, { 0.2f * std::cos( a ), 1.08f, -0.03f + 0.2f * std::sin( a ) }, 0.03f, 0.0f, 6, gold, head );
        }
    }
    if ( kind == 1 )
    {
        // A turban of three rolls with a jewel, its end down the neck.
        const ColorS cloth{ 244, 232, 206 }, fold{ 214, 190, 148 };
        m.ellipsoid( { 0.0f, 0.86f, -0.02f }, { 0.215f, 0.085f, 0.21f }, 16, 7, cloth, head );
        m.ellipsoid( { 0.015f, 0.93f, -0.01f }, { 0.195f, 0.08f, 0.19f }, 16, 7, fold, head );
        m.ellipsoid( { -0.01f, 0.99f, 0.0f }, { 0.145f, 0.075f, 0.145f }, 14, 7, cloth, head );
        m.ellipsoid( { 0.0f, 0.9f, -0.225f }, { 0.04f, 0.05f, 0.03f }, 9, 6, gem, head );
        m.tube( { 0.0f, 1.0f, -0.17f }, { 0.0f, 1.2f, -0.12f }, 0.02f, 0.045f, 6, ColorS{ 236, 84, 54 }, head );
        m.tube( { 0.1f, 0.84f, 0.17f }, { 0.13f, 0.6f, 0.25f }, 0.05f, 0.03f, 7, fold, head );
    }
    if ( kind == 2 )
    {
        // Icicles for a crown, and more of them on the shoulders and the hammer.
        const ColorS ice{ 190, 236, 255 }, deep{ 110, 190, 240 };
        m.ellipsoid( { 0.0f, 0.83f, 0.0f }, { 0.185f, 0.14f, 0.18f }, 14, 7, ColorS{ 246, 250, 255 }, head, 0.0f, 0.55f );
        for ( int k = 0; k < 9; k++ )
        {
            const float a = 2.0f * Pi * float( k ) / 9.0f, h = k % 2 ? 0.17f : 0.3f;
            m.tube( { 0.14f * std::cos( a ), 0.86f, -0.02f + 0.14f * std::sin( a ) }, { 0.21f * std::cos( a ), 0.9f + h, -0.02f + 0.21f * std::sin( a ) }, 0.045f, 0.0f, 5, k % 2 ? deep : ice, head );
        }
        for ( int s : { -1, 1 } )
        {
            for ( int k = 0; k < 4; k++ )
            {
                const float u = float( k ) / 3.0f - 0.5f, x = float( s );
                m.tube( { ( 0.3f + 0.05f * std::fabs( u ) ) * x, 0.68f, 0.16f * u }, { ( 0.38f + 0.06f * float( k % 2 ) ) * x, 0.86f - 0.1f * std::fabs( u ), 0.24f * u }, 0.042f, 0.0f, 5, k % 2 ? deep : ice, s < 0 ? armL : armR );
            }
            m.tube( { 0.46f, 0.96f, -0.37f + 0.17f * float( s ) }, { 0.46f, 0.98f, -0.37f + 0.34f * float( s ) }, 0.075f, 0.0f, 5, deep, armR );
        }
    }
    if ( kind == 3 )
    {
        // Flames for hair and glowing cracks in the slag of his skin.
        const ColorS hot{ 255, 222, 80 }, warm{ 255, 122, 20 }, red{ 226, 52, 14 };
        for ( int k = 0; k < 13; k++ )
        {
            const float a = 2.4f * float( k ), d = 0.045f * std::sqrt( float( k ) ), h = 0.34f - 0.55f * d - 0.05f * float( k % 3 );
            m.tube( { d * std::cos( a ), 0.86f, 0.01f + d * std::sin( a ) }, { 1.35f * d * std::cos( a ), 0.9f + h, 0.06f + 1.35f * d * std::sin( a ) }, 0.062f, 0.0f, 6, k % 3 == 0 ? hot : k % 3 == 1 ? warm : red, head );
        }
        for ( int k = 0; k < 7; k++ )
        {
            const float a = -2.6f + 0.6f * float( k ), y = 0.42f + 0.05f * float( k * 5 % 4 );
            m.tube( { 0.29f * std::cos( a ), y, 0.235f * std::sin( a ) }, { 0.305f * std::cos( a + 0.22f ), y + 0.11f, 0.245f * std::sin( a + 0.22f ) }, 0.02f, 0.008f, 5, k % 2 ? warm : hot );
        }
        for ( int s : { -1, 1 } )
        {
            for ( int k = 0; k < 3; k++ )
            {
                const float x = float( s );
                m.tube( { ( 0.27f + 0.05f * float( k ) ) * x, 0.69f, 0.07f - 0.07f * float( k ) }, { ( 0.33f + 0.05f * float( k ) ) * x, 0.85f - 0.03f * float( k ), 0.08f - 0.07f * float( k ) }, 0.045f, 0.0f, 5, k == 1 ? hot : warm, s < 0 ? armL : armR );
            }
        }
    }
    m.ellipsoid( { 0.0f, 0.52f, -0.13f }, { 0.2f, 0.15f, 0.16f }, 14, 8, chest );
    m.ellipsoid( { 0.0f, 0.52f, -0.27f }, { 0.055f, 0.055f, 0.03f }, 10, 5, gem );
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
                if ( side ) m.quad( at( i, j ), at( i, j + 1 ), at( i + 1, j + 1 ), at( i + 1, j ), cloak, cloth );
                else m.quad( at( i, j ), at( i + 1, j ), at( i + 1, j + 1 ), at( i, j + 1 ), lining, cloth );
            }
        }
    }
    return m;
}

MeshBuilder gateMesh( float half )
{
    MeshBuilder  m;
    const JointS still{ PART_STILL };
    m.box( { 0.0f, 0.92f, 0.0f }, { half - 0.08f, 0.72f, 0.05f }, Tint, still, 0.03f );
    // A lighter frame, feet at the sides.
    const ColorS frame{ 235, 240, 255, 150 };
    m.box( { 0.0f, 1.62f, 0.0f }, { half, 0.055f, 0.09f }, frame, still, 0.02f );
    m.box( { 0.0f, 0.22f, 0.0f }, { half, 0.055f, 0.09f }, frame, still, 0.02f );
    for ( int s : { -1, 1 } )
    {
        m.box( { ( half - 0.03f ) * float( s ), 0.86f, 0.0f }, { 0.055f, 0.82f, 0.09f }, frame, still, 0.02f );
        m.box( { ( half - 0.03f ) * float( s ), 0.05f, 0.0f }, { 0.12f, 0.05f, 0.26f }, TintDark, still, 0.02f );
    }
    return m;
}

MeshBuilder rockMesh( int kind )
{
    // Rough lumps with few corners.
    static const ColorS Tone[4][4] = { { { 128, 116, 104 }, { 112, 102, 94 }, { 142, 130, 116 }, { 104, 96, 90 } },
                                       { { 206, 158, 92 }, { 186, 138, 78 }, { 222, 178, 112 }, { 168, 122, 68 } },
                                       { { 214, 240, 255 }, { 160, 214, 246 }, { 240, 250, 255 }, { 128, 192, 236 } },
                                       { { 62, 48, 46 }, { 255, 128, 24 }, { 80, 58, 52 }, { 255, 196, 60 } } };
    const ColorS *tone = Tone[kind & 3];
    MeshBuilder   m;
    const JointS  still{ PART_STILL };
    m.ellipsoid( { 0.0f, 0.0f, 0.0f }, { 0.95f, 0.8f, 0.88f }, 7, 5, tone[0], still );
    m.ellipsoid( { 0.38f, 0.22f, 0.25f }, { 0.6f, 0.58f, 0.62f }, 6, 4, tone[1], still );
    m.ellipsoid( { -0.42f, -0.12f, -0.2f }, { 0.58f, 0.62f, 0.6f }, 6, 4, tone[2], still );
    m.ellipsoid( { 0.1f, -0.4f, 0.35f }, { 0.5f, 0.45f, 0.5f }, 5, 4, tone[3], still );
    if ( kind == 2 )
    {
        for ( int k = 0; k < 9; k++ )
        {
            const float y = 1.0f - 2.0f * ( float( k ) + 0.5f ) / 9.0f, r = std::sqrt( 1.0f - y * y ), a = 2.4f * float( k );
            m.tube( { 0.5f * r * std::cos( a ), 0.5f * y, 0.5f * r * std::sin( a ) }, { 1.35f * r * std::cos( a ), 1.35f * y, 1.35f * r * std::sin( a ) }, 0.26f, 0.0f, 5, tone[k % 2 ? 1 : 3], still );
        }
    }
    return m;
}

MeshBuilder moundMesh()
{
    // One large heap with smaller ones around its foot.
    MeshBuilder  m;
    const JointS still{ PART_STILL };
    m.ellipsoid( { 0.0f, 0.0f, 0.0f }, { 1.9f, 0.85f, 1.7f }, 18, 9, Tint, still, 0.0f, 0.55f );
    for ( int k = 0; k < 9; k++ )
    {
        const float a = 2.0f * Pi * float( k ) / 9.0f, r = 1.55f + 0.25f * float( k % 3 ), s = 0.55f + 0.14f * float( k * 7 % 4 );
        m.ellipsoid( { r * std::cos( a ), 0.0f, 0.9f * r * std::sin( a ) }, { s, 0.62f * s, s }, 9, 6, k % 2 ? TintDark : Tint, still, 0.0f, 0.6f );
    }
    return m;
}

MeshBuilder iceMesh( float half )
{
    // Splinters up from the ground and down from the frame; the number between them stays readable.
    MeshBuilder  m;
    const JointS still{ PART_STILL };
    const ColorS pale{ 214, 242, 255 }, clear{ 150, 214, 250 }, deep{ 96, 172, 232 };
    const int    n = int( 9.0f * half );
    for ( int k = 0; k < n; k++ )
    {
        const float  u = ( float( k ) + 0.5f ) / float( n ), x = half * ( 2.0f * u - 1.0f ), odd = float( k * 13 % 7 ) / 6.0f, edge = std::fabs( 2.0f * u - 1.0f );
        const float  up = 0.42f + 0.34f * odd + 0.75f * edge * edge, tilt = 0.12f * ( float( k * 5 % 9 ) / 4.0f - 1.0f );
        const ColorS c = k % 3 == 0 ? pale : k % 3 == 1 ? clear : deep;
        m.tube( { x, 0.0f, 0.16f }, { x + tilt, up, 0.2f + 0.1f * odd }, 0.17f, 0.0f, 5, c, still );
        m.tube( { x, 1.66f, 0.12f }, { x - 0.5f * tilt, 1.28f - 0.22f * odd, 0.16f }, 0.12f, 0.0f, 5, k % 2 ? pale : clear, still );
    }
    m.ellipsoid( { 0.0f, 1.68f, 0.0f }, { half + 0.08f, 0.13f, 0.2f }, 18, 7, ColorS{ 246, 251, 255 }, still );
    for ( int s : { -1, 1 } )
    {
        m.ellipsoid( { ( half - 0.05f ) * float( s ), 0.1f, 0.08f }, { 0.38f, 0.24f, 0.34f }, 10, 6, ColorS{ 240, 248, 255 }, still );
        m.tube( { half * float( s ), 0.1f, 0.05f }, { ( half + 0.05f ) * float( s ), 1.5f, 0.12f }, 0.17f, 0.07f, 6, clear, still );
    }
    return m;
}

MeshBuilder flagMesh()
{
    MeshBuilder  m;
    const JointS still{ PART_STILL };
    m.tube( { 0.0f, 0.0f, 0.0f }, { 0.0f, 2.1f, 0.0f }, 0.045f, 0.035f, 8, Wood, still );
    m.ellipsoid( { 0.0f, 2.14f, 0.0f }, { 0.08f, 0.08f, 0.08f }, 8, 5, ColorS{ 255, 206, 74 }, still );
    const int cols = 6;
    auto      at = [&]( int i, float y, float z ) { const float u = float( i ) / cols; return Vec3S{ 0.04f + 1.15f * u, y - 0.12f * u * ( y > 1.6f ? 1.0f : -1.0f ), 0.07f * std::sin( 5.0f * u ) + z }; };
    for ( int i = 0; i < cols; i++ )
    {
        m.quad( at( i, 1.3f, 0.01f ), at( i + 1, 1.3f, 0.01f ), at( i + 1, 2.0f, 0.01f ), at( i, 2.0f, 0.01f ), Tint, still );
        m.quad( at( i + 1, 1.3f, -0.01f ), at( i, 1.3f, -0.01f ), at( i, 2.0f, -0.01f ), at( i + 1, 2.0f, -0.01f ), TintDark, still );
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

} // namespace adinfantry
