/**
 * @file Platform.cpp
 * @brief Computer and phone; see Platform.h. The Android half asks the system through JNI and MainActivity.java.
 * @author Rene Weller
 */
#include "Platform.h"

#include <raylib.h>

#include <algorithm>
#include <cstdlib>

#if defined( _WIN32 )
/// Windows' own; its header does not go together with raylib's.
extern "C" __declspec( dllimport ) unsigned short __stdcall GetUserDefaultUILanguage( void );
#endif

#if defined( __ANDROID__ )
#include <android/asset_manager.h>
#include <android/configuration.h>
#include <android/log.h>
#include <android_native_app_glue.h>
#include <jni.h>
#include <sys/system_properties.h>

/// raylib's Android backend keeps the app; this is its accessor (not in raylib.h).
extern "C" struct android_app *GetAndroidApp( void );
#endif

namespace adinfantry
{

bool germanLocale( const std::string &locale )
{
    if ( locale.size() < 2 || ( locale[0] | 32 ) != 'd' || ( locale[1] | 32 ) != 'e' ) return false;
    return locale.size() == 2 || locale[2] == '_' || locale[2] == '-' || locale[2] == '.' || locale[2] == '@';
}

#if defined( __ANDROID__ )

namespace
{

/// The calling thread's way into Java, attached to the machine as long as this lives.
struct JniS
{
    JavaVM *m_vm = nullptr;
    JNIEnv *m_env = nullptr;
    bool    m_attached = false;

    JniS()
    {
        android_app *app = GetAndroidApp();
        if ( !app || !app->activity ) return;
        m_vm = app->activity->vm;
        if ( m_vm->GetEnv( reinterpret_cast<void **>( &m_env ), JNI_VERSION_1_6 ) != JNI_EDETACHED ) return;
        m_attached = m_vm->AttachCurrentThread( &m_env, nullptr ) == JNI_OK;
        if ( !m_attached ) m_env = nullptr;
        else m_env->PushLocalFrame( 32 );
    }
    ~JniS()
    {
        if ( !m_attached ) return;
        m_env->PopLocalFrame( nullptr );
        m_vm->DetachCurrentThread();
    }
    JniS( const JniS & ) = delete;
    JniS &operator=( const JniS & ) = delete;

    /// A method of MainActivity. @return nullptr when it is missing
    jmethodID method( const char *name, const char *signature )
    {
        if ( !m_env ) return nullptr;
        jclass    c = m_env->GetObjectClass( GetAndroidApp()->activity->clazz );
        jmethodID m = m_env->GetMethodID( c, name, signature );
        done( name );
        return m;
    }

    /// Clears what Java threw, so that the next call may be made.
    void done( const char *what )
    {
        if ( !m_env->ExceptionCheck() ) return;
        m_env->ExceptionClear();
        __android_log_print( ANDROID_LOG_WARN, "AdInfantry", "%s threw", what );
    }
};

} // namespace

bool onAndroid()
{
    return true;
}

std::string appFolder()
{
    android_app *app = GetAndroidApp();
    return app && app->activity && app->activity->internalDataPath ? app->activity->internalDataPath : "";
}

float screenDpi()
{
    android_app *app = GetAndroidApp();
    const int    d = app && app->config ? AConfiguration_getDensity( app->config ) : 0;
    return d > 0 && d < 0xfffe ? float( d ) : 320.0f;
}

SafeAreaS safeArea()
{
    static SafeAreaS area;
    static double    asked = -10.0;
    if ( GetTime() - asked < 1.0 ) return area;
    asked = GetTime();
    JniS      java;
    jmethodID m = java.method( "safeInsets", "()[I" );
    if ( !m ) return area;
    jintArray a = static_cast<jintArray>( java.m_env->CallObjectMethod( GetAndroidApp()->activity->clazz, m ) );
    java.done( "safeInsets" );
    if ( !a || java.m_env->GetArrayLength( a ) < 4 ) return area;
    jint v[4] = {};
    java.m_env->GetIntArrayRegion( a, 0, 4, v );
    area = { float( v[0] ), float( v[1] ), float( v[2] ), float( v[3] ) };
    return area;
}

void copyText( const std::string &text )
{
    JniS      java;
    jmethodID m = java.method( "copyText", "(Ljava/lang/String;)V" );
    if ( !m ) return;
    java.m_env->CallVoidMethod( GetAndroidApp()->activity->clazz, m, java.m_env->NewStringUTF( text.c_str() ) );
    java.done( "copyText" );
}

void vibrate( float strength, float seconds )
{
    JniS      java;
    jmethodID m = java.method( "shake", "(II)V" );
    if ( !m ) return;
    java.m_env->CallVoidMethod( GetAndroidApp()->activity->clazz, m, jint( 1000.0f * seconds ), jint( std::clamp( strength, 0.0f, 1.0f ) * 254.0f ) + 1 );
    java.done( "shake" );
}

bool toBackground()
{
    JniS      java;
    jmethodID m = java.method( "toBackground", "()V" );
    if ( !m ) return false;
    java.m_env->CallVoidMethod( GetAndroidApp()->activity->clazz, m );
    java.done( "toBackground" );
    return true;
}

bool dataExists( const std::string &file )
{
    // raylib's file functions read the package's assets, but FileExists() only looks at the file system.
    android_app *app = GetAndroidApp();
    AAsset      *a = app && app->activity ? AAssetManager_open( app->activity->assetManager, file.c_str(), AASSET_MODE_UNKNOWN ) : nullptr;
    if ( a ) AAsset_close( a );
    return a != nullptr;
}

bool systemSpeaksGerman()
{
    android_app *app = GetAndroidApp();
    if ( !app || !app->config ) return false;
    char language[3] = {};   // two letters, no end
    AConfiguration_getLanguage( app->config, language );
    return germanLocale( language );
}

std::string testOptions()
{
    char value[PROP_VALUE_MAX] = {};
    __system_property_get( "debug.adinfantry", value );
    return value;
}

#else

bool onAndroid()
{
    return false;
}

std::string appFolder()
{
    return {};
}

float screenDpi()
{
    // The window's short side stands for a phone's 68 mm.
    return float( std::max( 1, std::min( GetScreenWidth(), GetScreenHeight() ) ) ) / 68.0f * 25.4f;
}

SafeAreaS safeArea()
{
    return {};
}

void copyText( const std::string &text )
{
    SetClipboardText( text.c_str() );
}

void vibrate( float, float )
{
}

bool toBackground()
{
    return false;
}

bool dataExists( const std::string &file )
{
    return FileExists( file.c_str() );
}

bool systemSpeaksGerman()
{
#if defined( _WIN32 )
    return ( GetUserDefaultUILanguage() & 0x3ff ) == 0x07;   // LANG_GERMAN, of whatever country
#else
    for ( const char *name : { "LC_ALL", "LC_MESSAGES", "LANG" } )
    {
        const char *value = std::getenv( name );
        if ( value && *value ) return germanLocale( value );
    }
    return false;
#endif
}

std::string testOptions()
{
    return {};
}

#endif

} // namespace adinfantry
