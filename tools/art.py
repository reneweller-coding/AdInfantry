"""Ad Infantry's name as a picture, and the little helpers all its pictures share (icon, cover, social preview, thumbnails).

AD stands on a yellow label like the ones on advertisements, INFANTRY in the squad's blue; the typeface is Barlow, the game's own.

    python tools/art.py          writes docs/logo.png

@author Rene Weller
"""
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname( os.path.dirname( os.path.abspath( __file__ ) ) )
INK, PAPER, YELLOW, BLUE, RED = ( 14, 18, 32 ), ( 250, 247, 238 ), ( 255, 200, 40 ), ( 40, 124, 255 ), ( 232, 52, 40 )


def font( size ):
    return ImageFont.truetype( os.path.join( ROOT, "assets", "fonts", "Barlow-SemiBold.ttf" ), round( size ) )


def fade( size, top, bottom ):
    g = Image.new( "RGB", ( 1, size[1] ) )
    for y in range( size[1] ): g.putpixel( ( 0, y ), tuple( round( a + ( b - a ) * y / max( 1, size[1] - 1 ) ) for a, b in zip( top, bottom ) ) )
    return g.resize( size ).convert( "RGBA" )


def word( text, size, top, bottom, stroke, bold = 0, spacing = 0.0 ):
    """A word with a thick dark outline and a soft light from above, cut to its box."""
    f, pad = font( size ), stroke + bold + 6
    w = round( sum( f.getlength( c ) + spacing for c in text ) ) + 2 * pad
    m, x = Image.new( "L", ( w, round( size * 1.3 ) + 2 * pad ) ), float( pad )
    for c in text:
        ImageDraw.Draw( m ).text( ( x, pad ), c, font = f, fill = 255, stroke_width = bold )
        x += f.getlength( c ) + spacing
    out = Image.new( "RGBA", m.size )
    edge = m.filter( ImageFilter.MaxFilter( 2 * stroke + 1 ) ).filter( ImageFilter.GaussianBlur( 1.2 ) )
    out.paste( Image.new( "RGBA", m.size, INK + ( 255, ) ), ( 0, 0 ), edge )
    out.paste( fade( m.size, top, bottom ), ( 0, 0 ), m )
    return out.crop( out.getbbox() )


def label( height ):
    """The yellow label with AD on it."""
    k = 4 if height < 200 else 2
    h = height * k
    text = font( h * 0.86 )
    box = text.getbbox( "AD", stroke_width = round( h * 0.012 ) )
    w = box[2] - box[0] + round( h * 0.34 )
    im = Image.new( "RGBA", ( w, h ) )
    d = ImageDraw.Draw( im )
    line = round( h * 0.075 )
    d.rounded_rectangle( ( 0, 0, w - 1, h - 1 ), round( h * 0.2 ), fill = INK )
    face = fade( ( w - 2 * line, h - 2 * line ), ( 255, 222, 84 ), ( 250, 176, 16 ) )
    mask = Image.new( "L", face.size )
    ImageDraw.Draw( mask ).rounded_rectangle( ( 0, 0, face.width - 1, face.height - 1 ), round( h * 0.135 ), fill = 255 )
    im.paste( face, ( line, line ), mask )
    d.text( ( w / 2 - ( box[0] + box[2] ) / 2, h / 2 - ( box[1] + box[3] ) / 2 ), "AD", font = text, fill = INK, stroke_width = round( h * 0.012 ) )
    return im.resize( ( w // k, height ), Image.LANCZOS )


def logo( width, shadow = True ):
    """The name in one line on transparency."""
    big = word( "INFANTRY", 300, ( 120, 190, 255 ), ( 20, 92, 236 ), 20, 5, 4 )
    tag = label( round( big.height * 1.02 ) ).rotate( 5, Image.BICUBIC, expand = True )
    gap = 14
    im = Image.new( "RGBA", ( tag.width + gap + big.width + 30, max( tag.height, big.height ) + 36 ) )
    im.alpha_composite( tag, ( 6, ( im.height - tag.height ) // 2 ) )
    im.alpha_composite( big, ( 6 + tag.width + gap, ( im.height - big.height ) // 2 ) )
    if shadow:
        a = im.getchannel( "A" )
        s = ImageChops.offset( a, 0, 12 ).filter( ImageFilter.GaussianBlur( 9 ) ).point( lambda v: v * 6 // 10 )
        under = Image.new( "RGBA", im.size, ( 0, 0, 0, 255 ) )
        under.putalpha( s )
        im = Image.alpha_composite( under, im )
    im = im.crop( im.getbbox() )
    return im.resize( ( width, round( im.height * width / im.width ) ), Image.LANCZOS )


def fill( picture, w, h, focus = ( 0.5, 0.5 ) ):
    """A picture cut to w x h round its focus."""
    im = ( picture if isinstance( picture, Image.Image ) else Image.open( picture ) ).convert( "RGB" )
    k = max( w / im.width, h / im.height )
    im = im.resize( ( max( w, round( im.width * k ) ), max( h, round( im.height * k ) ) ), Image.LANCZOS )
    x, y = round( ( im.width - w ) * focus[0] ), round( ( im.height - h ) * focus[1] )
    return im.crop( ( x, y, x + w, y + h ) )


def shade( im, left = 0.0, top = 0.0, bottom = 0.0, over = 0.0, reach = 0.6 ):
    """Dark blue from the edges (0..1), so that words stand on it."""
    w, h = 160, 90
    m = Image.new( "L", ( w, h ) )
    for y in range( h ):
        for x in range( w ):
            v = max( over, left * ( 1 - x / ( w * reach ) ), top * ( 1 - y / ( h * reach ) ), bottom * ( 1 - ( h - 1 - y ) / ( h * reach ) ) )
            m.putpixel( ( x, y ), round( 255 * min( 1.0, max( 0.0, v ) ) ) )
    return Image.composite( Image.new( "RGB", im.size, INK ), im.convert( "RGB" ), m.resize( im.size, Image.BICUBIC ) )


def say( d, xy, text, size, fill = PAPER, anchor = "la", outline = 0.09 ):
    d.text( xy, text, font = font( size ), fill = fill, anchor = anchor, stroke_width = max( 1, round( size * outline ) ), stroke_fill = INK )


if __name__ == "__main__":
    os.makedirs( os.path.join( ROOT, "docs" ), exist_ok = True )
    logo( 1240 ).save( os.path.join( ROOT, "docs", "logo.png" ) )
    ground = Image.new( "RGBA", ( 1300, 420 ), ( 236, 240, 246, 255 ) )
    print( Image.open( os.path.join( ROOT, "docs", "logo.png" ) ).size )
