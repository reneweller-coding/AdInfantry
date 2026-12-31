/**
 * @file Shaders.h
 * @brief The GLSL 3.30 programs: figures by the thousand, the canyon, sprites and the sky.
 * @author Rene Weller
 */
#pragma once

namespace adinfantry
{

/// Light, shadow and haze, shared by everything that is lit. No branches on uniforms that change every frame.
inline const char *const LightGlsl = R"(
uniform vec3 uSun;
uniform vec3 uSunCol;
uniform vec3 uSky;
uniform vec3 uBounce;
uniform vec3 uFogCol;
uniform vec3 uFogSun;
uniform vec2 uFog;
uniform vec3 uEye;
uniform mat4 uShadowMat;
uniform vec4 uShadowInfo;          // x: strength, y: texel, z: height of the walls, w: x of their upper edge
uniform sampler2DShadow uShadow;
uniform vec4 uFlash;               // a blast: where, how bright
uniform vec3 uFlashCol;

float wallShade( vec3 p )
{
    // The canyon's rim throws an endless shadow; its battlements are cut out of it.
    float k = uSun.x / uSun.y;
    float x = p.x + k * ( uShadowInfo.z - p.y );
    float z = p.z + uSun.z / uSun.y * ( uShadowInfo.z - p.y );
    float merlon = smoothstep( 0.42, 0.5, abs( fract( z / 4.0 ) - 0.5 ) * 1.0 + 0.2 ) * 0.62;
    return smoothstep( -0.35, 0.35, uShadowInfo.w - merlon - x );
}

float sunlight( vec3 p, vec3 n )
{
    vec4 s = uShadowMat * vec4( p + n * 0.05, 1.0 );
    vec3 c = s.xyz * 0.5 + 0.5;
    float t = uShadowInfo.y;
    float lit = 0.25 * ( texture( uShadow, c + vec3( -0.6 * t, -0.6 * t, 0.0 ) ) + texture( uShadow, c + vec3( 0.7 * t, -0.5 * t, 0.0 ) )
                       + texture( uShadow, c + vec3( -0.5 * t, 0.7 * t, 0.0 ) ) + texture( uShadow, c + vec3( 0.6 * t, 0.6 * t, 0.0 ) ) );
    vec2 edge = smoothstep( vec2( 0.5 ), vec2( 0.44 ), abs( c.xy - 0.5 ) );
    return mix( 1.0, lit, edge.x * edge.y * uShadowInfo.x ) * wallShade( p );
}

vec3 haze( vec3 col, vec3 p )
{
    vec3 d = p - uEye;
    float l = length( d );
    float f = 1.0 - exp( -max( 0.0, l - uFog.x ) * uFog.y );
    float toSun = pow( max( 0.0, dot( d / l, uSun ) ), 4.0 );
    return mix( col, mix( uFogCol, uFogSun, toSun ), f );
}

vec3 develop( vec3 c )
{
    // A soft shoulder that keeps the toy colours, then to the screen's curve.
    c = c * ( 1.0 + c * 0.12 ) / ( 1.0 + c * 0.62 ) * 1.3;
    return pow( clamp( c, 0.0, 1.0 ), vec3( 1.0 / 2.2 ) );
}

vec3 flashLight( vec3 p, vec3 n )
{
    vec3 d = uFlash.xyz - p;
    float r2 = dot( d, d );
    return uFlashCol * uFlash.w * max( 0.0, 0.35 + 0.65 * dot( n, d / sqrt( r2 + 0.01 ) ) ) / ( 1.0 + 0.22 * r2 );
}
)";

inline const char *const FigureVs = R"(#version 330
layout( location = 0 ) in vec3 aPos;
layout( location = 1 ) in vec3 aNormal;
layout( location = 2 ) in vec4 aColor;
layout( location = 3 ) in vec3 aPart;
layout( location = 4 ) in vec4 iPos;      // where, scale
layout( location = 5 ) in vec4 iAnim;     // heading, phase of the steps, how much it walks, arms raised
layout( location = 6 ) in vec4 iTint;     // colour, flash
layout( location = 7 ) in vec4 iMore;     // recoil, stretch, fall, lean
uniform mat4 uView;
uniform float uTime;
out vec3 vPos;
out vec3 vNormal;
out vec4 vColor;
out vec4 vTint;
out float vHeight;

void turnX( inout vec3 p, inout vec3 n, float a, float y, float z )
{
    float c = cos( a ), s = sin( a );
    vec2 q = p.yz - vec2( y, z );
    p.yz = vec2( c * q.x - s * q.y, s * q.x + c * q.y ) + vec2( y, z );
    n.yz = vec2( c * n.y - s * n.z, s * n.y + c * n.z );
}

void main()
{
    vec3 p = aPos, n = aNormal;
    float part = aPart.x;
    float still = step( 7.5, part );
    float step1 = sin( iAnim.y ), walk = iAnim.z;
    float isLegL = float( part > 0.5 && part < 1.5 ), isLegR = float( part > 1.5 && part < 2.5 );
    float isArmL = float( part > 2.5 && part < 3.5 ), isArmR = float( part > 3.5 && part < 4.5 );
    float isHead = float( part > 4.5 && part < 5.5 ), isGun = float( part > 5.5 && part < 6.5 ), isCloth = float( part > 6.5 && part < 7.5 );
    float angle = 0.75 * walk * step1 * ( isLegL - isLegR );
    angle += -0.6 * walk * step1 * isArmL + 0.32 * walk * step1 * isArmR;
    angle += ( 2.5 * isArmL + ( 1.0 + 0.7 * sin( iAnim.y * 2.3 ) ) * isArmR ) * iAnim.w;
    angle += 0.07 * walk * sin( iAnim.y * 2.0 + 0.6 ) * isHead;
    angle += 0.12 * iMore.x * isGun;
    turnX( p, n, angle, aPart.y, aPart.z );
    p.z += 0.09 * iMore.x * isGun;
    // Cloth: more sway the farther from where it hangs.
    float hang = max( 0.0, aPart.y - aPos.y );
    p.z += isCloth * hang * ( 0.1 * sin( uTime * 2.1 + aPos.y * 1.7 + iPos.x + iPos.z * 0.3 ) + 0.05 * sin( uTime * 3.7 + aPos.x * 3.0 ) );
    vHeight = mix( clamp( aPos.y, 0.0, 1.0 ), 1.0, still );
    // The body bobs with every step and leans into its way.
    float body = 1.0 - still;
    p.y += body * walk * 0.055 * abs( cos( iAnim.y ) );
    p.x += body * walk * 0.03 * step1 * p.y;
    p.y *= 1.0 + iMore.y;
    p.xz *= 1.0 - 0.45 * iMore.y;
    float lean = iMore.w * p.y * body;
    p.x += lean;
    turnX( p, n, iMore.z, 0.15 * body, 0.0 );
    float c = cos( iAnim.x ), s = sin( iAnim.x );
    p = vec3( c * p.x + s * p.z, p.y, -s * p.x + c * p.z );
    n = vec3( c * n.x + s * n.z, n.y, -s * n.x + c * n.z );
    vPos = iPos.xyz + iPos.w * p;
    vNormal = n;
    vColor = aColor;
    vTint = iTint;
    gl_Position = uView * vec4( vPos, 1.0 );
}
)";

inline const char *const FigureFs = R"(#version 330
in vec3 vPos;
in vec3 vNormal;
in vec4 vColor;
in vec4 vTint;
in float vHeight;
out vec4 oColor;
//LIGHT
void main()
{
    vec3 n = normalize( vNormal );
    vec3 base = pow( vColor.rgb, vec3( 2.2 ) );
    vec3 tint = pow( vTint.rgb, vec3( 2.2 ) );
    base *= mix( vec3( 1.0 ), tint, vColor.a );
    vec3 v = normalize( uEye - vPos );
    float ao = 0.42 + 0.58 * smoothstep( 0.0, 0.7, vHeight );
    float d = max( 0.0, dot( n, uSun ) * 0.86 + 0.14 );
    float lit = sunlight( vPos, n );
    vec3 ambient = mix( uBounce, uSky, n.y * 0.5 + 0.5 ) * ao;
    vec3 col = base * ( ambient + uSunCol * d * lit + flashLight( vPos, n ) );
    // Painted tin: a small highlight and a bright rim against the sky.
    vec3 h = normalize( uSun + v );
    float gloss = 0.35 + 0.65 * vColor.a;
    col += uSunCol * lit * gloss * 0.32 * pow( max( 0.0, dot( n, h ) ), 38.0 );
    col += uSky * gloss * 0.42 * pow( 1.0 - max( 0.0, dot( n, v ) ), 3.5 ) * max( 0.0, n.y + 0.35 ) * ao;
    col = mix( col, vec3( 2.2, 2.0, 1.7 ), vTint.a );
    oColor = vec4( develop( haze( col, vPos ) ), 1.0 );
}
)";

inline const char *const ShadowFs = R"(#version 330
void main() {}
)";

/// The canyon: position, normal, texture place in metres, material.
inline const char *const CanyonVs = R"(#version 330
layout( location = 0 ) in vec3 aPos;
layout( location = 1 ) in vec3 aNormal;
layout( location = 2 ) in vec3 aTangent;
layout( location = 3 ) in vec3 aUv;       // metres, material
uniform mat4 uView;
out vec3 vPos;
out vec3 vNormal;
out vec3 vTangent;
out vec3 vUv;
void main()
{
    vPos = aPos;
    vNormal = aNormal;
    vTangent = aTangent;
    vUv = aUv;
    gl_Position = uView * vec4( aPos, 1.0 );
}
)";

inline const char *const CanyonFs = R"(#version 330
in vec3 vPos;
in vec3 vNormal;
in vec3 vTangent;
in vec3 vUv;
out vec4 oColor;
uniform sampler2D uFloor;
uniform sampler2D uFloorN;
uniform sampler2D uWall;
uniform sampler2D uWallN;
uniform vec3 uFloorTone;
uniform vec3 uWallTone;
uniform vec3 uPaintL;
uniform vec3 uPaintR;
uniform vec4 uCover;     // snow or sand: colour, how much
uniform vec4 uGlow;      // what shines out of the joints: colour, how much
uniform float uTime;
uniform vec4 uCrowd;     // the crowd's front and how thick it stands: a dark floor beneath it
//LIGHT
void main()
{
    float mat = vUv.z;
    float wall = step( 0.5, mat ) * step( mat, 1.5 );
    float left = step( 1.5, mat ) * step( mat, 2.5 ), right = step( 2.5, mat ) * step( mat, 3.5 ), kerb = step( 3.5, mat );
    vec2 uf = vUv.xy / 7.0, uw = vUv.xy / 9.0;
    vec4 cf = texture( uFloor, uf ), nf = texture( uFloorN, uf );
    vec4 cw = texture( uWall, uw ), nw = texture( uWallN, uw );
    vec4 c = mix( cf, cw, wall ), m = mix( nf, nw, wall );
    // Broad stains break the pattern up.
    float stain = texture( uFloorN, vUv.xy / 41.0 ).a, stain2 = texture( uWallN, vUv.yx / 23.0 ).a;
    vec3 base = pow( c.rgb, vec3( 2.2 ) ) * mix( uFloorTone, uWallTone, wall );
    base *= 0.72 + 0.56 * stain;
    base = mix( base, base * vec3( 0.8, 0.86, 0.9 ), kerb );
    // The channels' floors are painted; the paint is worn off along the edges and on the high spots.
    float edge = 1.0 - abs( abs( vPos.x ) - 8.1 ) / 2.1;
    float worn = smoothstep( 0.02, 0.42, edge + 0.55 * ( stain - 0.5 ) + 0.4 * ( m.a - 0.5 ) );
    vec3 paint = uPaintL * left + uPaintR * right;
    base = mix( base, paint * ( 0.35 + 0.9 * dot( c.rgb, vec3( 0.333 ) ) ), worn * 0.86 * ( left + right ) );
    vec3 n = normalize( vNormal ), t = normalize( vTangent ), b = cross( n, t );
    vec3 tn = m.xyz * 2.0 - 1.0;
    float far = clamp( length( vPos - uEye ) / 90.0, 0.0, 1.0 );
    tn.xy *= mix( 1.0, 0.35, far );
    n = normalize( t * tn.x + b * tn.y + n * tn.z );
    // Snow or sand lies on what faces up, first in the joints and in the lee of the walls.
    float lee = smoothstep( 6.0, 10.4, abs( vPos.x ) ) * ( 1.0 - wall );
    float lie = smoothstep( 0.62, 0.78, uCover.a * ( 0.55 + 0.75 * lee ) + 0.62 * stain + 0.3 * stain2 - 0.16 * c.a - 0.5 * wall + 0.35 * wall * vNormal.y );
    lie *= step( 0.01, uCover.a );
    base = mix( base, uCover.rgb, lie );
    n = normalize( mix( n, normalize( vNormal ), 0.7 * lie ) );
    float cavity = mix( c.a, 1.0, lie );
    float foot = mix( 1.0, 0.55 + 0.45 * smoothstep( 0.0, 4.5, vPos.y ), wall );
    float corner = mix( 0.62 + 0.38 * smoothstep( 0.0, 1.6, 10.4 - abs( vPos.x ) ), 1.0, wall );
    float s = -vPos.z;
    float under = uCrowd.y * smoothstep( uCrowd.x - 1.0, uCrowd.x + 5.0, s ) * smoothstep( 6.6, 5.2, abs( vPos.x ) ) * ( 1.0 - wall );
    float ao = ( 0.58 + 0.42 * cavity ) * foot * corner * ( 1.0 - 0.62 * under );
    vec3 v = normalize( uEye - vPos );
    float lit = sunlight( vPos, normalize( vNormal ) );
    vec3 ambient = mix( uBounce, uSky, n.y * 0.5 + 0.5 ) * ao;
    vec3 col = base * ( ambient + uSunCol * max( 0.0, dot( n, uSun ) ) * lit * ( 0.7 + 0.3 * cavity ) * ( 1.0 - 0.4 * under ) + flashLight( vPos, n ) );
    vec3 h = normalize( uSun + v );
    col += uSunCol * lit * ( 0.05 + 0.1 * worn * ( left + right ) + 0.12 * lie ) * pow( max( 0.0, dot( n, h ) ), 24.0 );
    // Embers in the joints breathe.
    float breathe = 0.7 + 0.3 * sin( uTime * 1.3 + stain * 14.0 + vPos.z * 0.2 );
    float ember = ( 1.0 - c.a ) * smoothstep( 0.56, 0.78, stain * 0.75 + stain2 * 0.45 ) * breathe * ( 1.0 - 0.75 * wall );
    col += uGlow.rgb * uGlow.a * ember;
    oColor = vec4( develop( haze( col, vPos ) ), 1.0 );
}
)";

inline const char *const SkyVs = R"(#version 330
out vec2 vAt;
void main()
{
    vec2 p = vec2( float( gl_VertexID & 1 ) * 4.0 - 1.0, float( gl_VertexID >> 1 ) * 4.0 - 1.0 );
    vAt = p;
    gl_Position = vec4( p, 1.0, 1.0 );
}
)";

inline const char *const SkyFs = R"(#version 330
in vec2 vAt;
out vec4 oColor;
uniform mat4 uInverse;
uniform vec3 uTop;
//LIGHT
void main()
{
    vec4 a = uInverse * vec4( vAt, 1.0, 1.0 );
    vec3 d = normalize( a.xyz / a.w - uEye );
    float up = clamp( d.y * 2.6, 0.0, 1.0 );
    vec3 col = mix( uFogCol, uTop, pow( up, 0.7 ) );
    col = mix( col, uFogSun, 0.8 * pow( max( 0.0, dot( d, uSun ) ), 6.0 ) );
    oColor = vec4( develop( col ), 1.0 );
}
)";

/// Sprites and numbers: colour is multiplied by alpha already, so light adds up where alpha is 0.
inline const char *const SpriteVs = R"(#version 330
layout( location = 0 ) in vec3 aPos;
layout( location = 1 ) in vec2 aUv;
layout( location = 2 ) in vec4 aColor;
uniform mat4 uView;
uniform vec3 uEye;
uniform vec2 uFog;
out vec2 vUv;
out vec4 vColor;
out float vClear;
void main()
{
    vUv = aUv;
    vColor = aColor;
    vClear = exp( -max( 0.0, length( aPos - uEye ) - uFog.x ) * uFog.y );
    gl_Position = uView * vec4( aPos, 1.0 );
}
)";

inline const char *const SpriteFs = R"(#version 330
in vec2 vUv;
in vec4 vColor;
in float vClear;
out vec4 oColor;
uniform sampler2D uTex;
void main()
{
    vec4 t = texture( uTex, vUv );
    oColor = vec4( t.rgb * vColor.rgb, t.a * vColor.a ) * vClear;
}
)";

} // namespace adinfantry
