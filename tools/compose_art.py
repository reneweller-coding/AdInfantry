"""Puts the name on the paintings (tools/make_art.py compose): GitHub's social preview, itch.io's cover, banner and ground, YouTube's thumbnails.

@author Rene Weller
"""
import os

from PIL import Image, ImageDraw, ImageFilter

import art

ROOT = art.ROOT
PLATFORMS = "Windows  \u00b7  Linux  \u00b7  Steam Deck  \u00b7  Android"


def painting( name ):
    """A painting (icon, capsule, hero, wide) or a picture the game took itself (game_...): only those may say "actual gameplay"."""
    return Image.open( os.path.join( ROOT, "art", name + ".jpg" ) ).convert( "RGB" )


def out( *p ):
    q = os.path.join( ROOT, *p )
    os.makedirs( os.path.dirname( q ), exist_ok = True )
    return q


def put( im, logo, x, y ):
    im = im.convert( "RGBA" )
    im.alpha_composite( logo, ( round( x ), round( y ) ) )
    return im.convert( "RGB" )


def ribbon( im, text, colour, xy, size, turn = -6 ):
    """A word on a slanted label."""
    f = art.font( size )
    w, h = round( f.getlength( text ) + size * 0.9 ), round( size * 1.36 )
    r = Image.new( "RGBA", ( w * 2, h * 2 ) )
    d = ImageDraw.Draw( r )
    d.rounded_rectangle( ( 0, 0, 2 * w - 1, 2 * h - 1 ), round( h * 0.4 ), fill = art.INK )
    e = round( h * 0.13 )
    d.rounded_rectangle( ( e, e, 2 * w - 1 - e, 2 * h - 1 - e ), round( h * 0.3 ), fill = colour )
    d.text( ( w, h ), text, font = art.font( size * 2 ), fill = art.PAPER if colour != art.YELLOW else art.INK, anchor = "mm" )
    r = r.rotate( -turn, Image.BICUBIC, expand = True ).resize( ( round( w * 1.03 ), round( h * 1.03 + w * 0.1 ) ), Image.LANCZOS )
    return put( im, r, xy[0], xy[1] )


def compose():
    # GitHub: 1280 x 640, under 1 MB.
    im = art.shade( art.fill( painting( "wide" ), 1280, 640, ( 0.5, 0.6 ) ), left = 0.55, top = 0.35, reach = 0.75 )
    im = put( im, art.logo( 760 ), 48, 44 )
    d = ImageDraw.Draw( im )
    art.say( d, ( 56, 196 ), "You've seen the ad. This is the game.", 40 )
    art.say( d, ( 56, 254 ), "Free and open source. No ads, no purchases, no castle.", 27, ( 255, 222, 120 ) )
    art.say( d, ( 56, 578 ), PLATFORMS, 28 )
    im.save( out( "docs", "social-preview.jpg" ), quality = 90 )

    # itch.io: the cover is shown small, so only the name and the picture.
    im = art.shade( art.fill( painting( "wide" ), 1260, 1000, ( 0.62, 0.5 ) ), top = 0.5, reach = 0.45 )
    im = put( im, art.logo( 1130 ), 65, 60 )
    im = ribbon( im, "ACTUAL GAMEPLAY", art.RED, ( 330, 270 ), 58, 4 )
    im.resize( ( 630, 500 ), Image.LANCZOS ).save( out( "art", "itch", "cover.png" ) )
    im = art.shade( art.fill( painting( "hero" ), 1920, 560, ( 0.5, 0.45 ) ), over = 0.12, top = 0.3 )
    im = put( im, art.logo( 1100 ), 410, 120 )
    d = ImageDraw.Draw( im )
    art.say( d, ( 960, 372 ), "You've seen the ad. This is the game.", 54, anchor = "ma" )
    im.save( out( "art", "itch", "banner.jpg" ), quality = 90 )
    ground = art.fill( painting( "hero" ), 1920, 1080, ( 0.4, 0.5 ) ).filter( ImageFilter.GaussianBlur( 14 ) )
    art.shade( ground, over = 0.62 ).save( out( "art", "itch", "background.jpg" ), quality = 85 )

    # YouTube: 1280 x 720.
    for name, text, picture, focus in ( ( "trailer", "ACTUAL GAMEPLAY!", "wide", ( 0.5, 0.5 ) ), ( "gameplay", "7 MINUTES", "hero", ( 0.72, 0.5 ) ) ):
        im = art.shade( art.fill( painting( picture ), 1280, 720, focus ), top = 0.4, reach = 0.5 )
        im = put( im, art.logo( 980 ), 48, 40 )
        im = ribbon( im, text, art.RED if name == "trailer" else art.BLUE, ( 60, 560 ), 76, -4 )
        im.save( out( "art", "youtube", name + ".jpg" ), quality = 92 )
    for f in ( ( "docs", "social-preview.jpg" ), ( "art", "itch", "cover.png" ), ( "art", "itch", "banner.jpg" ), ( "art", "youtube", "trailer.jpg" ), ( "art", "youtube", "gameplay.jpg" ) ):
        p = os.path.join( ROOT, *f )
        print( "/".join( f ), Image.open( p ).size, os.path.getsize( p ) // 1024, "kB" )
