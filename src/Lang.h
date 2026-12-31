/**
 * @file Lang.h
 * @brief Two languages: every text on the screen is written L( "deutsch", "english" ).
 * @author Rene Weller
 */
#pragma once

namespace adinfantry
{

/// 0 German, 1 English.
inline int g_language = 0;

/// @return the text of the chosen language
inline const char *L( const char *de, const char *en )
{
    return g_language == 0 ? de : en;
}

} // namespace adinfantry
