/**
 * @file Renderer.cpp
 * @brief Drawing the world; see Renderer.h.
 * @author Rene Weller
 */
#include "Renderer.h"

#include "Shaders.h"
#include "Stones.h"

#include <raymath.h>
#include <rlgl.h>

#if defined( ADINFANTRY_GLES )
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#define GL_TIME_ELAPSED 0x88BF   // GL_EXT_disjoint_timer_query
#else
#include "external/glad.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>

namespace adinfantry
{

/// The light and the colours of a world.
struct Renderer::ThemeS
{
    Vector3 m_sun, m_sunCol, m_sky, m_bounce;
    Vector3 m_fogCol, m_fogSun, m_top;
    float   m_fogStart, m_fogDensity;
    Vector3 m_floor, m_wall, m_paintL, m_paintR;
    Vector4 m_cover, m_glow;
    Vector3 m_banner;
};

namespace
{

/// The giants' shoulders and helmets, and the earth one of them digs up.
const Vector3 GiantTone[Giants] = { { 0.42f, 0.07f, 0.12f }, { 0.72f, 0.3f, 0.12f }, { 0.55f, 0.78f, 0.95f }, { 0.25f, 0.1f, 0.08f } };
const Vector3 MoundTone{ 0.8f, 0.6f, 0.36f };

const Vector3 TierColor[Tiers] = { { 0.86f, 0.12f, 0.09f }, { 0.98f, 0.46f, 0.06f }, { 0.2f, 0.16f, 0.26f }, { 1.0f, 0.78f, 0.2f }, { 0.45f, 1.0f, 0.92f } };
/// Blue for the first player, green for the second.
const Vector3 RankColor[MaxPlayers][Ranks] = { { { 0.1f, 0.38f, 0.95f }, { 0.08f, 0.3f, 0.86f }, { 0.12f, 0.44f, 1.0f }, { 0.16f, 0.3f, 0.92f } },
                                               { { 0.12f, 0.68f, 0.2f }, { 0.08f, 0.58f, 0.18f }, { 0.16f, 0.76f, 0.24f }, { 0.14f, 0.62f, 0.26f } } };
constexpr float RankSize[Ranks] = { 0.98f, 1.12f, 1.36f, 1.95f };
constexpr float WallTop = 13.0f, WallTopX = 13.4f;

void setVec3( unsigned program, const char *name, Vector3 v )
{
    glUniform3f( glGetUniformLocation( program, name ), v.x, v.y, v.z );
}

void setVec4( unsigned program, const char *name, Vector4 v )
{
    glUniform4f( glGetUniformLocation( program, name ), v.x, v.y, v.z, v.w );
}

void setMatrix( unsigned program, const char *name, const Matrix &m )
{
    glUniformMatrix4fv( glGetUniformLocation( program, name ), 1, GL_FALSE, MatrixToFloatV( m ).v );
}

/// Hit points as they fit on a barrier: 216501 -> 216K, 2060000 -> 2.0M.
std::string shortNumber( int n )
{
    if ( n < 100000 ) return std::to_string( n );
    if ( n < 1000000 ) return std::to_string( n / 1000 ) + "K";
    return std::to_string( n / 1000000 ) + "." + std::to_string( n / 100000 % 10 ) + "M";
}

/// Where the squads are together, for the camera.
float middleOf( const World &world )
{
    float sum = 0.0f;
    int   n = 0;
    for ( int p = 0; p < world.players(); p++ )
    {
        if ( world.squad( p ).m_count <= 0 && n > 0 ) continue;
        sum += world.squad( p ).m_x;
        n++;
    }
    return n ? sum / float( n ) : 0.0f;
}

/// A cheap random number that belongs to an index.
float chance( int i, int k )
{
    uint32_t h = uint32_t( i ) * 374761393u + uint32_t( k ) * 668265263u;
    h = ( h ^ ( h >> 13 ) ) * 1274126177u;
    return float( ( h ^ ( h >> 16 ) ) & 0xffffffu ) / float( 0xffffff );
}

unsigned uploadPicture( const PictureS &p )
{
    unsigned t = 0;
    glGenTextures( 1, &t );
    glBindTexture( GL_TEXTURE_2D, t );
    glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, p.m_size, p.m_size, 0, GL_RGBA, GL_UNSIGNED_BYTE, p.m_pixels.data() );
    glGenerateMipmap( GL_TEXTURE_2D );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
    glTexParameterf( GL_TEXTURE_2D, 0x84FE, 8.0f );   // GL_TEXTURE_MAX_ANISOTROPY_EXT: the floor is seen at a flat angle
    glGetError();                                     // where the extension is missing
    glBindTexture( GL_TEXTURE_2D, 0 );
    return t;
}

#if defined( ADINFANTRY_GLES )
using QueryResultF = void ( * )( GLuint, GLenum, GLuint64 * );
QueryResultF g_queryResult = nullptr;   ///< where the extension exists
#endif

/// The nanoseconds a finished timer query measured.
void queryResult( unsigned query, GLuint64 *nanos )
{
#if defined( ADINFANTRY_GLES )
    g_queryResult( query, GL_QUERY_RESULT, nanos );
#else
    glGetQueryObjectui64v( query, GL_QUERY_RESULT, nanos );
#endif
}

} // namespace

float groundAt( float x )
{
    const float a = std::fabs( x );
    if ( a < 5.0f ) return 0.0f;
    if ( a < 5.25f ) return 0.16f * ( a - 5.0f ) / 0.25f;
    if ( a < 5.75f ) return 0.16f;
    if ( a < 6.05f ) return 0.16f - 0.26f * ( a - 5.75f ) / 0.3f;
    return -0.1f;
}

unsigned Renderer::program( const char *name, const char *vs, const char *fs )
{
    auto compile = [name]( GLenum type, std::string source ) -> unsigned
    {
        const size_t at = source.find( "//LIGHT" );
        if ( at != std::string::npos ) source.replace( at, 7, LightGlsl );
#if defined( ADINFANTRY_GLES )
        // The same text as GLSL ES 3.00, which wants to be told how exact everything is.
        const std::string desktop = "#version 330";
        source.replace( source.find( desktop ), desktop.size(), "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\nprecision highp sampler2DShadow;" );
#endif
        const unsigned s = glCreateShader( type );
        const char    *text = source.c_str();
        glShaderSource( s, 1, &text, nullptr );
        glCompileShader( s );
        int ok = 0;
        glGetShaderiv( s, GL_COMPILE_STATUS, &ok );
        if ( !ok )
        {
            char log[2048] = {};
            glGetShaderInfoLog( s, sizeof log - 1, nullptr, log );
            std::fprintf( stderr, "shader %s (%s): %s\n", name, type == GL_VERTEX_SHADER ? "vertex" : "fragment", log );
            return 0;
        }
        return s;
    };
    const unsigned v = compile( GL_VERTEX_SHADER, vs ), f = compile( GL_FRAGMENT_SHADER, fs );
    if ( !v || !f ) return 0;
    const unsigned p = glCreateProgram();
    glAttachShader( p, v );
    glAttachShader( p, f );
    glLinkProgram( p );
    int ok = 0;
    glGetProgramiv( p, GL_LINK_STATUS, &ok );
    if ( !ok )
    {
        char log[2048] = {};
        glGetProgramInfoLog( p, sizeof log - 1, nullptr, log );
        std::fprintf( stderr, "program %s: %s\n", name, log );
        return 0;
    }
    return p;
}

Renderer::GpuMeshS Renderer::upload( const MeshBuilder &mesh )
{
    GpuMeshS g;
    g.m_indices = int( mesh.m_indices.size() );
    glGenVertexArrays( 1, &g.m_vao );
    glBindVertexArray( g.m_vao );
    glGenBuffers( 1, &g.m_vbo );
    glBindBuffer( GL_ARRAY_BUFFER, g.m_vbo );
    glBufferData( GL_ARRAY_BUFFER, GLsizeiptr( mesh.m_vertices.size() * sizeof( VertexS ) ), mesh.m_vertices.data(), GL_STATIC_DRAW );
    glGenBuffers( 1, &g.m_ebo );
    glBindBuffer( GL_ELEMENT_ARRAY_BUFFER, g.m_ebo );
    glBufferData( GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr( mesh.m_indices.size() * 4 ), mesh.m_indices.data(), GL_STATIC_DRAW );
    const GLsizei stride = sizeof( VertexS );
    glVertexAttribPointer( 0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void *>( offsetof( VertexS, m_pos ) ) );
    glVertexAttribPointer( 1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void *>( offsetof( VertexS, m_normal ) ) );
    glVertexAttribPointer( 2, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, reinterpret_cast<void *>( offsetof( VertexS, m_color ) ) );
    glVertexAttribPointer( 3, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void *>( offsetof( VertexS, m_part ) ) );
    for ( unsigned i = 0; i < 4; i++ ) glEnableVertexAttribArray( i );
    for ( unsigned i = 4; i < 8; i++ )
    {
        glEnableVertexAttribArray( i );
        glVertexAttribDivisor( i, 1 );
    }
    glBindVertexArray( 0 );
    return g;
}

void Renderer::buildCanyon()
{
    struct V
    {
        float p[3], n[3], t[3], uv[3];
    };
    std::vector<V>        vs;
    std::vector<uint32_t> is;
    // A quad from a corner and two sides; the texture lies along them, in metres.
    auto quad = [&]( Vector3 o, Vector3 a, Vector3 b, Vector3 n, float u, float v, float mat )
    {
        const float    la = Vector3Length( a ), lb = Vector3Length( b );
        const Vector3  t = Vector3Scale( a, 1.0f / la );
        const uint32_t k = uint32_t( vs.size() );
        for ( int c = 0; c < 4; c++ )
        {
            const float   ka = c == 1 || c == 2 ? 1.0f : 0.0f, kb = c >= 2 ? 1.0f : 0.0f;
            const Vector3 p = Vector3Add( o, Vector3Add( Vector3Scale( a, ka ), Vector3Scale( b, kb ) ) );
            vs.push_back( { { p.x, p.y, p.z }, { n.x, n.y, n.z }, { t.x, t.y, t.z }, { u + ka * la, v + kb * lb, mat } } );
        }
        is.insert( is.end(), { k, k + 1, k + 2, k, k + 2, k + 3 } );
    };
    auto block = [&]( Vector3 lo, Vector3 hi, float mat )
    {
        const Vector3 d = Vector3Subtract( hi, lo );
        quad( { lo.x, hi.y, hi.z }, { d.x, 0, 0 }, { 0, 0, -d.z }, { 0, 1, 0 }, lo.x, -hi.z, mat );
        quad( { lo.x, lo.y, hi.z }, { d.x, 0, 0 }, { 0, d.y, 0 }, { 0, 0, 1 }, lo.x, lo.y, mat );
        quad( { lo.x, lo.y, lo.z }, { 0, 0, d.z }, { 0, d.y, 0 }, { -1, 0, 0 }, lo.z, lo.y, mat );
        quad( { hi.x, lo.y, hi.z }, { 0, 0, -d.z }, { 0, d.y, 0 }, { 1, 0, 0 }, -hi.z, lo.y, mat );
    };

    const float near = 34.0f, far = -236.0f, step = 18.0f;
    for ( float z = near; z > far; z -= step )
    {
        const float s = -z;
        quad( { -5.2f, 0.0f, z }, { 10.4f, 0, 0 }, { 0, 0, -step }, { 0, 1, 0 }, -5.2f, s, 0.0f );
        for ( float side : { -1.0f, 1.0f } )
        {
            const float lo = side < 0.0f ? -10.6f : 5.8f;
            quad( { lo, -0.1f, z }, { 4.8f, 0, 0 }, { 0, 0, -step }, { 0, 1, 0 }, lo + 2.3f, s, side < 0.0f ? 2.0f : 3.0f );
            block( { side < 0.0f ? -5.8f : 5.2f, -0.2f, z - step }, { side < 0.0f ? -5.2f : 5.8f, 0.16f, z }, 4.0f );
            // The leaning wall and the ledge on its top.
            const Vector3 up{ side * ( WallTopX - 10.4f ), WallTop + 0.1f, 0.0f };
            const Vector3 n = Vector3Normalize( { -side * ( WallTop + 0.1f ), WallTopX - 10.4f, 0.0f } );
            if ( side > 0.0f ) quad( { 10.4f, -0.1f, z - step }, { 0, 0, step }, up, n, z - step, 0.0f, 1.0f );
            else quad( { -10.4f, -0.1f, z }, { 0, 0, -step }, up, n, s, 0.0f, 1.0f );
            quad( { side < 0.0f ? -17.0f : WallTopX, WallTop, z }, { 17.0f - WallTopX, 0, 0 }, { 0, 0, -step }, { 0, 1, 0 }, 0.0f, s, 1.0f );
        }
    }
    for ( int k = -9; k < 59; k++ )
    {
        const float z = -4.0f * float( k );
        for ( float side : { -1.0f, 1.0f } )
        {
            block( { side < 0.0f ? -WallTopX - 0.8f : WallTopX - 0.05f, WallTop, z - 1.0f }, { side < 0.0f ? -WallTopX + 0.05f : WallTopX + 0.8f, WallTop + 1.2f, z + 1.0f }, 1.0f );
        }
    }
    // Buttresses follow the wall's lean.
    for ( int k = -2; k < 15; k++ )
    {
        const float z = -16.0f * float( k ) - 4.0f, w = 1.1f;
        for ( float side : { -1.0f, 1.0f } )
        {
            const Vector3 up{ side * ( WallTopX - 10.4f - 0.35f ), WallTop + 0.45f, 0.0f };
            const Vector3 n = Vector3Normalize( { -side * WallTop, WallTopX - 10.4f, 0.0f } );
            const Vector3 foot{ side * 9.95f, -0.1f, z };
            if ( side > 0.0f ) quad( { foot.x, foot.y, z - w }, { 0, 0, 2 * w }, up, n, z - w, 1.3f, 1.0f );
            else quad( { foot.x, foot.y, z + w }, { 0, 0, -2 * w }, up, n, -z - w, 1.3f, 1.0f );
            quad( { foot.x, foot.y, z + w }, { side * 1.2f, 0, 0 }, up, { 0, 0, 1 }, 0.0f, 0.4f, 1.0f );
            quad( { foot.x, foot.y, z - w }, { side * 1.2f, 0, 0 }, up, { 0, 0, -1 }, 0.0f, 0.4f, 1.0f );
        }
    }
    // The fortress the column comes from.
    block( { -14.0f, -0.2f, -226.0f }, { -5.8f, 25.0f, -206.0f }, 1.0f );
    block( { 5.8f, -0.2f, -226.0f }, { 14.0f, 25.0f, -206.0f }, 1.0f );
    block( { -5.8f, 10.0f, -224.0f }, { 5.8f, 19.0f, -208.0f }, 1.0f );
    for ( float x : { -13.0f, -9.0f, 7.0f, 11.0f } ) block( { x, 25.0f, -226.0f }, { x + 2.0f, 27.2f, -206.0f }, 1.0f );

    GpuMeshS &g = m_canyonMesh;
    g.m_indices = int( is.size() );
    glGenVertexArrays( 1, &g.m_vao );
    glBindVertexArray( g.m_vao );
    glGenBuffers( 1, &g.m_vbo );
    glBindBuffer( GL_ARRAY_BUFFER, g.m_vbo );
    glBufferData( GL_ARRAY_BUFFER, GLsizeiptr( vs.size() * sizeof( V ) ), vs.data(), GL_STATIC_DRAW );
    glGenBuffers( 1, &g.m_ebo );
    glBindBuffer( GL_ELEMENT_ARRAY_BUFFER, g.m_ebo );
    glBufferData( GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr( is.size() * 4 ), is.data(), GL_STATIC_DRAW );
    for ( unsigned i = 0; i < 4; i++ )
    {
        glEnableVertexAttribArray( i );
        glVertexAttribPointer( i, 3, GL_FLOAT, GL_FALSE, sizeof( V ), reinterpret_cast<void *>( size_t( i ) * 3 * sizeof( float ) ) );
    }
    glBindVertexArray( 0 );
}

void Renderer::buildSprites()
{
    // Eight little pictures of 128 pixels in a 512 x 256 sheet, colour multiplied by alpha.
    const int            W = 512, H = 256, C = 128;
    std::vector<uint8_t> px( size_t( W * H * 4 ), 0 );
    for ( int k = 0; k < 8; k++ )
    {
        for ( int y = 0; y < C; y++ )
        {
            for ( int x = 0; x < C; x++ )
            {
                const float u = ( float( x ) + 0.5f ) / C * 2.0f - 1.0f, v = ( float( y ) + 0.5f ) / C * 2.0f - 1.0f;
                const float r = std::sqrt( u * u + v * v );
                auto        soft = []( float a, float b, float t )
                {
                    t = std::min( std::max( ( t - a ) / ( b - a ), 0.0f ), 1.0f );
                    return t * t * ( 3.0f - 2.0f * t );
                };
                float a = 0.0f, tone = 1.0f;
                switch ( k )
                {
                case SPRITE_GLOW: a = std::pow( std::max( 0.0f, 1.0f - r ), 2.2f ); break;
                case SPRITE_SMOKE:
                {
                    // A few round lumps, lit from above.
                    for ( int i = 0; i < 9; i++ )
                    {
                        const float cx = 0.5f * std::cos( float( i ) * 2.4f ) * chance( i, 3 ), cy = 0.5f * std::sin( float( i ) * 2.4f ) * chance( i, 5 );
                        const float d = std::sqrt( ( u - cx ) * ( u - cx ) + ( v - cy ) * ( v - cy ) );
                        a = std::max( a, soft( 0.46f, 0.18f, d ) );
                    }
                    tone = 0.82f + 0.18f * soft( 0.5f, -0.6f, v );
                    break;
                }
                case SPRITE_SPARK: a = soft( 0.8f, 0.2f, r ); break;
                case SPRITE_RING: a = soft( 0.98f, 0.86f, r ) * soft( 0.5f, 0.86f, r ); break;
                case SPRITE_STAR:
                {
                    const float spike = std::max( 0.0f, 1.0f - std::pow( std::fabs( u ), 0.55f ) - std::pow( std::fabs( v ), 0.55f ) );
                    a = std::min( 1.0f, 3.5f * spike + 0.7f * std::pow( std::max( 0.0f, 1.0f - r * 1.7f ), 2.0f ) );
                    break;
                }
                case SPRITE_STREAK: a = std::pow( std::max( 0.0f, 1.0f - std::fabs( v ) ), 1.6f ) * soft( -1.0f, 0.75f, u ) * soft( 1.0f, 0.9f, u ); break;
                case SPRITE_SHADE: a = soft( 1.0f, 0.1f, r ); break;
                default: a = std::max( std::fabs( u ), std::fabs( v ) ) < 0.8f ? 1.0f : 0.0f; break;
                }
                const size_t  at = size_t( ( ( k / 4 ) * C + y ) * W + ( k % 4 ) * C + x ) * 4;
                const uint8_t b = uint8_t( std::min( 1.0f, a ) * 255.0f + 0.5f );
                px[at] = px[at + 1] = px[at + 2] = uint8_t( float( b ) * tone );
                px[at + 3] = b;
            }
        }
    }
    glGenTextures( 1, &m_sheet );
    glBindTexture( GL_TEXTURE_2D, m_sheet );
    glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data() );
    glGenerateMipmap( GL_TEXTURE_2D );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 4 );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR );
    glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
    glBindTexture( GL_TEXTURE_2D, 0 );
}

void Renderer::buildGlyphs( const unsigned char *data, int size )
{
    // Fat figures with a dark outline: the font's glyph drawn in a ring around itself, twice.
    static const char Set[] = "0123456789+-x>K.M!%";
    const int         cellW = 128, cellH = 170, columns = 8;
    int               codes[32] = {}, n = 0;
    for ( const char *c = Set; *c; c++ ) codes[n++] = *c;
    Font font = LoadFontFromMemory( ".ttf", data, size, 150, codes, n );
    SetTextureFilter( font.texture, TEXTURE_FILTER_BILINEAR );
    m_glyphs = LoadRenderTexture( cellW * columns, cellH * 3 );
    BeginTextureMode( m_glyphs );
    ClearBackground( BLANK );
    rlSetBlendFactorsSeparate( RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD );
    BeginBlendMode( BLEND_CUSTOM_SEPARATE );
    for ( int i = 0; i < n; i++ )
    {
        const char    t[2] = { char( codes[i] ), 0 };
        const Vector2 m = MeasureTextEx( font, t, 150, 0 );
        const float   x = float( ( i % columns ) * cellW ) + 0.5f * ( cellW - m.x ), y = float( ( i / columns ) * cellH ) + 0.5f * ( cellH - m.y );
        for ( int pass = 0; pass < 2; pass++ )
        {
            const float radius = pass ? 3.4f : 13.0f;
            for ( int k = 0; k < 28; k++ )
            {
                const float a = 2.0f * PI * float( k ) / 28.0f;
                DrawTextEx( font, t, { x + radius * std::cos( a ), y + radius * std::sin( a ) }, 150, 0, pass ? WHITE : Color{ 14, 16, 26, 255 } );
            }
            DrawTextEx( font, t, { x, y }, 150, 0, pass ? WHITE : Color{ 14, 16, 26, 255 } );
        }
        m_glyphPlace[char( codes[i] )] = { float( ( i % columns ) * cellW ), float( ( i / columns ) * cellH ), float( cellW ), float( cellH ) };
        m_glyphWidth[char( codes[i] )] = ( m.x + 9.0f ) / float( cellH );
    }
    EndBlendMode();
    EndTextureMode();
    UnloadFont( font );
    GenTextureMipmaps( &m_glyphs.texture );
    SetTextureFilter( m_glyphs.texture, TEXTURE_FILTER_TRILINEAR );
}

bool Renderer::init( const unsigned char *font, int fontSize )
{
    m_figure = program( "figure", FigureVs, FigureFs );
    m_shadowProgram = program( "shadow", FigureVs, ShadowFs );
    m_canyon = program( "canyon", CanyonVs, CanyonFs );
    m_sky = program( "sky", SkyVs, SkyFs );
    m_spriteProgram = program( "sprite", SpriteVs, SpriteFs );
    if ( !m_figure || !m_shadowProgram || !m_canyon || !m_sky || !m_spriteProgram ) return false;

    for ( int r = 0; r < Ranks; r++ ) m_squad[r] = upload( squadMesh( r ) );
    for ( int t = 0; t < Trades; t++ ) m_trade[t] = upload( specialistMesh( t ) );
    for ( int d = 0; d < 3; d++ )
    {
        m_crowd[d] = upload( crowdMesh( d ) );
        m_shield[d] = upload( shieldMesh( d ) );
    }
    for ( int d = 0; d < 2; d++ )
    {
        m_brute[d] = upload( bruteMesh( d ) );
        m_runner[d] = upload( runnerMesh( d ) );
        m_carrier[d] = upload( carrierMesh( d ) );
    }
    for ( int g = 0; g < Giants; g++ )
    {
        m_giant[g] = upload( bossMesh( g ) );
        m_rock[g] = upload( rockMesh( g ) );
    }
    m_mound = upload( moundMesh() );
    m_flag = upload( flagMesh() );
    m_gate = upload( gateMesh( 1.86f ) );
    m_halfGate = upload( gateMesh( 1.13f ) );
    m_ice[0] = upload( iceMesh( 1.86f ) );
    m_ice[1] = upload( iceMesh( 1.13f ) );
    m_barrier = upload( steelMesh( 4.2f, 2.1f ) );
    m_door = upload( steelMesh( 5.4f, 2.2f ) );
    m_banner = upload( bannerMesh() );
    m_bomb = upload( bombMesh() );
    buildCanyon();
    buildSprites();
    buildGlyphs( font, fontSize );

    PictureS  color, normal;
    MasonryS  floor;
    floor.m_rows = 7;
    floor.m_length = 1.75f;
    floor.m_joint = 0.007f;
    floor.m_bevel = 0.013f;
    floor.m_rough = 0.8f;
    floor.m_seed = 7;
    layStones( 1024, floor, color, normal );
    m_textures[0] = uploadPicture( color );
    m_textures[1] = uploadPicture( normal );
    MasonryS wall;
    wall.m_rows = 6;
    wall.m_length = 1.7f;
    wall.m_joint = 0.007f;
    wall.m_bevel = 0.017f;
    wall.m_rough = 1.5f;
    wall.m_seed = 21;
    layStones( 1024, wall, color, normal );
    m_textures[2] = uploadPicture( color );
    m_textures[3] = uploadPicture( normal );

    glGenBuffers( 1, &m_instances );
    glGenVertexArrays( 1, &m_emptyVao );
    glGenVertexArrays( 1, &m_spriteVao );
    glGenBuffers( 1, &m_spriteVbo );
    glBindVertexArray( m_spriteVao );
    glBindBuffer( GL_ARRAY_BUFFER, m_spriteVbo );
    glEnableVertexAttribArray( 0 );
    glEnableVertexAttribArray( 1 );
    glEnableVertexAttribArray( 2 );
    glVertexAttribPointer( 0, 3, GL_FLOAT, GL_FALSE, sizeof( SpriteVertexS ), reinterpret_cast<void *>( offsetof( SpriteVertexS, m_pos ) ) );
    glVertexAttribPointer( 1, 2, GL_FLOAT, GL_FALSE, sizeof( SpriteVertexS ), reinterpret_cast<void *>( offsetof( SpriteVertexS, m_uv ) ) );
    glVertexAttribPointer( 2, 4, GL_FLOAT, GL_FALSE, sizeof( SpriteVertexS ), reinterpret_cast<void *>( offsetof( SpriteVertexS, m_color ) ) );
    glBindVertexArray( 0 );
    glBindBuffer( GL_ARRAY_BUFFER, 0 );
    glGenFramebuffers( 1, &m_shadowFbo );
#if defined( ADINFANTRY_GLES )
    int extensions = 0;
    glGetIntegerv( GL_NUM_EXTENSIONS, &extensions );
    for ( int i = 0; i < extensions; i++ )
    {
        if ( std::string( reinterpret_cast<const char *>( glGetStringi( GL_EXTENSIONS, GLuint( i ) ) ) ) == "GL_EXT_disjoint_timer_query" ) m_timed = true;
    }
    g_queryResult = reinterpret_cast<QueryResultF>( eglGetProcAddress( "glGetQueryObjectui64vEXT" ) );
    m_timed = m_timed && g_queryResult;
#endif
    if ( m_timed ) glGenQueries( 4, m_clocks );
    return true;
}

// ------------------------------------------------------------------------------------------------------------ a picture

void Renderer::placeCamera( const World &world, const Effects &effects, const ViewS &view )
{
    float depth = 0.0f;
    for ( int p = 0; p < world.players(); p++ ) depth = std::max( depth, world.squad( p ).m_depth );
    const float size = std::min( 6.6f, depth ) + ( world.players() > 1 ? 1.4f : 0.0f );   // the largest armies march out of the picture
    const float middle = middleOf( world );
    const float alone = world.squad().m_x;
    if ( !m_cameraSet )
    {
        m_camX = middle;
        m_camSize = size;
        m_cameraSet = true;
    }
    m_camX += ( middle - m_camX ) * ( 1.0f - std::exp( -5.0f * view.m_dt ) );
    m_camSize += ( size - m_camSize ) * ( 1.0f - std::exp( -1.5f * view.m_dt ) );

    // A deep squad pushes the camera back, so the last row stays in the picture.
    Vector3 eye{ 0.3f * m_camX, 9.6f + 0.46f * m_camSize, 13.6f + 1.14f * m_camSize };
    Vector3 at{ 0.42f * m_camX, 0.0f, -11.5f - 0.06f * m_camSize };
    float   fov = 42.0f;
    if ( view.m_shot == 1 )
    {
        // The title: lower and slowly swinging.
        eye = { 3.4f * std::sin( 0.11f * view.m_time ), 7.4f + 0.7f * std::sin( 0.17f * view.m_time ), 12.5f };
        at = { 0.0f, 1.0f, -12.0f };
    }
    if ( view.m_shot == 2 )   // the squad from the front
    {
        eye = { alone + ( alone > 3.0f ? -2.6f : 2.6f ), 2.0f, -4.6f };
        at = { alone, 0.55f, 0.4f };
    }
    if ( view.m_shot == 3 )   // the crowd's front
    {
        eye = { 1.6f, 2.1f, -world.front() + 5.2f };
        at = { 0.0f, 0.5f, -world.front() - 1.6f };
    }
    if ( view.m_shot == 4 )   // the gates on the left
    {
        eye = { -5.4f, 3.0f, 3.0f };
        at = { -8.3f, 0.8f, -5.0f };
    }
    if ( view.m_shot == 5 )   // along the column from the side
    {
        eye = { 9.0f, 5.5f, -world.front() + 9.0f };
        at = { -2.0f, 0.2f, -world.front() - 12.0f };
    }
    if ( view.m_shot == 6 && !world.bosses().empty() )
    {
        const BossS &b = world.bosses().front();
        eye = { b.m_x + 3.0f, 3.6f, -b.m_s + 9.5f };
        at = { b.m_x, 2.2f, -b.m_s };
    }
    if ( view.m_shot == 7 )   // the squad from behind
    {
        eye = { alone + 1.6f, 2.6f, 6.2f + world.squad().m_depth };
        at = { alone, 0.6f, -2.0f };
    }
    if ( view.m_shot >= 8 && view.m_shot <= 10 )   // the nearest barrel, shield bearer or runner
    {
        const EnemyE  kind = view.m_shot == 8 ? EnemyE::BARREL : view.m_shot == 9 ? EnemyE::SHIELD : EnemyE::RUNNER;
        const EnemyS *one = nullptr;
        for ( const EnemyS &e : world.enemies() )
        {
            if ( e.m_s > 2.0f && e.m_kind == kind && ( kind != EnemyE::RUNNER || std::fabs( e.m_x ) > 6.0f ) && ( !one || e.m_s < one->m_s ) ) one = &e;
        }
        if ( one )
        {
            eye = { one->m_x + ( one->m_x > 0.0f ? -1.5f : 1.5f ), kind == EnemyE::RUNNER ? 4.4f : 1.9f, -one->m_s + ( kind == EnemyE::RUNNER ? 5.0f : 3.6f ) };
            at = { one->m_x, 0.7f, -one->m_s };
        }
    }
    if ( view.m_shot == 11 && !world.bosses().empty() )   // a giant
    {
        const BossS &b = world.bosses().front();
        eye = { b.m_x + 6.0f, 3.4f, -b.m_s + 12.0f };
        at = { b.m_x, 3.0f, -b.m_s };
    }
    if ( view.m_shot == 12 )   // the next gate with a specialist
    {
        for ( const GateS &g : world.left() )
        {
            if ( g.m_done || g.m_kind < GateE::SNIPER || g.m_s < 1.0f ) continue;
            eye = { -ChannelX + 1.2f, 3.4f, -g.m_s + 4.2f };
            at = { -ChannelX, 0.6f, -g.m_s };
            break;
        }
    }
    if ( view.m_shake && effects.m_shake > 0.0f )
    {
        const float k = 0.22f * effects.m_shake * effects.m_shake, t = view.m_time * 34.0f;
        eye.x += k * std::sin( t );
        eye.y += k * std::sin( t * 1.31f + 1.0f );
        at.x += k * std::sin( t * 0.9f + 2.0f );
    }
    const Matrix look = MatrixLookAt( eye, at, { 0.0f, 1.0f, 0.0f } );
    const Matrix lens = MatrixPerspective( fov * DEG2RAD, double( view.m_width ) / std::max( 1, view.m_height ), 0.4, 420.0 );
    m_viewProj = MatrixMultiply( look, lens );
    m_inverse = MatrixInvert( m_viewProj );
    m_eye = eye;
    m_right = { look.m0, look.m4, look.m8 };
    m_up = { look.m1, look.m5, look.m9 };

    // The sun's own camera looks at the ground before the squad; its picture's height runs along the lane.
    const Vector3 mid{ 0.0f, 0.0f, -20.0f };
    const Matrix  sunLook = MatrixLookAt( Vector3Add( mid, Vector3Scale( m_theme->m_sun, 60.0f ) ), mid, { 0.0f, 0.0f, -1.0f } );
    m_shadowMat = MatrixMultiply( sunLook, MatrixOrtho( -13.5, 13.5, -30.0, 30.0, 20.0, 110.0 ) );
}

float Renderer::laneAt( float across ) const
{
    // The ray through the point at the height where the squad's line crosses the picture.
    auto apply = []( const Matrix &m, float x, float y, float z )
    {
        const float w = m.m3 * x + m.m7 * y + m.m11 * z + m.m15;
        return Vector3{ ( m.m0 * x + m.m4 * y + m.m8 * z + m.m12 ) / w, ( m.m1 * x + m.m5 * y + m.m9 * z + m.m13 ) / w, ( m.m2 * x + m.m6 * y + m.m10 * z + m.m14 ) / w };
    };
    const Vector3 line = apply( m_viewProj, 0.0f, 0.0f, 0.0f );
    const Vector3 far = apply( m_inverse, 2.0f * across - 1.0f, line.y, 0.9f );
    const Vector3 d = Vector3Subtract( far, m_eye );
    return d.y < -1e-4f ? m_eye.x - d.x * m_eye.y / d.y : 0.0f;
}

void Renderer::gather( const World &world, const Effects &effects, const ViewS &view )
{
    for ( auto &l : m_lists ) l.second.clear();
    m_sprites.clear();
    m_texts.clear();

    // The crowd in three levels of detail by the distance from the camera.
    const float near = view.m_graphics == 2 ? 27.0f : view.m_graphics == 1 ? 21.0f : 15.0f;
    const float mid = view.m_graphics == 2 ? 66.0f : view.m_graphics == 1 ? 46.0f : 34.0f;
    std::vector<InstanceS> *lists[5][3];   // by kind and detail: 0 far, 1 middle, 2 near
    for ( int d = 0; d < 3; d++ )
    {
        lists[int( EnemyE::PLAIN )][d] = &m_lists[&m_crowd[d]];
        lists[int( EnemyE::BRUTE )][d] = &m_lists[&m_brute[d ? 1 : 0]];
        lists[int( EnemyE::SHIELD )][d] = &m_lists[&m_shield[d]];
        lists[int( EnemyE::RUNNER )][d] = &m_lists[&m_runner[d ? 1 : 0]];
        lists[int( EnemyE::BARREL )][d] = &m_lists[&m_carrier[d ? 1 : 0]];
    }
    const float pace = world.level().m_speed;
    int         sparks = 0;
    for ( const EnemyS &e : world.enemies() )
    {
        const float dist = -e.m_s < m_eye.z ? m_eye.z + e.m_s : 0.0f;
        if ( e.m_s > SpawnEdge + 6.0f || -e.m_s > m_eye.z - 0.5f ) continue;
        InstanceS     i;
        const Vector3 c = TierColor[e.m_tier];
        const bool    brute = e.m_kind == EnemyE::BRUTE, runner = e.m_kind == EnemyE::RUNNER && e.m_s < 76.0f;
        i.m_x = e.m_x;
        i.m_y = groundAt( e.m_x );
        i.m_z = -e.m_s;
        i.m_scale = brute ? 2.05f : 0.97f + 0.1f * ( e.m_pace - 0.93f ) / 0.16f;
        i.m_yaw = std::atan2( -e.m_vx, -std::max( 0.6f, runner ? 6.0f : pace ) );
        i.m_phase = brute ? 0.55f * e.m_phase : e.m_phase;
        i.m_walk = runner ? 1.35f : 1.0f;
        i.m_raise = e.m_kind == EnemyE::SHIELD || runner ? 0.0f : e.m_fight > 0.0f ? 1.0f : e.m_s < 14.0f ? 0.55f : e.m_pace > 1.05f ? 0.35f : 0.0f;
        i.m_r = c.x;
        i.m_g = c.y;
        i.m_b = c.z;
        i.m_flash = ( brute ? 0.16f : e.m_shield > 0 ? 0.22f : 0.5f ) * e.m_flash;
        lists[int( e.m_kind )][dist < near ? 2 : dist < mid ? 1 : 0]->push_back( i );
        if ( e.m_kind == EnemyE::BARREL && e.m_s < 90.0f && sparks++ < 60 )
        {
            // The fuse glows and spits.
            const float   flicker = 0.7f + 0.3f * std::sin( 31.0f * view.m_time + e.m_phase * 3.0f );
            const float   hot[4] = { 1.0f, 0.6f, 0.16f, 0.95f * flicker };
            const Vector3 tip{ e.m_x + 0.15f, i.m_y + 1.72f, -e.m_s + 0.08f };
            sprite( SPRITE_GLOW, tip, 0.42f + 0.12f * flicker, 0.0f, hot, 1.0f, false );
            sprite( SPRITE_STAR, tip, 0.3f * flicker, 9.0f * view.m_time, hot, 1.0f, false );
        }
    }
    for ( const BossS &b : world.bosses() )
    {
        if ( b.m_s > SpawnEdge + 8.0f ) continue;
        const int   kind = int( b.m_kind );
        const float ground = groundAt( b.m_x );
        if ( b.m_down > 0.05f )
        {
            // Earth heaps up where he digs.
            InstanceS     h;
            const Vector3 c = Vector3Scale( MoundTone, 0.94f + 0.06f * std::sin( 23.0f * view.m_time ) );
            h.m_x = b.m_x + 0.06f * std::sin( 47.0f * view.m_time );
            h.m_y = ground - 0.06f;
            h.m_z = -b.m_s;
            h.m_scale = ( 0.7f + 0.8f * b.m_down ) * ( 1.0f + 0.05f * std::sin( 19.0f * view.m_time ) );
            h.m_yaw = 0.6f * b.m_x;
            h.m_r = c.x;
            h.m_g = c.y;
            h.m_b = c.z;
            m_lists[&m_mound].push_back( h );
            if ( b.m_dive > 0.0f )
            {
                // The place where he will come up.
                const float yellow[4] = { 1.0f, 0.78f, 0.2f, 0.7f + 0.3f * std::sin( 12.0f * view.m_time ) };
                sprite( SPRITE_RING, { b.m_diveX, groundAt( b.m_diveX ) + 0.07f, -b.m_s }, 2.4f, 0.0f, yellow, 0.4f, true );
            }
        }
        InstanceS i;
        i.m_x = b.m_x;
        i.m_y = ground - 6.2f * b.m_down;
        i.m_z = -b.m_s;
        i.m_scale = 4.7f;
        i.m_yaw = PI + 3.0f * b.m_down;   // he drills himself in
        i.m_phase = b.m_phase;
        i.m_walk = 0.8f * ( 1.0f - b.m_down );
        // Before a throw he holds the stone over his head.
        const bool lifts = b.m_throw < 1.1f && b.m_s < 64.0f && b.m_s > 11.0f && b.m_down < 0.05f && world.state() == StateE::RUNNING;
        const float lift = lifts ? std::min( 1.0f, ( 1.1f - b.m_throw ) * 3.0f ) : 0.0f;
        i.m_raise = std::max( b.m_stomp > 0.0f ? b.m_stomp : 0.25f, std::max( 1.1f * lift, b.m_down ) );
        if ( lifts )
        {
            InstanceS r;
            r.m_x = b.m_x - 1.2f;
            r.m_y = i.m_y + 1.2f + 4.4f * lift;
            r.m_z = -b.m_s + 1.1f;
            r.m_scale = 0.95f * lift;
            r.m_yaw = b.m_x;
            m_lists[&m_rock[kind]].push_back( r );
            if ( b.m_kind == GiantE::FIRE )
            {
                const float hot[4] = { 1.0f, 0.5f, 0.12f, 0.8f * lift };
                sprite( SPRITE_GLOW, { r.m_x, r.m_y, r.m_z }, 2.2f * lift, 0.0f, hot, 1.0f, false );
            }
        }
        const Vector3 tone = GiantTone[kind];
        i.m_r = tone.x;
        i.m_g = tone.y;
        i.m_b = tone.z;
        i.m_flash = 0.14f * b.m_flash;
        if ( b.m_down < 0.98f ) m_lists[&m_giant[kind]].push_back( i );
        if ( b.m_kind == GiantE::FIRE )
        {
            // His hair burns.
            for ( int k = 0; k < 9; k++ )
            {
                const float t = view.m_time * ( 1.1f + 0.4f * chance( k, 5 ) ) + chance( k, 6 ), life = t - std::floor( t );
                const float hot[4] = { 1.0f, 0.62f - 0.4f * life, 0.1f, 0.6f * ( 1.0f - life ) };
                sprite( SPRITE_GLOW, { b.m_x + 0.9f * ( chance( k, 7 ) - 0.5f ), i.m_y + 4.5f + 2.0f * life, -b.m_s + 0.2f }, 0.75f * ( 1.1f - 0.7f * life ), 0.0f, hot, 0.9f, false );
            }
        }
        if ( b.m_s < 130.0f )
        {
            const float   white[4] = { 1.0f, 0.93f, 0.86f, 1.0f };
            const Vector3 at{ b.m_x, 6.7f - 4.2f * b.m_down, -b.m_s };
            bar3d( at, 3.4f, 0.34f, float( b.m_hp ) / float( b.m_maxHp ) );
            text3d( shortNumber( int( b.m_hp ) ), { at.x, at.y + 0.95f, at.z }, 1.35f, white, m_right, m_up );
        }
    }

    for ( const RockS &r : world.rocks() )
    {
        // A high arc; where it comes down the ground shows a growing shadow and a red ring.
        const float t = 1.0f - r.m_time / RockFlight;
        InstanceS   i;
        i.m_x = r.m_x0 + ( r.m_x - r.m_x0 ) * t;
        i.m_z = -( r.m_s0 + ( r.m_s - r.m_s0 ) * t );
        i.m_y = 5.0f * ( 1.0f - t ) + 0.8f * t + 22.0f * t * ( 1.0f - t );
        i.m_scale = 1.15f;
        i.m_yaw = r.m_x0 * 3.0f;
        i.m_fall = 5.0f * t * RockFlight;
        m_lists[&m_rock[int( r.m_by )]].push_back( i );
        const float   ground = groundAt( r.m_x ), pulse = 0.75f + 0.25f * std::sin( 26.0f * view.m_time );
        const float   dark[4] = { 0.0f, 0.0f, 0.0f, 0.25f + 0.5f * t };
        const float   red[4] = { 1.0f, 0.12f, 0.06f, 0.95f * pulse }, fill[4] = { 1.0f, 0.1f, 0.05f, 0.28f };
        const Vector3 spot{ r.m_x, ground + 0.05f, -r.m_s };
        if ( r.m_by == GiantE::FIRE )
        {
            // The whole strip will burn, not a circle.
            const float hot[4] = { 1.0f, 0.5f, 0.12f, 0.9f }, area[4] = { 1.0f, 0.12f, 0.03f, 0.2f + 0.22f * t * pulse };
            sprite( SPRITE_GLOW, { i.m_x, i.m_y, i.m_z }, 2.6f, 0.0f, hot, 1.0f, false );
            for ( int k = 1; k < 5; k++ )
            {
                const float back = std::max( 0.0f, t - 0.035f * float( k ) ), tail[4] = { 1.0f, 0.42f, 0.08f, 0.5f / float( k ) };
                sprite( SPRITE_GLOW, { r.m_x0 + ( r.m_x - r.m_x0 ) * back, 5.0f * ( 1.0f - back ) + 0.8f * back + 22.0f * back * ( 1.0f - back ), -( r.m_s0 + ( r.m_s - r.m_s0 ) * back ) }, 1.9f - 0.25f * float( k ), 0.0f, tail, 1.0f, false );
            }
            strip( r.m_x, FireFrom, FireTo, FireHalf, area, 0.5f );
            for ( int s : { -1, 1 } ) strip( r.m_x + FireHalf * float( s ), FireFrom, FireTo, 0.07f, red, 0.35f );
            continue;
        }
        if ( r.m_frost )
        {
            const float ice[4] = { 0.45f, 0.85f, 1.0f, 0.95f * pulse }, haze[4] = { 0.5f, 0.85f, 1.0f, 0.35f };
            sprite( SPRITE_GLOW, { i.m_x, i.m_y, i.m_z }, 2.2f, 0.0f, haze, 0.7f, false );
            sprite( SPRITE_SHADE, { spot.x, ground + 0.06f, spot.z }, 2.6f, 0.0f, haze, 0.4f, true );
            sprite( SPRITE_RING, { spot.x, ground + 0.07f, spot.z }, 2.6f * ( 1.9f - 0.9f * t ), 0.0f, ice, 0.35f, true );
            sprite( SPRITE_RING, { spot.x, ground + 0.08f, spot.z }, 2.6f, 0.0f, ice, 0.35f, true );
            continue;
        }
        sprite( SPRITE_SHADE, spot, RockRadius * ( 0.35f + 0.75f * t ), 0.0f, dark, 0.0f, true );
        sprite( SPRITE_SHADE, { spot.x, ground + 0.06f, spot.z }, 1.1f * RockRadius, 0.0f, fill, 0.5f, true );
        sprite( SPRITE_RING, { spot.x, ground + 0.07f, spot.z }, 1.12f * RockRadius, 0.0f, red, 0.35f, true );
        sprite( SPRITE_RING, { spot.x, ground + 0.08f, spot.z }, 1.12f * RockRadius * ( 1.9f - 0.9f * t ), 0.0f, red, 0.35f, true );
    }
    fire( world, view );

    gatherSquads( world, view );

    // The fallen tumble away.
    for ( const FallenS &f : effects.m_fallen )
    {
        InstanceS i;
        i.m_x = f.m_x;
        i.m_y = groundAt( f.m_x ) + f.m_y;
        i.m_z = -f.m_s;
        i.m_phase = 1.2f;
        i.m_walk = 0.9f;
        i.m_raise = f.m_kind == 2 ? 0.0f : 0.8f;
        const float end = f.m_kind == 3 ? 3.0f : 0.95f;
        const float sink = std::max( 0.0f, 1.0f - ( end - f.m_age ) / ( 0.3f * end ) );   // into the ground at last
        // Turned over backwards in the air, flat on the ground in the end.
        const float turn = std::min( f.m_age * std::fabs( f.m_spin ), 1.5f );
        const Vector3 c = f.m_kind == 2 ? RankColor[f.m_tier][0] : f.m_kind == 3 ? GiantTone[f.m_tier] : TierColor[f.m_tier];
        i.m_yaw = f.m_kind == 2 ? f.m_yaw : PI + f.m_yaw;
        i.m_fall = turn;
        i.m_scale = f.m_kind == 1 ? 2.05f : f.m_kind == 3 ? 4.7f : 0.98f;
        i.m_y -= 0.62f * i.m_scale * sink;
        i.m_r = c.x;
        i.m_g = c.y;
        i.m_b = c.z;
        i.m_flash = std::max( 0.0f, 0.7f - 7.0f * f.m_age );
        const GpuMeshS *mesh = f.m_kind == 1 ? &m_brute[1] : f.m_kind == 2 ? &m_squad[0] : f.m_kind == 3 ? &m_giant[f.m_tier] : f.m_kind == 4 ? &m_runner[1] : f.m_s + m_eye.z < near ? &m_crowd[2] : &m_crowd[1];
        m_lists[mesh].push_back( i );
    }

    // Gates, barriers, doors.
    for ( const GateS &g : world.left() ) gate( g, -1.0f, view );
    for ( const GateS &g : world.right() ) gate( g, 1.0f, view );
    if ( world.doors().m_present )
    {
        for ( int s : { -1, 1 } )
        {
            InstanceS   i;
            const float shut = s < 0 ? world.doors().m_left : world.doors().m_right;
            i.m_x = 2.7f * float( s );
            i.m_y = -2.24f * ( 1.0f - shut );
            i.m_z = -DoorAt;
            m_lists[&m_door].push_back( i );
        }
    }
    for ( int k = 0; k < 12; k++ )
    {
        // Blue banners near the squad, red ones where the column comes from.
        InstanceS     i;
        const int     along = k / 2;
        const float   side = k % 2 ? 1.0f : -1.0f;
        const Vector3 c = along == 0 ? Vector3{ 0.08f, 0.32f, 0.85f } : m_theme->m_banner;
        i.m_x = side * 12.05f;
        i.m_y = 9.4f;
        i.m_z = -16.0f * float( along ) - 12.0f + ( along == 0 ? 6.0f : 0.0f );
        i.m_yaw = -side * 0.5f * PI;
        i.m_scale = 1.15f;
        i.m_r = c.x;
        i.m_g = c.y;
        i.m_b = c.z;
        m_lists[&m_banner].push_back( i );
    }
    for ( const BombS &b : world.bombs() )
    {
        InstanceS i;
        i.m_x = b.m_x;
        i.m_z = -b.m_s;
        i.m_y = 0.3f + 26.0f * b.m_time;
        i.m_scale = 1.5f;
        m_lists[&m_bomb].push_back( i );
        const float dark[4] = { 0.0f, 0.0f, 0.0f, std::max( 0.0f, 0.5f - 0.5f * b.m_time ) };
        sprite( SPRITE_SHADE, { b.m_x, 0.04f, -b.m_s }, 1.2f, 0.0f, dark, 0.0f, true );
    }

    // Sprites: tracers first, then what flies about.
    for ( const BulletS &b : world.bullets() )
    {
        static const float Color[Ranks][4] = { { 1.0f, 0.86f, 0.36f, 0.95f }, { 1.0f, 0.7f, 0.22f, 1.0f }, { 0.45f, 0.85f, 1.0f, 1.0f }, { 0.75f, 0.6f, 1.0f, 1.0f } };
        static const float Width[Ranks] = { 0.055f, 0.085f, 0.17f, 0.3f }, Length[Ranks] = { 1.1f, 1.5f, 1.7f, 2.3f };
        const float        tail = std::min( Length[b.m_rank], b.m_s - b.m_from + 0.1f );
        streak( { b.m_x - b.m_vx * tail / BulletSpeed, b.m_y, -b.m_s + tail }, { b.m_x, b.m_y, -b.m_s }, Width[b.m_rank], Color[b.m_rank] );
        if ( b.m_rank >= 2 ) sprite( SPRITE_GLOW, { b.m_x, b.m_y, -b.m_s }, 2.4f * Width[b.m_rank], 0.0f, Color[b.m_rank], 1.0f, false );
    }
    for ( const ParticleS &p : effects.m_particles )
    {
        const float t = p.m_age / p.m_life;
        const float color[4] = { p.m_r, p.m_g, p.m_b, p.m_a * ( t < 0.1f && !p.m_flat && p.m_glow < 0.5f ? t * 10.0f : 1.0f ) * std::min( 1.0f, 1.8f * ( 1.0f - t ) ) };
        sprite( p.m_sprite, { p.m_x, p.m_y + ( p.m_flat ? groundAt( p.m_x ) : 0.0f ), -p.m_s }, p.m_size, p.m_angle, color, p.m_glow, p.m_flat );
    }
    ambience( world, view );

    for ( const RiseS &r : effects.m_rise )
    {
        const float a = std::min( 1.0f, 3.0f * ( 1.1f - r.m_age ) ), pop = 1.0f + 0.5f * std::max( 0.0f, 1.0f - 9.0f * r.m_age );
        const float color[4] = { r.m_r, r.m_g, r.m_b, a };
        text3d( r.m_text, { r.m_x, r.m_y, -r.m_s }, 1.15f * r.m_size * pop, color, m_right, m_up );
    }
    // Beams of the sharpshooters.
    for ( const BeamS &b : effects.m_beams )
    {
        const float k = 1.0f - b.m_age / 0.22f;
        const float outer[4] = { 0.5f, 0.95f, 1.0f, 0.75f * k }, inner[4] = { 1.0f, 1.0f, 1.0f, k };
        streak( { b.m_x0, 0.72f, -b.m_s0 }, { b.m_x1, 0.55f, -b.m_s1 }, 0.13f * ( 0.4f + 0.6f * k ), outer );
        streak( { b.m_x0, 0.72f, -b.m_s0 }, { b.m_x1, 0.55f, -b.m_s1 }, 0.045f, inner );
    }
    if ( !view.m_numbers || world.state() != StateE::RUNNING ) return;
    for ( int p = 0; p < world.players(); p++ )
    {
        const SquadS &q = world.squad( p );
        const float   color[2][4] = { { 0.75f, 0.9f, 1.0f, 1.0f }, { 0.76f, 1.0f, 0.76f, 1.0f } };
        if ( q.m_count <= 0 )
        {
            // Beaten: a flag where it comes back, what is saved for it and the seconds until then.
            const std::string text = q.m_down > 0.0f ? std::to_string( int( std::ceil( q.m_down ) ) ) : "+" + std::to_string( q.m_reserve );
            text3d( text, { q.m_x, 3.0f, 0.4f }, 1.1f, color[p], m_right, m_up );
            continue;
        }
        float top = 1.0f;
        for ( const FigureS &f : q.m_figures ) top = std::max( top, RankSize[f.m_rank] * ( f.m_rank >= 2 ? 1.1f : 1.0f ) );
        text3d( std::to_string( q.m_count ), { q.m_x, top + 0.85f, 0.4f }, world.players() > 1 ? 1.1f : 1.25f, color[p], m_right, m_up );
    }
}

void Renderer::gatherSquads( const World &world, const ViewS &view )
{
    const bool won = world.state() == StateE::WON;
    for ( int p = 0; p < world.players(); p++ )
    {
        const SquadS &q = world.squad( p );
        const float   lean = -0.02f * q.m_v;
        if ( q.m_count <= 0 && world.players() > 1 && world.state() == StateE::RUNNING )
        {
            InstanceS i;
            i.m_x = q.m_x;
            i.m_y = groundAt( q.m_x );
            i.m_yaw = 0.3f * std::sin( 2.0f * view.m_time );
            i.m_r = RankColor[p][0].x;
            i.m_g = RankColor[p][0].y;
            i.m_b = RankColor[p][0].z;
            m_lists[&m_flag].push_back( i );
        }
        auto put = [&]( const FigureS &f, const GpuMeshS *mesh, float size, Vector3 c )
        {
            InstanceS i;
            i.m_x = f.m_x;
            i.m_y = groundAt( f.m_x );
            i.m_z = -f.m_s;
            i.m_scale = size;
            i.m_yaw = won ? PI + 0.4f * std::sin( f.m_phase * 0.2f ) : -0.02f * f.m_vx;
            i.m_phase = f.m_phase;
            i.m_walk = std::min( 1.0f, 0.16f * std::sqrt( f.m_vx * f.m_vx + f.m_vs * f.m_vs ) );
            i.m_lean = lean;
            i.m_recoil = f.m_recoil;
            i.m_stretch = 0.32f * f.m_pop * std::sin( f.m_pop * 9.0f );
            if ( won )
            {
                i.m_y += 0.28f * std::fabs( std::sin( 5.5f * view.m_time + f.m_phase ) );
                i.m_recoil = -5.0f;   // the guns go up
            }
            i.m_r = c.x;
            i.m_g = c.y;
            i.m_b = c.z;
            i.m_flash = 0.28f * f.m_pop;
            m_lists[mesh].push_back( i );
        };
        for ( const FigureS &f : q.m_figures ) put( f, &m_squad[f.m_rank], RankSize[f.m_rank], RankColor[p][f.m_rank] );
        // The specialists are a head taller, so one finds them beside the armoured ones.
        for ( const FigureS &f : q.m_specialists ) put( f, &m_trade[f.m_rank], 1.3f, RankColor[p][0] );
    }
}

void Renderer::gate( const GateS &g, float side, const ViewS &view )
{
    if ( g.m_done || g.m_s > SpawnEdge ) return;
    const Vector3 right{ 1.0f, 0.0f, 0.0f }, up{ 0.0f, 1.0f, 0.0f };
    const float   white[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    const float   x = side * ( g.m_half == 0 ? ChannelX : g.m_half == 1 ? PairOuterX : PairInnerX );
    InstanceS     i;
    i.m_x = x + 0.05f * g.m_shake * std::sin( view.m_time * 80.0f );
    i.m_y = -0.1f;
    i.m_z = -g.m_s;
    if ( g.m_maxHp > 0 )
    {
        i.m_flash = 0.12f * g.m_shake;
        m_lists[&m_barrier].push_back( i );
        text3d( shortNumber( g.m_hp ), { i.m_x, 0.95f, i.m_z + 0.2f }, 1.5f, white, right, up );
        return;
    }
    Vector3     c = side > 0.0f ? Vector3{ 1.0f, 0.74f, 0.05f } : Vector3{ 0.05f, 0.42f, 1.0f };
    std::string label = "+" + shortNumber( g.m_value );
    int         trade = -1;
    switch ( g.m_kind )
    {
    case GateE::TIMES:
        c = { 0.12f, 0.8f, 0.25f };
        label = "x" + std::to_string( g.m_value );
        break;
    case GateE::PERCENT:
        c = { 0.12f, 0.8f, 0.25f };
        label = "+" + std::to_string( g.m_value ) + "%";
        break;
    case GateE::MINUS:
        c = { 0.95f, 0.1f, 0.08f };
        label = "-" + shortNumber( g.m_value );
        break;
    case GateE::RAPID:
        c = { 0.62f, 0.2f, 0.95f };
        label = ">>>";
        break;
    case GateE::CHARGE:
    {
        const int worth = std::min( 25 * g.m_value, -10 * g.m_value + int( g.m_hits / 12.0f * float( g.m_value ) ) );
        c = worth < 0 ? Vector3{ 0.85f, 0.25f, 0.2f } : Vector3{ 0.05f, 0.78f, 0.8f };
        label = ( worth >= 0 ? "+" : "" ) + std::to_string( worth );
        break;
    }
    case GateE::SNIPER:
    case GateE::FLAMER:
    case GateE::MEDIC:
        c = { 0.8f, 0.86f, 0.95f };
        trade = int( g.m_kind ) - int( GateE::SNIPER );
        break;
    default: break;
    }
    const float gone = std::min( 1.0f, std::max( 0.0f, ( g.m_s + 7.0f ) / 5.0f ) );   // passed by: folds up behind the squad
    if ( gone < 0.02f ) return;
    i.m_r = c.x;
    i.m_g = c.y;
    i.m_b = c.z;
    i.m_scale = gone;
    i.m_flash = 0.35f * g.m_shake;
    if ( g.m_ice > 0.0f )
    {
        // Frozen: pale, with splinters all around and what is left of the ice above.
        i.m_r = 0.35f + 0.25f * c.x;
        i.m_g = 0.5f + 0.25f * c.y;
        i.m_b = 0.62f + 0.25f * c.z;
        InstanceS     ice = i;
        const float   left = g.m_ice / std::max( 1.0f, g.m_iceMax ), cold[4] = { 0.6f, 0.9f, 1.0f, 0.22f };
        ice.m_scale = gone * ( 0.82f + 0.18f * left );
        ice.m_flash = 0.3f * g.m_shake;
        m_lists[&m_ice[g.m_half ? 1 : 0]].push_back( ice );
        sprite( SPRITE_GLOW, { i.m_x, 0.8f, i.m_z + 0.5f }, g.m_half ? 1.6f : 2.6f, 0.0f, cold, 0.6f, false );
        if ( g.m_s > 0.0f ) bar3d( { i.m_x, 2.15f, i.m_z }, g.m_half ? 1.5f : 2.4f, 0.17f, left, true );
    }
    m_lists[g.m_half ? &m_halfGate : &m_gate].push_back( i );
    if ( trade < 0 )
    {
        text3d( label, { i.m_x, -0.1f + 0.92f * gone, i.m_z + 0.09f }, 1.5f * gone, white, right, up, g.m_half ? 2.0f : 3.4f );
        return;
    }
    // The specialist himself stands before his gate and looks at the player.
    InstanceS f;
    f.m_x = i.m_x;
    f.m_y = 0.14f + 0.05f * std::sin( 3.0f * view.m_time + g.m_s );
    f.m_z = i.m_z + 0.42f;
    f.m_scale = 1.42f * gone;
    f.m_yaw = PI + 0.55f * std::sin( 1.7f * view.m_time );
    f.m_r = RankColor[0][0].x;
    f.m_g = RankColor[0][0].y;
    f.m_b = RankColor[0][0].z;
    m_lists[&m_trade[trade]].push_back( f );
}

void Renderer::ambience( const World &world, const ViewS &view )
{
    // Snow, sand or embers in the air: every flake's way follows from its number and the time alone.
    const ThemeE theme = world.level().m_theme;
    if ( theme == ThemeE::CANYON ) return;
    const int n = view.m_graphics == 0 ? 90 : 240;
    for ( int i = 0; i < n; i++ )
    {
        const float a = chance( i, 1 ), b = chance( i, 2 ), c = chance( i, 3 ), d = chance( i, 4 );
        auto        wrap = []( float v ) { return v - std::floor( v ); };
        const float t = view.m_time;
        if ( theme == ThemeE::GLACIER )
        {
            const float   y = 11.0f * wrap( c - t * ( 0.1f + 0.08f * d ) );
            const Vector3 p{ -12.0f + 24.0f * wrap( a + 0.02f * std::sin( t * ( 0.6f + d ) + 9.0f * b ) + 0.01f * t ), y, 9.0f - 44.0f * b };
            const float   color[4] = { 1.0f, 1.0f, 1.0f, 0.75f };
            sprite( SPRITE_SPARK, p, 0.035f + 0.035f * d, 0.0f, color, 0.0f, false );
        }
        else if ( theme == ThemeE::DESERT )
        {
            const Vector3 p{ -14.0f + 28.0f * wrap( a + t * ( 0.13f + 0.1f * d ) ), 0.15f + 2.4f * c * c, 9.0f - 50.0f * b };
            const float   color[4] = { 0.93f, 0.74f, 0.46f, 0.13f };
            sprite( SPRITE_SMOKE, p, 0.6f + 1.3f * d, 6.0f * a + t * 0.2f, color, 0.0f, false );
        }
        else
        {
            const float   life = wrap( c + t * ( 0.09f + 0.07f * d ) );
            const Vector3 p{ -10.0f + 20.0f * a + 0.7f * std::sin( t * 0.9f + 20.0f * d ), 8.0f * life, 9.0f - 46.0f * b };
            const float   color[4] = { 1.0f, 0.48f, 0.14f, 1.0f - life };
            sprite( SPRITE_SPARK, p, 0.03f + 0.03f * d, 0.0f, color, 1.0f, false );
        }
    }
}

void Renderer::sprite( int which, Vector3 at, float size, float angle, const float color[4], float glow, bool flat )
{
    const float c = size * std::cos( angle ), s = size * std::sin( angle );
    Vector3     a = flat ? Vector3{ 1.0f, 0.0f, 0.0f } : m_right, b = flat ? Vector3{ 0.0f, 0.0f, -1.0f } : m_up;
    const Vector3 u = Vector3Add( Vector3Scale( a, c ), Vector3Scale( b, s ) ), v = Vector3Add( Vector3Scale( a, -s ), Vector3Scale( b, c ) );
    const float   u0 = float( which % 4 ) / 4.0f + 0.002f, v0 = float( which / 4 ) / 2.0f + 0.004f;
    const float   u1 = u0 + 0.246f, v1 = v0 + 0.492f;
    SpriteVertexS q[4];
    const float   su[4] = { -1, 1, 1, -1 }, sv[4] = { -1, -1, 1, 1 };
    for ( int i = 0; i < 4; i++ )
    {
        q[i].m_pos[0] = at.x + su[i] * u.x + sv[i] * v.x;
        q[i].m_pos[1] = at.y + su[i] * u.y + sv[i] * v.y;
        q[i].m_pos[2] = at.z + su[i] * u.z + sv[i] * v.z;
        q[i].m_uv[0] = su[i] < 0 ? u0 : u1;
        q[i].m_uv[1] = sv[i] < 0 ? v1 : v0;
        for ( int k = 0; k < 3; k++ ) q[i].m_color[k] = color[k] * color[3];
        q[i].m_color[3] = color[3] * ( 1.0f - glow );
    }
    for ( int i : { 0, 1, 2, 0, 2, 3 } ) m_sprites.push_back( q[i] );
}

void Renderer::strip( float x, float s0, float s1, float half, const float color[4], float glow )
{
    // Flat on the lane, evenly coloured: the middle of the soft disc is.
    const float   u = float( SPRITE_SHADE % 4 ) / 4.0f + 0.125f, v = float( SPRITE_SHADE / 4 ) / 2.0f + 0.25f, y = groundAt( x ) + 0.06f;
    SpriteVertexS q[4];
    const float   su[4] = { -1, 1, 1, -1 }, at[4] = { s0, s0, s1, s1 };
    for ( int i = 0; i < 4; i++ ) q[i] = { { x + half * su[i], y, -at[i] }, { u, v }, { color[0] * color[3], color[1] * color[3], color[2] * color[3], color[3] * ( 1.0f - glow ) } };
    for ( int i : { 0, 1, 2, 0, 2, 3 } ) m_sprites.push_back( q[i] );
}

void Renderer::fire( const World &world, const ViewS &view )
{
    // Tongues along the trail; each one's way follows from its number and the time.
    for ( const FireS &f : world.fires() )
    {
        const float in = std::min( 1.0f, 4.0f * ( FireTime - f.m_time ) ), out = std::min( 1.0f, 1.4f * f.m_time ), all = in * out;
        const float black[4] = { 0.03f, 0.01f, 0.0f, 0.6f * all }, glow[4] = { 1.0f, 0.3f, 0.05f, 0.5f * all * ( 0.85f + 0.15f * std::sin( 21.0f * view.m_time ) ) };
        strip( f.m_x, FireFrom, FireTo, FireHalf, black, 0.0f );
        strip( f.m_x, FireFrom, FireTo, 0.85f * FireHalf, glow, 1.0f );
        const int n = view.m_graphics == 0 ? 60 : 130;
        for ( int i = n - 1; i >= 0; i-- )
        {
            const float   place = ( float( i ) + chance( i, 11 ) ) / float( n ), s = FireTo + ( FireFrom - FireTo ) * ( 1.0f - place );
            const float   t = view.m_time * ( 1.5f + chance( i, 12 ) ) + chance( i, 13 ), life = t - std::floor( t ), size = ( 0.62f - 0.42f * life ) * ( 0.7f + 0.6f * chance( i, 14 ) ) * all;
            const Vector3 p{ f.m_x + ( 1.8f * chance( i, 15 ) - 0.9f ) * FireHalf + 0.12f * std::sin( 9.0f * t ), groundAt( f.m_x ) + 0.15f + 1.35f * life, -s };
            const float   hot[4] = { 1.0f, 0.72f - 0.5f * life, 0.14f * ( 1.0f - life ), 0.8f * ( 1.0f - life ) * all };
            sprite( i % 3 ? SPRITE_SMOKE : SPRITE_GLOW, p, size, 6.0f * chance( i, 16 ) + t, hot, 0.92f, false );
        }
    }
}

void Renderer::streak( Vector3 a, Vector3 b, float width, const float color[4] )
{
    const Vector3 along = Vector3Subtract( b, a );
    const Vector3 side = Vector3Scale( Vector3Normalize( Vector3CrossProduct( along, Vector3Subtract( m_eye, b ) ) ), width );
    const float   u0 = 0.25f + 0.002f, u1 = u0 + 0.246f, v0 = 0.504f, v1 = 0.996f;
    const Vector3 p[4] = { Vector3Subtract( a, side ), Vector3Subtract( b, side ), Vector3Add( b, side ), Vector3Add( a, side ) };
    const float   uv[4][2] = { { u0, v1 }, { u1, v1 }, { u1, v0 }, { u0, v0 } };
    SpriteVertexS q[4];
    for ( int i = 0; i < 4; i++ )
    {
        q[i] = { { p[i].x, p[i].y, p[i].z }, { uv[i][0], uv[i][1] }, { color[0] * color[3], color[1] * color[3], color[2] * color[3], 0.25f * color[3] } };
    }
    for ( int i : { 0, 1, 2, 0, 2, 3 } ) m_sprites.push_back( q[i] );
}

void Renderer::text3d( const std::string &text, Vector3 at, float height, const float color[4], Vector3 right, Vector3 up, float room )
{
    float width = 0.0f;
    for ( char c : text ) width += m_glyphWidth.count( c ) ? m_glyphWidth[c] * height : 0.0f;
    // A long number shrinks to fit its gate.
    if ( right.x == 1.0f && width > room )
    {
        height *= room / width;
        width = room;
    }
    const float tw = float( m_glyphs.texture.width ), th = float( m_glyphs.texture.height );
    float       x = -0.5f * width;
    for ( char c : text )
    {
        const auto it = m_glyphPlace.find( c );
        if ( it == m_glyphPlace.end() ) continue;
        const Rectangle r = it->second;
        const float     adv = m_glyphWidth[c] * height, half = 0.5f * height * r.width / r.height, mid = x + 0.5f * adv;
        const float     su[4] = { -half, half, half, -half }, sv[4] = { -0.5f * height, -0.5f * height, 0.5f * height, 0.5f * height };
        SpriteVertexS   q[4];
        for ( int i = 0; i < 4; i++ )
        {
            const Vector3 p = Vector3Add( at, Vector3Add( Vector3Scale( right, mid + su[i] ), Vector3Scale( up, sv[i] ) ) );
            q[i].m_pos[0] = p.x;
            q[i].m_pos[1] = p.y;
            q[i].m_pos[2] = p.z;
            q[i].m_uv[0] = ( su[i] < 0 ? r.x : r.x + r.width ) / tw;
            q[i].m_uv[1] = 1.0f - ( sv[i] < 0 ? r.y + r.height : r.y ) / th;   // the target lies upside down
            for ( int k = 0; k < 3; k++ ) q[i].m_color[k] = color[k] * color[3];
            q[i].m_color[3] = color[3];
        }
        for ( int i : { 0, 1, 2, 0, 2, 3 } ) m_texts.push_back( q[i] );
        x += adv;
    }
}

void Renderer::bar3d( Vector3 at, float width, float height, float share, bool ice )
{
    auto rect = [&]( float x0, float x1, float h, float r, float g, float b, float a )
    {
        const float   u0 = 0.75f + 0.08f, v0 = 0.66f;
        SpriteVertexS q[4];
        const float   su[4] = { x0, x1, x1, x0 }, sv[4] = { -h, -h, h, h };
        for ( int i = 0; i < 4; i++ )
        {
            const Vector3 p = Vector3Add( at, Vector3Add( Vector3Scale( m_right, su[i] ), Vector3Scale( m_up, sv[i] ) ) );
            q[i] = { { p.x, p.y, p.z }, { u0 + ( i == 1 || i == 2 ? 0.05f : 0.0f ), v0 + ( i > 1 ? 0.1f : 0.0f ) }, { r * a, g * a, b * a, a } };
        }
        for ( int i : { 0, 1, 2, 0, 2, 3 } ) m_sprites.push_back( q[i] );
    };
    const float w = 0.5f * width, h = 0.5f * height;
    rect( -w - 0.08f, w + 0.08f, h + 0.08f, 0.05f, 0.05f, 0.08f, 0.85f );
    rect( -w, -w + width * std::min( 1.0f, std::max( 0.0f, share ) ), h, ice ? 0.35f : 1.0f, ice ? 0.85f : 0.25f, ice ? 1.0f : 0.15f, 1.0f );
}

void Renderer::drawInstances( const GpuMeshS &mesh, const std::vector<InstanceS> &all )
{
    if ( all.empty() ) return;
    glBindVertexArray( mesh.m_vao );
    glBindBuffer( GL_ARRAY_BUFFER, m_instances );
    glBufferData( GL_ARRAY_BUFFER, GLsizeiptr( all.size() * sizeof( InstanceS ) ), all.data(), GL_STREAM_DRAW );
    for ( unsigned i = 0; i < 4; i++ )
    {
        glVertexAttribPointer( 4 + i, 4, GL_FLOAT, GL_FALSE, sizeof( InstanceS ), reinterpret_cast<void *>( size_t( i ) * 16 ) );
    }
    glDrawElementsInstanced( GL_TRIANGLES, mesh.m_indices, GL_UNSIGNED_INT, nullptr, GLsizei( all.size() ) );
    m_triangles += mesh.m_indices / 3 * int( all.size() );
}

void Renderer::lights( unsigned p )
{
    const ThemeS &t = *m_theme;
    setVec3( p, "uSun", t.m_sun );
    setVec3( p, "uSunCol", t.m_sunCol );
    setVec3( p, "uSky", t.m_sky );
    setVec3( p, "uBounce", t.m_bounce );
    setVec3( p, "uFogCol", t.m_fogCol );
    setVec3( p, "uFogSun", t.m_fogSun );
    glUniform2f( glGetUniformLocation( p, "uFog" ), t.m_fogStart, t.m_fogDensity );
    setVec3( p, "uEye", m_eye );
    setMatrix( p, "uView", m_viewProj );
    setMatrix( p, "uShadowMat", m_shadowMat );
    setVec4( p, "uShadowInfo", { m_shadowSize ? 1.0f : 0.0f, 1.0f / float( std::max( 1, m_shadowSize ) ), WallTop + 1.2f, WallTopX } );
    setVec4( p, "uFlash", m_flash );
    setVec3( p, "uFlashCol", { 3.2f, 1.9f, 0.8f } );
    glUniform1i( glGetUniformLocation( p, "uShadow" ), 4 );
}

void Renderer::flush( std::vector<SpriteVertexS> &batch, unsigned texture )
{
    if ( batch.empty() ) return;
    glActiveTexture( GL_TEXTURE0 );
    glBindTexture( GL_TEXTURE_2D, texture );
    glBindVertexArray( m_spriteVao );
    glBindBuffer( GL_ARRAY_BUFFER, m_spriteVbo );
    glBufferData( GL_ARRAY_BUFFER, GLsizeiptr( batch.size() * sizeof( SpriteVertexS ) ), batch.data(), GL_STREAM_DRAW );
    glDrawArrays( GL_TRIANGLES, 0, GLsizei( batch.size() ) );
}

void Renderer::draw( const World &world, const Effects &effects, const ViewS &view )
{
    static const Vector3 Sun = Vector3Normalize( { 0.42f, 0.86f, 0.36f } );
    static const ThemeS  Themes[int( ThemeE::COUNT )] = {
        // The canyon: a clear late morning, blue haze at the end.
        { Sun, { 3.1f, 2.75f, 2.25f }, { 0.62f, 0.78f, 1.02f }, { 0.4f, 0.34f, 0.28f }, { 0.55f, 0.69f, 0.88f }, { 0.95f, 0.88f, 0.76f }, { 0.2f, 0.42f, 0.86f }, 42.0f, 0.0072f,
          { 0.56f, 0.53f, 0.49f }, { 0.44f, 0.44f, 0.46f }, { 0.05f, 0.26f, 0.5f }, { 0.5f, 0.3f, 0.05f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.78f, 0.06f, 0.05f } },
        // The desert: warm, dusty.
        { Sun, { 3.5f, 2.75f, 1.85f }, { 0.72f, 0.74f, 0.78f }, { 0.56f, 0.4f, 0.24f }, { 0.92f, 0.72f, 0.47f }, { 1.15f, 0.88f, 0.55f }, { 0.36f, 0.55f, 0.82f }, 36.0f, 0.0085f,
          { 0.54f, 0.39f, 0.26f }, { 0.52f, 0.35f, 0.22f }, { 0.05f, 0.27f, 0.42f }, { 0.55f, 0.27f, 0.03f }, { 0.42f, 0.28f, 0.15f, 0.58f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.72f, 0.08f, 0.04f } },
        // The glacier: cold light, snow on the stones.
        { Sun, { 2.6f, 2.6f, 2.6f }, { 0.66f, 0.86f, 1.16f }, { 0.46f, 0.54f, 0.66f }, { 0.74f, 0.86f, 1.0f }, { 1.05f, 1.02f, 0.95f }, { 0.3f, 0.52f, 0.86f }, 34.0f, 0.0088f,
          { 0.4f, 0.47f, 0.56f }, { 0.36f, 0.44f, 0.55f }, { 0.03f, 0.25f, 0.55f }, { 0.46f, 0.28f, 0.08f }, { 0.36f, 0.42f, 0.5f, 0.74f }, { 1.0f, 1.0f, 1.0f, 0.0f }, { 0.7f, 0.05f, 0.09f } },
        // The embers: evening, fire in the joints.
        { Sun, { 1.75f, 1.02f, 0.72f }, { 0.44f, 0.36f, 0.5f }, { 0.46f, 0.2f, 0.12f }, { 0.3f, 0.12f, 0.13f }, { 0.75f, 0.27f, 0.12f }, { 0.09f, 0.05f, 0.12f }, 38.0f, 0.0085f,
          { 0.5f, 0.45f, 0.47f }, { 0.46f, 0.4f, 0.42f }, { 0.04f, 0.16f, 0.4f }, { 0.42f, 0.2f, 0.03f }, { 0.1f, 0.1f, 0.1f, 0.0f }, { 2.6f, 0.62f, 0.08f, 1.0f }, { 0.75f, 0.05f, 0.03f } },
    };
    m_theme = &Themes[int( world.level().m_theme )];
    rlDrawRenderBatchActive();
    int target = 0;
    glGetIntegerv( GL_DRAW_FRAMEBUFFER_BINDING, &target );
    m_triangles = 0;
    placeCamera( world, effects, view );
    m_flash = { effects.m_flashX, 1.2f, -effects.m_flashS, effects.m_flash };
    gather( world, effects, view );

    // How long the card needs is asked four pictures later, so nobody waits for the answer.
    const unsigned clock = m_clocks[m_clock % 4];
    if ( m_timed && m_clock >= 4 )
    {
        GLuint ready = 0;
        glGetQueryObjectuiv( clock, GL_QUERY_RESULT_AVAILABLE, &ready );
        GLuint64 nanos = 0;
        if ( ready ) queryResult( clock, &nanos );
        m_gpuTime = float( double( nanos ) * 1e-9 );
    }
    m_clock++;
    if ( m_timed ) glBeginQuery( GL_TIME_ELAPSED, clock );

    glEnable( GL_DEPTH_TEST );
    glDepthMask( GL_TRUE );
    glDepthFunc( GL_LEQUAL );
    glDisable( GL_BLEND );
    glEnable( GL_CULL_FACE );

    // The shadow picture: the near figures in the simpler meshes.
    const int wanted = view.m_graphics == 2 ? 2048 : view.m_graphics == 1 ? 1024 : 0;
    if ( wanted != m_shadowSize )
    {
        m_shadowSize = wanted;
        if ( !m_shadowMap ) glGenTextures( 1, &m_shadowMap );
        const int size = std::max( 1, wanted );
        glBindTexture( GL_TEXTURE_2D, m_shadowMap );
        glTexImage2D( GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, size, size, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr );
        glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
        glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
        glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
        glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
        glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE );
        glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL );
        glBindFramebuffer( GL_FRAMEBUFFER, m_shadowFbo );
        glFramebufferTexture2D( GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_shadowMap, 0 );
        const GLenum none = GL_NONE;
        glDrawBuffers( 1, &none );
        glReadBuffer( GL_NONE );
    }
    if ( m_shadowSize )
    {
        glBindFramebuffer( GL_FRAMEBUFFER, m_shadowFbo );
        glViewport( 0, 0, m_shadowSize, m_shadowSize );
        glClear( GL_DEPTH_BUFFER_BIT );
        glUseProgram( m_shadowProgram );
        setMatrix( m_shadowProgram, "uView", m_shadowMat );
        glUniform1f( glGetUniformLocation( m_shadowProgram, "uTime" ), view.m_time );
        glEnable( GL_POLYGON_OFFSET_FILL );
        glPolygonOffset( 1.6f, 3.0f );
        std::vector<InstanceS> some;
        for ( const auto &l : m_lists )
        {
            const GpuMeshS *mesh = l.first;
            if ( mesh == &m_crowd[0] || mesh == &m_banner ) continue;
            some.clear();
            for ( const InstanceS &i : l.second )
            {
                if ( i.m_z > -52.0f ) some.push_back( i );
            }
            const GpuMeshS *simple = mesh == &m_crowd[2] ? &m_crowd[1] : mesh == &m_crowd[1] ? &m_crowd[0] : mesh == &m_brute[1] ? &m_brute[0] : mesh == &m_shield[2] ? &m_shield[1] : mesh == &m_runner[1] ? &m_runner[0] : mesh == &m_carrier[1] ? &m_carrier[0] : mesh;
            drawInstances( *simple, some );
        }
        glDisable( GL_POLYGON_OFFSET_FILL );
        glBindFramebuffer( GL_FRAMEBUFFER, unsigned( target ) );
    }
    glViewport( 0, 0, view.m_width, view.m_height );
    glClear( GL_DEPTH_BUFFER_BIT );
    glActiveTexture( GL_TEXTURE4 );
    glBindTexture( GL_TEXTURE_2D, m_shadowMap );
    glActiveTexture( GL_TEXTURE0 );

    // Figures first: they hide much of the ground.
    glUseProgram( m_figure );
    lights( m_figure );
    glUniform1f( glGetUniformLocation( m_figure, "uTime" ), view.m_time );
    for ( const auto &l : m_lists )
    {
        const bool cloth = l.first == &m_banner || ( l.first >= m_giant && l.first < m_giant + Giants );
        if ( cloth ) glDisable( GL_CULL_FACE );
        drawInstances( *l.first, l.second );
        if ( cloth ) glEnable( GL_CULL_FACE );
    }

    glDisable( GL_CULL_FACE );
    glUseProgram( m_canyon );
    lights( m_canyon );
    const ThemeS &t = *m_theme;
    setVec3( m_canyon, "uFloorTone", t.m_floor );
    setVec3( m_canyon, "uWallTone", t.m_wall );
    setVec3( m_canyon, "uPaintL", t.m_paintL );
    setVec3( m_canyon, "uPaintR", t.m_paintR );
    setVec4( m_canyon, "uCover", t.m_cover );
    setVec4( m_canyon, "uGlow", t.m_glow );
    setVec4( m_canyon, "uCrowd", { world.front(), world.enemies().size() > 60 ? 1.0f : 0.0f, 0.0f, 0.0f } );
    glUniform1f( glGetUniformLocation( m_canyon, "uTime" ), view.m_time );
    static const char *const Names[4] = { "uFloor", "uFloorN", "uWall", "uWallN" };
    for ( int i = 0; i < 4; i++ )
    {
        glActiveTexture( GLenum( GL_TEXTURE0 + i ) );
        glBindTexture( GL_TEXTURE_2D, m_textures[i] );
        glUniform1i( glGetUniformLocation( m_canyon, Names[i] ), i );
    }
    glBindVertexArray( m_canyonMesh.m_vao );
    glDrawElements( GL_TRIANGLES, m_canyonMesh.m_indices, GL_UNSIGNED_INT, nullptr );
    m_triangles += m_canyonMesh.m_indices / 3;

    glUseProgram( m_sky );
    lights( m_sky );
    setMatrix( m_sky, "uInverse", m_inverse );
    setVec3( m_sky, "uTop", t.m_top );
    glBindVertexArray( m_emptyVao );
    glDrawArrays( GL_TRIANGLES, 0, 3 );

    // Numbers and sprites, colour multiplied by alpha.
    glEnable( GL_BLEND );
    glBlendEquation( GL_FUNC_ADD );
    glBlendFunc( GL_ONE, GL_ONE_MINUS_SRC_ALPHA );
    glDepthMask( GL_FALSE );
    glUseProgram( m_spriteProgram );
    lights( m_spriteProgram );
    glUniform1i( glGetUniformLocation( m_spriteProgram, "uTex" ), 0 );
    flush( m_sprites, m_sheet );
    flush( m_texts, m_glyphs.texture.id );

    if ( m_timed ) glEndQuery( GL_TIME_ELAPSED );

    // Everything back to what raylib expects.
    glDepthMask( GL_TRUE );
    glDisable( GL_DEPTH_TEST );
    glEnable( GL_CULL_FACE );
    for ( int i = 4; i >= 0; i-- )
    {
        glActiveTexture( GLenum( GL_TEXTURE0 + i ) );
        glBindTexture( GL_TEXTURE_2D, 0 );
    }
    glBindVertexArray( 0 );
    glBindBuffer( GL_ARRAY_BUFFER, 0 );
    glUseProgram( 0 );
    glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
    rlSetBlendMode( RL_BLEND_ADDITIVE );
    rlSetBlendMode( RL_BLEND_ALPHA );   // makes rlgl set its own blending again
}

} // namespace adinfantry
