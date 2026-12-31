/**
 * @file Assets.h
 * @brief Files built into the program (cmake/Embed.cmake) and the folder beside it.
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace adinfantry
{

/**
 * @brief A file built into the program.
 * @param[in] name its name without a folder
 * @param[out] size its bytes, 0 when there is none
 * @return its content or nullptr
 */
const unsigned char *embeddedAsset( const char *name, int *size );

/// @return the assets folder beside the program, else the one of the source tree
std::string assetsDir();

} // namespace adinfantry
