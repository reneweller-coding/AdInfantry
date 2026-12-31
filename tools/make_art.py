"""The painted pictures and everything with the game's name on it: icon ground, Steam library, itch.io, GitHub, YouTube.

    python tools/make_art.py tasks [KIND ...]    writes work/art/tasks.json for FLUX.2 [dev] (a local image model in WSL)
    python tools/make_art.py paint               paints them (hold the GPU card round it)
    python tools/make_art.py sheet               work/art/sheet.jpg: all variants side by side
    python tools/make_art.py compose             docs/social-preview.jpg, art/itch/*, art/youtube/*

The figures in the paintings follow close-ups from the game itself (work/ref). The chosen paintings lie in art/.

@author Rene Weller
"""
import json
import os
import subprocess
import sys

from PIL import Image, ImageDraw

import art

ROOT = art.ROOT
OUT = os.path.join( ROOT, "work", "art" )
FLUX = "/mnt/g/Tools/Games/DarkConcordance/tools/flux_wsl.py"
STYLE = ( "Glossy cheerful 3D cartoon render like the key art of a mobile game, with the chunky toy figures of the reference pictures: round shiny helmets, "
          "simple faces with small black eyes, short stout bodies. Saturated colours, crisp rim light, clean shapes. " )
CLEAN = " No text, no letters, no numbers, no logo, no watermark, no user interface."
HORDE = ( "a gigantic crowd of thousands of angry little warriors in red tunics with golden yellow helmets and wooden clubs fills the whole canyon from wall to wall up to the horizon" )
GIANT = "a gigantic bearded chieftain with a horned golden crown, red cloak and a huge stone hammer, as in the reference picture, towers"
PICTURES = {
    "capsule": ( 832, 1248, STYLE + "Vertical poster. In the foreground at the bottom a small brave squad of seven blue toy soldiers with blue helmets, seen from behind "
                 "and slightly above, stands on a paved road and fires glowing yellow tracer bullets forward. In front of them " + HORDE + ", running towards the "
                 "squad, and " + GIANT + " in their midst. High grey stone walls with red and yellow pennants on both sides. On the left of the road stand big "
                 "blank bright blue signboards in a row. The upper third of the picture is bright hazy sky between the walls, empty." ),
    "hero": ( 1984, 640, STYLE + "Wide panoramic picture. On the right a brave squad of about ten blue toy soldiers with blue helmets, seen from the side at three "
              "quarters, fires glowing yellow tracer bullets to the left. From the left " + HORDE + " and storms towards them, " + GIANT + " among them in the "
              "distance. Stone canyon walls with pennants, warm sunlight, dust. One continuous scene." ),
    "icon": ( 1024, 1024, STYLE + "Close-up portrait that fills the whole square picture: one determined blue toy soldier with a big round shiny blue helmet, seen from the "
              "front, looks straight at the viewer, confident little smile, only head and shoulders, centred. Right behind him, out of focus, a dense crowd of angry little "
              "warriors in red tunics with golden yellow helmets. Bold simple shapes, strong contrast, warm orange light from behind." ),
    "wide": ( 1536, 864, STYLE + "In the lower right corner stands one single small blue toy soldier with a blue helmet, seen from behind, rifle ready, legs apart. In front of him "
              + HORDE + ", all staring at him, " + GIANT + " in the middle with the hammer raised. High stone walls. Funny and epic at once. The upper left of the picture is "
              "calm hazy sky and stone wall." ),
}
SEEDS = { "capsule": ( 7, 21, 42 ), "hero": ( 7, 21, 42 ), "icon": ( 7, 21, 42, 64 ), "wide": ( 7, 21, 42 ) }


def tasks( only ):
    os.makedirs( OUT, exist_ok = True )
    refs = []
    for r in ( "blue", "red", "giant" ):
        refs.append( os.path.join( OUT, f"ref_{r}.png" ).replace( "\\", "/" ) )
    jobs = []
    for kind, ( w, h, prompt ) in PICTURES.items():
        if only and kind not in only: continue
        for seed in SEEDS[kind]:
            out = os.path.join( OUT, f"{kind}_{seed}.jpg" ).replace( "\\", "/" )
            if os.path.exists( out ): continue
            jobs.append( { "prompt": prompt + CLEAN, "out": out, "width": w, "height": h, "seed": seed, "steps": 30, "refs": refs[:2] if kind == "icon" else refs } )
    json.dump( jobs, open( os.path.join( OUT, "tasks.json" ), "w", encoding = "utf-8" ), indent = 1 )
    print( len( jobs ), "tasks" )


def paint():
    here = os.path.join( OUT, "tasks.json" ).replace( "\\", "/" )
    where = "/mnt/" + here[0].lower() + here[2:]
    return subprocess.run( ["wsl.exe", "-d", "Ubuntu-22.04", "--", "bash", "-c", f"~/miniconda3/envs/flux/bin/python {FLUX} {where}"] ).returncode


def sheet():
    rows = [[f for f in ( os.path.join( OUT, f"{k}_{s}.jpg" ) for s in SEEDS[k] ) if os.path.exists( f )] for k in PICTURES]
    im = Image.new( "RGB", ( 1960, 420 * len( rows ) ), art.INK )
    for j, row in enumerate( rows ):
        x = 0
        for f in row:
            p = Image.open( f ).convert( "RGB" )
            p.thumbnail( ( 640, 410 ) )
            im.paste( p, ( x, 420 * j ) )
            art.say( ImageDraw.Draw( im ), ( x + 8, 420 * j + 4 ), os.path.basename( f )[:-4], 24 )
            x += p.width + 8
    im.save( os.path.join( OUT, "sheet.jpg" ), quality = 88 )


if __name__ == "__main__":
    what = sys.argv[1] if len( sys.argv ) > 1 else ""
    if what == "tasks": tasks( sys.argv[2:] )
    elif what == "paint": sys.exit( paint() )
    elif what == "sheet": sheet()
    elif what == "compose": __import__( "compose_art" ).compose()
    else: sys.exit( __doc__ )
