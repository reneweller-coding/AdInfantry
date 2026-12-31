/**
 * @file Governor.cpp
 * @brief The automatic graphics level; see Governor.h.
 * @author Rene Weller
 */
#include "Governor.h"

#include <algorithm>

namespace adinfantry
{

void Governor::start( int level )
{
    *this = Governor{};
    m_level = std::min( std::max( level, 0 ), Levels - 1 );
}

int Governor::frame( float dt, float work, float budget )
{
    // A single long pause (a page is built, the window was moved) says nothing.
    const float time = std::min( dt, 0.25f );
    m_ban = std::max( 0.0f, m_ban - time );
    if ( m_wait > 0.0f )
    {
        m_wait -= time;
        return m_level;
    }
    // With vertical sync a picture that just misses its turn waits for the next one: then the time jumps to twice the
    // budget. The work alone tells it before that happens.
    const bool slow = dt > 1.12f * budget || work > 0.97f * budget;
    if ( slow ) m_slow += time;
    else m_slow = std::max( 0.0f, m_slow - 1.5f * time );
    if ( !slow && work > 0.0f && work < 0.45f * budget ) m_calm += time;
    else m_calm = std::max( 0.0f, m_calm - 3.0f * time );

    if ( m_slow > 2.0f && m_level > 0 )
    {
        m_level--;
        m_slow = m_calm = 0.0f;
        m_wait = 1.0f;
        m_ban = m_pause;
        m_pause = std::min( 4.0f * m_pause, 600.0f );
    }
    else if ( m_calm > 8.0f && m_ban <= 0.0f && m_level < Levels - 1 )
    {
        m_level++;
        m_slow = m_calm = 0.0f;
        m_wait = 1.0f;
    }
    return m_level;
}

} // namespace adinfantry
