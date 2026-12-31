/**
 * @file Governor.h
 * @brief Picks the graphics level by itself: lower when the frame rate drops, higher again when there is room.
 * @author Rene Weller
 */
#pragma once

namespace adinfantry
{

/**
 * @brief Watches how long the pictures take. No window in here, so the checks can feed it made-up times.
 *
 * Down goes it after two seconds of missed frames. Up again only while the graphics card needs less than half a frame
 * for eight seconds in a row, and a level that has just failed is tried again after a growing pause.
 */
class Governor
{
public:
    static constexpr int Levels = 3;

    /// Starts anew. @param[in] level 0 low .. 2 high
    void start( int level );

    /**
     * @brief One more picture.
     * @param[in] dt seconds since the last one
     * @param[in] work seconds the graphics card and the processor really worked on it; 0 when unknown
     * @param[in] budget seconds a picture may take: 1/60, or the screen's own rate when that is slower
     * @return the level for the next one
     */
    int frame( float dt, float work, float budget );

    /// @return the level now
    int level() const { return m_level; }

private:
    int   m_level = Levels - 1;
    float m_slow = 0.0f;     ///< seconds of too long pictures, falling again with good ones
    float m_calm = 0.0f;     ///< seconds with plenty of room
    float m_wait = 1.5f;     ///< seconds in which nothing is judged: loading, a level just changed
    float m_ban = 0.0f;      ///< seconds until the level above may be tried again
    float m_pause = 20.0f;   ///< the next ban's length
};

} // namespace adinfantry
