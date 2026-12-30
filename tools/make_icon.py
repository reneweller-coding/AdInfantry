"""Draws Headcount's icon: one blue helmet in front of a sea of red ones, in a rounded badge.

Writes res/headcount.ico (16 to 256 px, res/headcount.rc puts it on the exe), res/headcount.png (1024 px) and
assets/icon/icon128.png (built into the program: the window's icon on every platform), and android/res: the plain icon
and the adaptive one, whose two layers of 108 dp the phone cuts to its own shape (the middle 66 dp always stay).

    python tools/make_icon.py

@author Rene Weller
"""
import math
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = os.path.dirname( os.path.dirname( os.path.abspath( __file__ ) ) )
S = 2048
INK = ( 14, 16, 26 )


def gradient( top, bottom ):
    g = Image.new( "RGB", ( 1, S ) )
    for y in range( S ):
        t = y / ( S - 1 )
        g.putpixel( ( 0, y ), tuple( int( a + ( b - a ) * t ) for a, b in zip( top, bottom ) ) )
    return g.resize( ( S, S ) ).convert( "RGBA" )


def shade( color, k ):
    return tuple( max( 0, min( 255, int( c * k ) ) ) for c in color )


def ball( img, box, color, line ):
    """An ellipse lit from the upper left, with the comic outline."""
    x0, y0, x1, y1 = [int( v ) for v in box]
    d = ImageDraw.Draw( img )
    d.ellipse( ( x0 - line, y0 - line, x1 + line, y1 + line ), fill = INK )
    w, h = x1 - x0, y1 - y0
    for i in range( 40 ):
        t = i / 39
        k = 0.62 + 0.55 * t
        r = 1.0 - 0.86 * t
        cx, cy = x0 + w * ( 0.5 - 0.13 * t ), y0 + h * ( 0.5 - 0.2 * t )
        d.ellipse( ( cx - 0.5 * w * r, cy - 0.5 * h * r, cx + 0.5 * w * r, cy + 0.5 * h * r ), fill = shade( color, k ) )


def head( img, x, y, r, helmet, skin, line, angry, simple ):
    """A face under a helmet; ( x, y ) is the middle of the face, r its radius."""
    d = ImageDraw.Draw( img )
    ball( img, ( x - 0.86 * r, y - 0.8 * r, x + 0.86 * r, y + 0.95 * r ), skin, line )
    if angry and not simple:
        d.ellipse( ( x - 0.62 * r, y + 0.22 * r, x + 0.62 * r, y + 1.0 * r ), fill = ( 92, 44, 24 ) )
    for s in ( -1, 1 ):
        e = 0.17 * r if not simple else 0.2 * r
        ex, ey = x + s * 0.34 * r, y + 0.2 * r
        if angry: d.ellipse( ( ex - 1.5 * e, ey - 1.5 * e, ex + 1.5 * e, ey + 1.5 * e ), fill = ( 250, 246, 236 ) )
        d.ellipse( ( ex - e, ey - 1.15 * e, ex + e, ey + 1.15 * e ), fill = INK )
        if angry: d.line( ( ex - s * 0.24 * r, ey - 0.06 * r, ex + s * 0.3 * r, ey - 0.34 * r ), fill = INK, width = int( 0.13 * r ) )
    # The helmet: the upper half of a ball and a brim.
    layer = Image.new( "RGBA", img.size )
    ball( layer, ( x - 1.08 * r, y - 1.42 * r, x + 1.08 * r, y + 0.74 * r ), helmet, line )
    mask = Image.new( "L", img.size, 0 )
    ImageDraw.Draw( mask ).rectangle( ( 0, 0, img.size[0], int( y - 0.2 * r ) ), fill = 255 )
    layer.putalpha( ImageChops.multiply( layer.getchannel( "A" ), mask ) )
    img.alpha_composite( layer )
    d = ImageDraw.Draw( img )
    d.rounded_rectangle( ( x - 1.2 * r - line, y - 0.36 * r - line, x + 1.2 * r + line, y - 0.1 * r + line ), int( 0.14 * r ) + line, fill = INK )
    d.rounded_rectangle( ( x - 1.2 * r, y - 0.36 * r, x + 1.2 * r, y - 0.1 * r ), int( 0.14 * r ), fill = shade( helmet, 0.92 ) )
    d.ellipse( ( x - 0.62 * r, y - 1.2 * r, x - 0.18 * r, y - 0.86 * r ), fill = shade( helmet, 1.75 ) )


def draw( simple, layer = None ):
    """The badge; or for Android only the "back" (the reds) or the "front" (the blue one), square and without the edge."""
    img = gradient( ( 250, 196, 120 ), ( 150, 62, 44 ) )
    line = 34 if simple else 20
    red, blue, skin = ( 226, 44, 32 ), ( 34, 112, 246 ), ( 246, 190, 146 )
    rows = [( 0.36, 0.30, 3 )] if simple else [( 0.2, 0.125, 7 ), ( 0.33, 0.15, 6 ), ( 0.48, 0.18, 5 )]
    for y, r, n in rows:
        for i in range( n ):
            x = 0.5 + ( i - 0.5 * ( n - 1 ) ) * r * 1.95
            head( img, x * S, y * S, r * 0.8 * S, red, skin, line, True, simple )
        haze = Image.new( "RGBA", img.size, ( 250, 190, 120, 0 if simple else 34 ) )
        img.alpha_composite( haze )
    if layer == "back": return img
    if layer == "front": img = Image.new( "RGBA", ( S, S ), ( 0, 0, 0, 0 ) )
    # He who stands against them.
    d = ImageDraw.Draw( img )
    d.rounded_rectangle( ( 0.24 * S - line, 0.86 * S - line, 0.76 * S + line, 1.2 * S ), int( 0.16 * S ), fill = INK )
    d.rounded_rectangle( ( 0.24 * S, 0.86 * S, 0.76 * S, 1.2 * S ), int( 0.15 * S ), fill = shade( blue, 0.8 ) )
    head( img, 0.5 * S, 0.74 * S, 0.27 * S if not simple else 0.31 * S, blue, skin, int( 1.4 * line ), False, simple )
    if layer == "front": return img
    # The badge.
    mask = Image.new( "L", ( S, S ), 0 )
    ImageDraw.Draw( mask ).rounded_rectangle( ( 24, 24, S - 24, S - 24 ), 400, fill = 255 )
    edge = Image.new( "RGBA", ( S, S ), ( 0, 0, 0, 0 ) )
    ImageDraw.Draw( edge ).rounded_rectangle( ( 24, 24, S - 24, S - 24 ), 400, outline = INK, width = 60 if simple else 40 )
    img.alpha_composite( edge )
    img.putalpha( mask )
    return img


full, small = draw( False ), draw( True )
os.makedirs( os.path.join( ROOT, "res" ), exist_ok = True )
os.makedirs( os.path.join( ROOT, "assets", "icon" ), exist_ok = True )
full.resize( ( 1024, 1024 ), Image.LANCZOS ).save( os.path.join( ROOT, "res", "headcount.png" ) )
full.resize( ( 128, 128 ), Image.LANCZOS ).save( os.path.join( ROOT, "assets", "icon", "icon128.png" ) )
sizes = [256, 128, 64, 48, 32, 24, 16]
pics = [( small if s <= 32 else full ).resize( ( s, s ), Image.LANCZOS ) for s in sizes]
pics[0].save( os.path.join( ROOT, "res", "headcount.ico" ), sizes = [( s, s ) for s in sizes], append_images = pics[1:] )

# Android. The layers are larger than what shows: the drawing shrinks to two thirds and the sky goes on around it.
back, front = draw( False, "back" ), draw( False, "front" )
k = int( S * 0.64 )
o = ( S - k ) // 2
sky = back.resize( ( S, S ), Image.LANCZOS )
hero = Image.new( "RGBA", ( S, S ), ( 0, 0, 0, 0 ) )
hero.paste( front.resize( ( k, k ), Image.LANCZOS ), ( o, o + int( 0.03 * S ) ) )
# His shoulders reach the lower edge.
d = ImageDraw.Draw( hero )
low = o + int( 0.03 * S ) + k - 2
d.rectangle( ( o + int( 0.24 * k ) - 15, low, o + int( 0.76 * k ) + 15, S ), fill = INK )
d.rectangle( ( o + int( 0.24 * k ), low, o + int( 0.76 * k ), S ), fill = shade( ( 34, 112, 246 ), 0.8 ) )
RES = os.path.join( ROOT, "android", "res" )
for name, dp in ( ( "mdpi", 1 ), ( "hdpi", 1.5 ), ( "xhdpi", 2 ), ( "xxhdpi", 3 ), ( "xxxhdpi", 4 ) ):
    folder = os.path.join( RES, "mipmap-" + name )
    os.makedirs( folder, exist_ok = True )
    full.resize( ( int( 48 * dp ), ) * 2, Image.LANCZOS ).save( os.path.join( folder, "ic_launcher.png" ) )
    sky.convert( "RGB" ).resize( ( int( 108 * dp ), ) * 2, Image.LANCZOS ).save( os.path.join( folder, "ic_launcher_background.png" ) )
    hero.resize( ( int( 108 * dp ), ) * 2, Image.LANCZOS ).save( os.path.join( folder, "ic_launcher_foreground.png" ) )
os.makedirs( os.path.join( RES, "mipmap-anydpi-v26" ), exist_ok = True )
with open( os.path.join( RES, "mipmap-anydpi-v26", "ic_launcher.xml" ), "w", encoding = "utf-8", newline = "\n" ) as x:
    x.write( '''<?xml version="1.0" encoding="utf-8"?>
<!-- The adaptive icon; tools/make_icon.py draws both layers. -->
<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">
    <background android:drawable="@mipmap/ic_launcher_background" />
    <foreground android:drawable="@mipmap/ic_launcher_foreground" />
</adaptive-icon>
''' )
