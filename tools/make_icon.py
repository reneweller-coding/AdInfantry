"""Makes Ad Infantry's icon from its painting (art/icon.jpg, tools/make_art.py): the blue one before the reds, with the yellow AD label.

Writes res/adinfantry.ico (16 to 256 px, res/adinfantry.rc puts it on the exe), res/adinfantry.png (1024 px) and
assets/icon/icon128.png (built into the program: the window's icon on every platform), and android/res: the plain icon
and the adaptive one, whose two layers of 108 dp the phone cuts to its own shape (the middle 66 dp always stay).

    python tools/make_icon.py

@author Rene Weller
"""
import os

from PIL import Image, ImageDraw, ImageEnhance, ImageFilter

import art

ROOT = art.ROOT
S = 1024
FOCUS, ZOOM = ( 0.5, 0.45 ), 1.0         # which part of the painting shows
SMALL_FOCUS, SMALL_ZOOM = ( 0.5, 0.36 ), 1.3   # closer for the smallest sizes


def cut( focus, zoom ):
    im = Image.open( os.path.join( ROOT, "art", "icon.jpg" ) ).convert( "RGB" )
    w = round( min( im.size ) / zoom )
    x, y = round( ( im.width - w ) * focus[0] ), round( ( im.height - w ) * focus[1] )
    return im.crop( ( x, y, x + w, y + w ) ).resize( ( S, S ), Image.LANCZOS )


def tag( width, turn = 8 ):
    lab = art.label( 400 ).rotate( turn, Image.BICUBIC, expand = True )
    return lab.resize( ( width, round( lab.height * width / lab.width ) ), Image.LANCZOS )


def badge( picture, edge, label = True ):
    """The picture in a rounded square with a dark edge and the label at the top left."""
    k = 2
    im = picture.resize( ( S * k, S * k ), Image.LANCZOS ).convert( "RGBA" )
    m = 10 * k
    ImageDraw.Draw( im ).rounded_rectangle( ( m, m, S * k - m, S * k - m ), 200 * k, outline = art.INK + ( 255, ), width = edge * k )
    mask = Image.new( "L", im.size, 0 )
    ImageDraw.Draw( mask ).rounded_rectangle( ( m, m, S * k - m, S * k - m ), 200 * k, fill = 255 )
    im.putalpha( mask )
    im = im.resize( ( S, S ), Image.LANCZOS )
    if label:
        im.alpha_composite( tag( 400 ), ( 0, 0 ) )
    return im


full = badge( cut( FOCUS, ZOOM ), 26 )
small = badge( ImageEnhance.Contrast( cut( SMALL_FOCUS, SMALL_ZOOM ) ).enhance( 1.15 ), 40, False )
os.makedirs( os.path.join( ROOT, "res" ), exist_ok = True )
os.makedirs( os.path.join( ROOT, "assets", "icon" ), exist_ok = True )
full.save( os.path.join( ROOT, "res", "adinfantry.png" ) )
full.resize( ( 128, 128 ), Image.LANCZOS ).save( os.path.join( ROOT, "assets", "icon", "icon128.png" ) )
sizes = [256, 128, 64, 48, 32, 24, 16]
pics = [( small if s <= 32 else full ).resize( ( s, s ), Image.LANCZOS ) for s in sizes]
pics[0].save( os.path.join( ROOT, "res", "adinfantry.ico" ), sizes = [( s, s ) for s in sizes], append_images = pics[1:] )

# Android's layers are larger than what shows: the painting shrinks a little and goes on blurred around itself; the label is the front.
paint = cut( FOCUS, ZOOM )
k = round( S * 0.8 )
back = paint.filter( ImageFilter.GaussianBlur( 40 ) )
inner = Image.new( "L", ( k, k ), 0 )
ImageDraw.Draw( inner ).rounded_rectangle( ( 24, 24, k - 24, k - 24 ), 60, fill = 255 )
back.paste( paint.resize( ( k, k ), Image.LANCZOS ), ( ( S - k ) // 2, ( S - k ) // 2 ), inner.filter( ImageFilter.GaussianBlur( 12 ) ) )
front = Image.new( "RGBA", ( S, S ), ( 0, 0, 0, 0 ) )
front.alpha_composite( tag( 270 ), ( 236, 236 ) )
RES = os.path.join( ROOT, "android", "res" )
for name, dp in ( ( "mdpi", 1 ), ( "hdpi", 1.5 ), ( "xhdpi", 2 ), ( "xxhdpi", 3 ), ( "xxxhdpi", 4 ) ):
    folder = os.path.join( RES, "mipmap-" + name )
    os.makedirs( folder, exist_ok = True )
    full.resize( ( int( 48 * dp ), ) * 2, Image.LANCZOS ).save( os.path.join( folder, "ic_launcher.png" ) )
    back.resize( ( int( 108 * dp ), ) * 2, Image.LANCZOS ).save( os.path.join( folder, "ic_launcher_background.png" ) )
    front.resize( ( int( 108 * dp ), ) * 2, Image.LANCZOS ).save( os.path.join( folder, "ic_launcher_foreground.png" ) )

# A look at everything: work/icon_check.jpg
sheet = Image.new( "RGB", ( 1500, 560 ), ( 70, 80, 96 ) )
sheet.paste( full.resize( ( 512, 512 ) ), ( 20, 24 ), full.resize( ( 512, 512 ) ) )
x = 560
for s, p in zip( sizes[1:], pics[1:] ):
    sheet.paste( p, ( x, 24 ), p )
    big = p.resize( ( 128, 128 ), Image.NEAREST )
    sheet.paste( big, ( x, 180 ), big )
    x += 140
round_icon = back.convert( "RGBA" )
round_icon.alpha_composite( front )
q = round( S / 6 )
round_icon = round_icon.crop( ( q, q, S - q, S - q ) ).resize( ( 220, 220 ), Image.LANCZOS )
hole = Image.new( "L", ( 220, 220 ), 0 )
ImageDraw.Draw( hole ).ellipse( ( 0, 0, 219, 219 ), fill = 255 )
sheet.paste( round_icon, ( 560, 330 ), hole )
os.makedirs( os.path.join( ROOT, "work" ), exist_ok = True )
sheet.save( os.path.join( ROOT, "work", "icon_check.jpg" ), quality = 90 )
