/**
 * @file Mesh.h
 * @brief The toy figures and the steel: meshes built from ellipsoids, tubes and boxes, moved by the vertex shader.
 *
 * Every vertex names its part (leg, arm, head ...) and the height and depth of the joint it turns about, so one mesh
 * walks, shoots, cheers and falls without a skeleton on the processor. Figures face -z (away from the camera).
 *
 * @author Rene Weller
 */
#pragma once

#include <cstdint>
#include <vector>

namespace adinfantry
{

/// The parts the vertex shader moves (src/Shaders.h has the same numbers).
enum PartE
{
    PART_BODY = 0,
    PART_LEG_L = 1,
    PART_LEG_R = 2,
    PART_ARM_L = 3,
    PART_ARM_R = 4,
    PART_HEAD = 5,
    PART_GUN = 6,       ///< kicks back with a shot
    PART_CLOTH = 7,     ///< sways in the wind
    PART_STILL = 8      ///< no figure at all: gates, steel, stone
};

struct VertexS
{
    float   m_pos[3];
    float   m_normal[3];
    uint8_t m_color[4];   ///< a: how much the instance's tint colours it
    float   m_part[3];    ///< the part, its joint's y and z
};

struct ColorS
{
    uint8_t m_r = 255, m_g = 255, m_b = 255;
    uint8_t m_tint = 0;    ///< 255: the instance's tint times this colour
};

struct Vec3S
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

/// Which part a shape belongs to and where its joint is.
struct JointS
{
    int   m_part = PART_BODY;
    float m_y = 0.0f, m_z = 0.0f;
};

/// Collects triangles.
class MeshBuilder
{
public:
    std::vector<VertexS>  m_vertices;
    std::vector<uint32_t> m_indices;

    /**
     * @brief An ellipsoid or a zone of it.
     * @param[in] c its middle
     * @param[in] r its half axes
     * @param[in] segments around
     * @param[in] rings from top to bottom
     * @param[in] color of all its vertices
     * @param[in] joint its part
     * @param[in] from start of the zone, 0 the top
     * @param[in] to end of the zone, 1 the bottom
     */
    void ellipsoid( Vec3S c, Vec3S r, int segments, int rings, ColorS color, JointS joint = {}, float from = 0.0f, float to = 1.0f );

    /**
     * @brief A tube with closed ends between two points.
     * @param[in] a one end
     * @param[in] b the other end
     * @param[in] ra radius at a
     * @param[in] rb radius at b
     * @param[in] segments around
     * @param[in] color of all its vertices
     * @param[in] joint its part
     */
    void tube( Vec3S a, Vec3S b, float ra, float rb, int segments, ColorS color, JointS joint = {} );

    /**
     * @brief A box with slightly broken edges.
     * @param[in] c its middle
     * @param[in] h half its size
     * @param[in] color of all its vertices
     * @param[in] joint its part
     * @param[in] bevel width of the broken edges, 0 for none
     */
    void box( Vec3S c, Vec3S h, ColorS color, JointS joint = {}, float bevel = 0.0f );

    /**
     * @brief A flat quad.
     * @param[in] a,b,c,d its corners, counter-clockwise from the front
     * @param[in] color of its vertices
     * @param[in] joint its part
     */
    void quad( Vec3S a, Vec3S b, Vec3S c, Vec3S d, ColorS color, JointS joint = {} );

    /// @return triangles so far
    int triangles() const { return int( m_indices.size() / 3 ); }

private:
    uint32_t add( Vec3S p, Vec3S n, ColorS color, JointS joint );
};

/// One of the squad: rank 0 soldier, 1 sergeant with a minigun, 2 armoured trooper, 3 colossus.
MeshBuilder squadMesh( int rank );

/// A specialist of the squad: 0 sharpshooter with hood and long rifle, 1 flamethrower with his tanks, 2 medic.
MeshBuilder specialistMesh( int trade );

/// One of the crowd; detail 2 near, 1 middle, 0 far (some forty triangles). @param[in] arms false: without arms and club
MeshBuilder crowdMesh( int detail, bool arms = true );

/// A shield bearer: one of the crowd behind an iron shield. @param[in] detail as above
MeshBuilder shieldMesh( int detail );

/// A runner: slim, winged helmet, two daggers. @param[in] detail 1 near, 0 far
MeshBuilder runnerMesh( int detail );

/// Somebody who carries a powder barrel over his head. @param[in] detail 1 near, 0 far
MeshBuilder carrierMesh( int detail );

/// A big one of the crowd with a horned helmet and a hammer; detail 1 or 0.
MeshBuilder bruteMesh( int detail );

/// The giant.
/// @param[in] kind 0 stone, 1 sand, 2 ice, 3 fire, as GiantE counts them
MeshBuilder bossMesh( int kind );

/// A gate's panel; its colour comes from the instance. @param[in] half half its width in metres
MeshBuilder gateMesh( float half );

/// The giant's stone, about 1 m in radius.
/// What a giant throws. @param[in] kind 0 a rock, 1 a lump of sandstone, 2 a ball of ice, 3 glowing slag
MeshBuilder rockMesh( int kind );

/// The heap of earth that wanders where the sand giant digs.
MeshBuilder moundMesh();

/// Ice grown over a gate. @param[in] half half the gate's width
MeshBuilder iceMesh( float half );

/// A little flag on a pole: here a beaten squad comes back.
MeshBuilder flagMesh();

/// A steel wall with warning stripes. @param[in] width metres @param[in] height metres
MeshBuilder steelMesh( float width, float height );

/// A banner on a pole for the canyon walls.
MeshBuilder bannerMesh();

/// A bomb of the air strike.
MeshBuilder bombMesh();

} // namespace adinfantry
