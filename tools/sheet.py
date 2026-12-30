"""Puts pictures side by side for looking at: tools/sheet.py OUT.png COLUMNS WIDTH in.png ..."""
import sys
from PIL import Image
out, columns, width = sys.argv[1], int( sys.argv[2] ), int( sys.argv[3] )
pics = [Image.open( p ).convert( "RGB" ) for p in sys.argv[4:]]
h = width * pics[0].height // pics[0].width
rows = ( len( pics ) + columns - 1 ) // columns
sheet = Image.new( "RGB", ( columns * width, rows * h ) )
for i, p in enumerate( pics ):
    sheet.paste( p.resize( ( width, h ), Image.LANCZOS ), ( i % columns * width, i // columns * h ) )
sheet.save( out )
