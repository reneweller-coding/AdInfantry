/**
 * @file Renderer.h
 * @brief The picture of the world: canyon, crowd, gates, sprites and the numbers on the steel.
 * @author Rene Weller
 */
#pragma once

#include "Effects.h"
#include "Mesh.h"

#include <raylib.h>

#include <map>
#include <string>
#include <vector>

namespace adinfantry
{

/// What the vertex shader gets per figure.
struct InstanceS
{
    float m_x = 0.0f, m_y = 0.0f, m_z = 0.0f, m_scale = 1.0f;
    float m_yaw = 0.0f, m_phase = 0.0f, m_walk = 0.0f, m_raise = 0.0f;
    float m_r = 1.0f, m_g = 1.0f, m_b = 1.0f, m_flash = 0.0f;
    float m_recoil = 0.0f, m_stretch = 0.0f, m_fall = 0.0f, m_lean = 0.0f;
};

/// Where the camera stands in the game: behind the squad, high enough to see the column's end.
struct ViewS
{
    int   m_width = 1280, m_height = 720;
    float m_time = 0.0f;           ///< seconds, for wind and embers
    int   m_graphics = 2;          ///< 0 low, 1 medium, 2 high
    bool  m_shake = true;
    bool  m_numbers = true;        ///< the head count above the squad
    float m_dt = 0.0f;             ///< since the last picture, for the camera's inertia
    int   m_shot = 0;              ///< 0 the game, 1 title, 2.. close-ups for the picture tool
};

class Renderer
{
public:
    /**
     * @brief Loads the shaders, lays the stones and builds the meshes; needs the window.
     * @param[in] font the game's font as TTF data
     * @param[in] fontSize its bytes
     * @return false when a shader does not compile
     */
    bool init( const unsigned char *font, int fontSize );

    /// Draws the world into the current target.
    void draw( const World &world, const Effects &effects, const ViewS &view );

    /// Puts the camera where it belongs at once (a new level).
    void cut() { m_cameraSet = false; }

    /**
     * @brief The place on the squad's line under a point of the picture (steering with the mouse).
     * @param[in] across 0 the picture's left edge .. 1 the right one
     * @return x in the canyon
     */
    float laneAt( float across ) const;

    /// @return triangles of the last picture
    int triangles() const { return m_triangles; }

    /// @return seconds the graphics card needed for one of the last pictures; 0 when it cannot tell
    float gpuTime() const { return m_gpuTime; }

private:
    struct GpuMeshS
    {
        unsigned m_vao = 0, m_vbo = 0, m_ebo = 0;
        int      m_indices = 0;
    };
    struct ThemeS;
    struct SpriteVertexS
    {
        float m_pos[3];
        float m_uv[2];
        float m_color[4];
    };

    unsigned program( const char *name, const char *vs, const char *fs );
    GpuMeshS upload( const MeshBuilder &mesh );
    void     buildCanyon();
    void     buildSprites();
    void     buildGlyphs( const unsigned char *font, int fontSize );
    void     placeCamera( const World &world, const Effects &effects, const ViewS &view );
    void     gather( const World &world, const Effects &effects, const ViewS &view );
    void     drawInstances( const GpuMeshS &mesh, const std::vector<InstanceS> &all );
    void     lights( unsigned program );
    void     sprite( int which, Vector3 at, float size, float angle, const float color[4], float glow, bool flat );
    void     strip( float x, float s0, float s1, float half, const float color[4], float glow );
    void     fire( const World &world, const ViewS &view );
    void     streak( Vector3 a, Vector3 b, float width, const float color[4] );
    void     text3d( const std::string &text, Vector3 at, float height, const float color[4], Vector3 right, Vector3 up, float room = 3.4f );
    void     gatherSquads( const World &world, const ViewS &view );
    void     gate( const GateS &g, float side, const ViewS &view );
    void     bar3d( Vector3 at, float width, float height, float share, bool ice = false );
    void     flush( std::vector<SpriteVertexS> &batch, unsigned texture );
    void     ambience( const World &world, const ViewS &view );

    unsigned m_figure = 0, m_shadowProgram = 0, m_canyon = 0, m_sky = 0, m_spriteProgram = 0;
    GpuMeshS m_squad[Ranks], m_trade[Trades], m_crowd[3], m_brute[2], m_shield[3], m_runner[2], m_carrier[2], m_giant[Giants], m_rock[Giants], m_mound, m_ice[2], m_flag, m_gate, m_halfGate, m_barrier, m_door, m_banner, m_bomb, m_canyonMesh;
    unsigned m_instances = 0, m_spriteVao = 0, m_spriteVbo = 0, m_emptyVao = 0;
    unsigned m_shadowFbo = 0, m_shadowMap = 0;
    int      m_shadowSize = 0;
    unsigned m_textures[4] = {};         ///< floor, its normals, wall, its normals
    unsigned m_sheet = 0;
    RenderTexture2D m_glyphs{};
    std::map<char, Rectangle> m_glyphPlace;
    std::map<char, float>     m_glyphWidth;
    int      m_triangles = 0;
#if defined( ADINFANTRY_GLES )
    bool     m_timed = false;            ///< the timer queries work (an extension there)
#else
    bool     m_timed = true;
#endif
    unsigned m_clocks[4] = {};           ///< timer queries, one per picture in turn
    int      m_clock = 0;                ///< pictures asked for so far
    float    m_gpuTime = 0.0f;

    std::map<const GpuMeshS *, std::vector<InstanceS>> m_lists;
    std::vector<SpriteVertexS> m_sprites, m_texts;
    const ThemeS *m_theme = nullptr;
    Matrix        m_viewProj{}, m_inverse{}, m_shadowMat{};
    Vector3       m_eye{}, m_right{}, m_up{};
    Vector4       m_flash{};
    bool          m_cameraSet = false;
    float         m_camX = 0.0f, m_camSize = 0.0f;
};

/// @return the ground's height at x: the lane, the kerbs, the lower channels
float groundAt( float x );

} // namespace adinfantry
