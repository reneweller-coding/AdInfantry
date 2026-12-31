/**
 * @file Platform.h
 * @brief What differs between a computer and a phone: folders, density, the safe area, the clipboard, full screen.
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace adinfantry
{

/// Pixels at each edge of the screen the system may cover (a camera's cut-out, the gesture bar).
struct SafeAreaS
{
    float m_left = 0.0f, m_top = 0.0f, m_right = 0.0f, m_bottom = 0.0f;
};

/// @return the program runs on Android
bool onAndroid();

/// @return the app's private folder on Android, else empty
std::string appFolder();

/// @return pixels per inch; on a desktop a phone's density for a window of this size (--touch)
float screenDpi();

/// @return the safe area, asked about once a second; all zero on a desktop
SafeAreaS safeArea();

/// Puts a text on the system's clipboard. @param[in] text UTF-8
void copyText( const std::string &text );

/// Shakes the phone. @param[in] strength 0..1 @param[in] seconds how long
void vibrate( float strength, float seconds );

/// The back key on the title page: Android puts the game away. @return false on a desktop
bool toBackground();

/// @return the options a test gives an Android build, where there is no command line ("adb shell setprop debug.adinfantry ..."); else empty
std::string testOptions();

/// @param[in] locale a name such as "de_DE.UTF-8", "de-AT" or "en" @return it stands for German
bool germanLocale( const std::string &locale );

/// @return the system speaks German: the language of the first start, before anybody has chosen one
bool systemSpeaksGerman();

/// @return a data file is there, also inside an Android package
bool dataExists( const std::string &file );

} // namespace adinfantry
