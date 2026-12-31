"""Packs what was built into dist/ and reads every package back.

    python tools/pack.py [windows] [linux] [android] [--replace]

windows: bin/msvc/AdInfantry.exe -> AdInfantry-<version>-windows-x64.zip; linux: bin/linux/AdInfantry (tools/build_linux.sh)
-> AdInfantry-<version>-linux-x86_64.tar.gz; android: bin/android/AdInfantry.apk (tools/build_android.ps1) under its full name. The players' texts come from package/, the music from assets/music.

@author Rene Weller
"""
import io
import os
import re
import sys
import tarfile
import zipfile

ROOT = os.path.dirname( os.path.dirname( os.path.abspath( __file__ ) ) )
VERSION = re.search( r"project\( AdInfantry VERSION ([\d.]+)", open( f"{ROOT}/CMakeLists.txt", encoding = "utf-8" ).read() ).group( 1 )
MUSIC = f"{ROOT}/assets/music"
what = [a for a in sys.argv[1:] if not a.startswith( "--" )] or ["windows", "linux", "android"]


def files( exe, newline, bom ):
    """Every file of a package: its name inside, its bytes, whether it is a program."""
    data = open( exe, "rb" ).read()
    if VERSION.encode() not in data: sys.exit( f"{exe} is not version {VERSION}: build it first" )
    newest = max( os.path.getmtime( os.path.join( ROOT, "src", f ) ) for f in os.listdir( f"{ROOT}/src" ) )
    if os.path.getmtime( exe ) < newest: sys.exit( f"{exe} is older than the sources: build it first" )
    yield os.path.basename( exe ), data, True
    for t in ( "LIESMICH.txt", "README.txt" ):
        text = open( f"{ROOT}/package/{t}", encoding = "utf-8" ).read().replace( "@VERSION@", VERSION ).replace( "\n", newline )
        yield t, bom + text.encode( "utf-8" ), False
    for t, source in ( ( "LICENSE.txt", "LICENSE" ), ( "CREDITS.txt", "package/CREDITS.txt" ) ):
        yield t, open( f"{ROOT}/{source}", encoding = "utf-8" ).read().replace( "\n", newline ).encode( "utf-8" ), False
    yield "assets/fonts/Barlow-OFL.txt", open( f"{ROOT}/assets/fonts/Barlow-OFL.txt", "rb" ).read(), False
    for m in sorted( os.listdir( MUSIC ) ) if os.path.isdir( MUSIC ) else []:
        yield f"assets/music/{m}", open( f"{MUSIC}/{m}", "rb" ).read(), False


os.makedirs( f"{ROOT}/dist", exist_ok = True )
for w in what:
    if w == "android":
        # Already a package: only looked through and copied.
        apk, path = f"{ROOT}/bin/android/AdInfantry.apk", f"{ROOT}/dist/AdInfantry-{VERSION}-android.apk"
        if os.path.exists( path ) and "--replace" not in sys.argv: sys.exit( f"{path} is there already (--replace)" )
        newest = max( os.path.getmtime( os.path.join( ROOT, "src", f ) ) for f in os.listdir( f"{ROOT}/src" ) )
        if os.path.getmtime( apk ) < newest: sys.exit( f"{apk} is older than the sources: build it first" )
        with zipfile.ZipFile( apk ) as z:
            assert z.testzip() is None
            names = z.namelist()
            for n in ["classes.dex", "lib/arm64-v8a/libmain.so", "lib/x86_64/libmain.so"] + ["assets/LICENSE.txt", "assets/CREDITS.txt"] + [f"assets/assets/music/{m}" for m in os.listdir( MUSIC )]: assert n in names, f"{n} is missing"
            if VERSION.encode() not in z.read( "lib/arm64-v8a/libmain.so" ): sys.exit( f"{apk} is not version {VERSION}: build it first" )
        with open( apk, "rb" ) as a, open( path, "wb" ) as b: b.write( a.read() )
        print( f"{os.path.basename( path )}: {os.path.getsize( path ) / 1e6:.1f} MB, {len( names )} files" )
        continue
    name = f"AdInfantry-{VERSION}-" + ( "windows-x64" if w == "windows" else "linux-x86_64" )
    path = f"{ROOT}/dist/{name}" + ( ".zip" if w == "windows" else ".tar.gz" )
    if os.path.exists( path ) and "--replace" not in sys.argv: sys.exit( f"{path} is there already (--replace)" )
    all = list( files( f"{ROOT}/bin/msvc/AdInfantry.exe", "\r\n", b"\xef\xbb\xbf" ) if w == "windows" else files( f"{ROOT}/bin/linux/AdInfantry", "\n", b"" ) )
    if w == "windows":
        with zipfile.ZipFile( path, "w", zipfile.ZIP_DEFLATED, compresslevel = 9 ) as z:
            for n, data, _ in all: z.writestr( f"{name}/{n}", data )
        back = { i.filename: i.file_size for i in zipfile.ZipFile( path ).infolist() }
        assert zipfile.ZipFile( path ).testzip() is None
    else:
        with tarfile.open( path, "w:gz" ) as t:
            for n, data, program in all:
                info = tarfile.TarInfo( f"{name}/{n}" )
                info.size, info.mode = len( data ), 0o755 if program else 0o644
                info.mtime = int( os.path.getmtime( f"{ROOT}/CMakeLists.txt" ) )
                t.addfile( info, io.BytesIO( data ) )
        back = { i.name: i.size for i in tarfile.open( path ).getmembers() }
    assert back == { f"{name}/{n}": len( d ) for n, d, _ in all }, "the package does not hold what went in"
    print( f"{os.path.basename( path )}: {os.path.getsize( path ) / 1e6:.1f} MB, {len( back )} files" )
    for n in back: print( "   ", n, back[n] )
