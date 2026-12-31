"""Frame times of the heavy moments, one line each: tools/bench.py [seconds] (through the GPU queue)."""
import os
import subprocess
import sys
import tempfile

root = os.path.dirname( os.path.dirname( os.path.abspath( __file__ ) ) )
exe = os.environ.get( "ADINFANTRY_EXE", os.path.join( root, "bin", "msvc", "AdInfantry.exe" ) )
seconds = sys.argv[1] if len( sys.argv ) > 1 else "4"
with tempfile.TemporaryDirectory() as folder:
    for size, graphics in ( ( "1920x1080", 2 ), ( "3840x2160", 2 ), ( "1280x800", 1 ), ( "1280x800", 0 ) ):
        for level, skip in ( ( 2, 30 ), ( 12, 60 ), ( 20, 110 ) ):
            r = subprocess.run( [exe, "--settings-dir", folder, "--demo", "--level", str( level ), "--skip", str( skip ), "--size", size, "--graphics", str( graphics ), "--bench", seconds],
                                capture_output = True, text = True, timeout = 120, creationflags = getattr( subprocess, "CREATE_NO_WINDOW", 0 ) )
            print( ( r.stdout + r.stderr ).strip() or f"level {level}: exit {r.returncode}", flush = True )
