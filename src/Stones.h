/**
 * @file Stones.h
 * @brief The canyon's masonry, computed when the game starts: paving and wall blocks as colour and normal pictures.
 * @author Rene Weller
 */
#pragma once

#include <cstdint>
#include <vector>

namespace adinfantry
{

/// A square picture that repeats, RGBA.
struct PictureS
{
    int                  m_size = 0;
    std::vector<uint8_t> m_pixels;
};

/// How a wall is laid.
struct MasonryS
{
    int   m_rows = 8;              ///< courses in the picture
    float m_length = 1.9f;         ///< a block's mean length in heights of a course
    float m_joint = 0.022f;        ///< half a joint's width, of the picture
    float m_bevel = 0.03f;         ///< width of the worn edge, of the picture
    float m_rough = 1.0f;          ///< how uneven the faces are
    unsigned m_seed = 1;
};

/**
 * @brief Lays the stones.
 * @param[in] size pixels per side, a power of two
 * @param[in] masonry how
 * @param[out] color grey stone with a hint of colour; a: 0 in a joint .. 1 on a face
 * @param[out] normal tangent space normals; a: a coarse noise for snow, sand and worn paint
 */
void layStones( int size, const MasonryS &masonry, PictureS &color, PictureS &normal );

} // namespace adinfantry
