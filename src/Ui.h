/**
 * @file Ui.h
 * @brief Text and shapes of the menus and the display, in units of a 720 high screen.
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

#include <string>

namespace adinfantry
{

/// Text alignment.
enum class AlignE { LEFT, CENTER, RIGHT };

const Color Ink{ 14, 16, 26, 255 };
const Color Paper{ 244, 246, 252, 255 };
const Color Blue{ 40, 122, 255, 255 };
const Color Gold{ 255, 200, 50, 255 };
const Color Red{ 236, 62, 48, 255 };
const Color Green{ 62, 200, 96, 255 };
const Color Grey{ 150, 160, 182, 255 };

/// Loads the font in a few sizes. @param[in] data the TTF file @param[in] size its bytes
void uiInit( const unsigned char *data, int size );
void uiShutdown();

/**
 * @brief Fits the units to the window; once per frame, before anything of the menus and the display.
 * @param[in] left,right pixels at the sides that a phone's camera takes: everything is drawn between them
 */
void uiFrame( float left = 0.0f, float right = 0.0f );

/// From here on x counts from the left edge that is free. End it with uiEnd().
void uiBegin();
void uiEnd();

/// Covers the whole screen, also beside the cut-out. @param[in] color its colour
void veil( Color color );

/// @return pixels left of x = 0
float uiLeft();
/// @return the width of the screen in units (its height is 720)
float uiWidth();
/// @return pixels per unit
float uiScale();
/// @return the mouse in units
Vector2 uiMouse();

/// @return the text's width in units
float textWidth( const std::string &text, float size );

/**
 * @brief Writes a text, by default with a dark outline like the figures on the gates.
 * @param[in] text UTF-8
 * @param[in] x,y the upper left corner, its middle or its right end (align)
 * @param[in] size height of the letters' line
 * @param[in] color the letters
 * @param[in] align what x means
 * @param[in] outline 0 none .. 1 full
 */
void write( const std::string &text, float x, float y, float size, Color color, AlignE align = AlignE::LEFT, float outline = 1.0f );

/// Writes a text of several lines, broken at width. @return its height
float writeWrapped( const std::string &text, float x, float y, float size, float width, Color color, float outline = 0.0f );

void panel( float x, float y, float w, float h, Color fill, float radius = 14.0f, Color edge = BLANK, float line = 2.0f );

/// A five-pointed star. @param[in] full a golden one, else an empty place for one
void star( float x, float y, float radius, bool full );

/// 12345 -> 12.345 (German) or 12,345.
std::string grouped( long long n );

} // namespace adinfantry
