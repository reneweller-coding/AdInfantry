"""Takes hidden pictures of the game: tools/shots.py OUT_DIR name="arguments" ...

Each picture is one start of the game with its own settings folder, so the player's file stays untouched.
Run it through the GPU queue: python ../gpu_card.py run --label "Headcount pictures" -- python tools/shots.py ...
"""
import os
import subprocess
import sys
import tempfile
import time

root = os.path.dirname( os.path.dirname( os.path.abspath( __file__ ) ) )
exe = os.environ.get( "HEADCOUNT_EXE", os.path.join( root, "bin", "msvc", "Headcount.exe" ) )
out = os.path.abspath( sys.argv[1] )
os.makedirs( out, exist_ok = True )
bad = 0
with tempfile.TemporaryDirectory() as settings:
    if os.environ.get( "HEADCOUNT_SETTINGS" ):
        with open( os.path.join( settings, "settings.ini" ), "w", encoding = "utf-8" ) as f:
            f.write( os.environ["HEADCOUNT_SETTINGS"].replace( ";", "\n" ) + "\n" )
    for a in sys.argv[2:]:
        name, args = a.split( "=", 1 )
        t = time.time()
        r = subprocess.run( [exe, "--settings-dir", settings] + args.split() + ( ["--screenshot", os.path.join( out, name + ".png" )] if name[0] != "!" else [] ),
                            capture_output = True, text = True, timeout = 240, creationflags = getattr( subprocess, "CREATE_NO_WINDOW", 0 ) )
        print( f"{name}: exit {r.returncode}, {time.time() - t:.1f} s", ( r.stdout + r.stderr ).strip()[-1500:], flush = True )
        bad += r.returncode != 0
sys.exit( bad )
