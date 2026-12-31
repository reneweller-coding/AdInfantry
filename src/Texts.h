/**
 * @file Texts.h
 * @brief What cards, tasks and the daily run's special rules are called, and the cards' pictures.
 * @author Rene Weller
 */
#pragma once

#include "March.h"
#include "Settings.h"

#include <raylib.h>

#include <string>

namespace adinfantry
{

const char *gradeName( int grade );
Color       gradeColor( int grade );
const char *themeName( ThemeE theme );
Color       themeColor( ThemeE theme );
const char *giantName( GiantE giant );
/// @return one sentence on how a giant fights
const char *giantText( GiantE giant );

/// A way of the march: its name, what it brings and what it costs.
const char *routeName( RouteE route );
std::string routeGain( const MarchS &march, RouteE route );
const char *routeCost( RouteE route );
/// @return the card whose picture a way shows
CardE       routeCard( RouteE route );

const char *cardName( CardE card );
const char *cardText( CardE card );
Color       cardColor( CardE card );

/// Draws a card's picture. @param[in] x,y its middle in units @param[in] r half its size
void cardIcon( CardE card, float x, float y, float r );

/// @return the special rules' names, "Riesenalarm und Pulverzug". @param[in] mods see ModE
std::string modNames( unsigned mods );
/// @return what a special rule does. @param[in] mod its number 0 .. Mods - 1
const char *modText( int mod );
const char *modName( int mod );

/// @return the second star's task in words. @param[in] level a graded one
std::string lossText( const LevelS &level );
/// @return the third star's task in words. @param[in] level a graded one
std::string taskText( const LevelS &level );
/// @return a number of the third star's task as the display shows it: 1:05, 12 s, 1.200
std::string taskValue( const LevelS &level, int value );
/// @return the task asks for no more than its number
bool taskIsLimit( TaskE task );

/// @return a daily run as a text to pass on, two lines. @param[in] day the date @param[in] run its result @param[in] players 1 or 2
std::string dailyText( int day, const RunS &run, int players );

/// @return 65 -> 1:05
std::string clockText( int seconds );
/// @return 20261230 -> 30.12.2026 or 30 Dec 2026
std::string dayText( int day );
/// @return today's date as a number, 20261230
int today();

} // namespace adinfantry
