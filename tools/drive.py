"""Plays through the menus with real key presses, sent to a hidden window; nothing appears on the screen.

    python tools/drive.py            (through the GPU queue: python ../gpu_card.py run --label ... -- python tools/drive.py)

Windows only. The program runs with a settings folder of its own and tells its state on its output.
"""
import ctypes
import ctypes.wintypes as w
import os
import subprocess
import sys
import tempfile
import threading
import time

root = os.path.dirname( os.path.dirname( os.path.abspath( __file__ ) ) )
exe = os.environ.get( "ADINFANTRY_EXE", os.path.join( root, "bin", "msvc", "AdInfantry.exe" ) )
user = ctypes.WinDLL( "user32" )
ctypes.WinDLL( "shcore" ).SetProcessDpiAwareness( 2 )   # else Windows scales the finger's place
user.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
KEYS = { "ENTER": ( 0x0D, 0x1C, 0 ), "ESC": ( 0x1B, 0x01, 0 ), "SPACE": ( 0x20, 0x39, 0 ), "LEFT": ( 0x25, 0x4B, 1 ), "UP": ( 0x26, 0x48, 1 ), "RIGHT": ( 0x27, 0x4D, 1 ), "DOWN": ( 0x28, 0x50, 1 ),
         "A": ( 0x41, 0x1E, 0 ), "D": ( 0x44, 0x20, 0 ), "Q": ( 0x51, 0x10, 0 ), "E": ( 0x45, 0x12, 0 ), "R": ( 0x52, 0x13, 0 ), "P": ( 0x50, 0x19, 0 ), "T": ( 0x54, 0x14, 0 ), "W": ( 0x57, 0x11, 0 ), "2": ( 0x32, 0x03, 0 ) }


class Game:
    def __init__( self, folder, *args ):
        self.p = subprocess.Popen( [exe, "--driven", "--windowed", "--settings-dir", folder, *args], stdout = subprocess.PIPE, text = True, creationflags = subprocess.CREATE_NO_WINDOW )
        self.state = {}
        self.copied = ""
        threading.Thread( target = self.read, daemon = True ).start()
        self.window = None
        end = time.time() + 20
        # The first pictures take long, and a key that goes down and up within one of them is lost: wait until it runs.
        while time.time() < end and not ( self.window and self.state and float( self.state["time"] ) > 0.5 ):
            self.find()
            time.sleep( 0.05 )
        assert self.window and self.state, "the window did not come up"

    def read( self ):
        for line in self.p.stdout:
            if line.startswith( "copied: " ): self.copied = line[8:].strip()   # the daily run's text; a second line follows
            elif " page=" in line: self.state = dict( f.split( "=" ) for f in line.split()[1:] )

    def find( self ):
        @ctypes.WINFUNCTYPE( w.BOOL, w.HWND, w.LPARAM )
        def each( h, _ ):
            pid = w.DWORD()
            user.GetWindowThreadProcessId( h, ctypes.byref( pid ) )
            name = ctypes.create_unicode_buffer( 64 )
            user.GetWindowTextW( h, name, 64 )
            if pid.value == self.p.pid and name.value == "Ad Infantry":
                self.window = h
                self.shown = bool( user.IsWindowVisible( h ) )
            return True
        user.EnumWindows( each, 0 )

    def down( self, key ):
        v, scan, ext = KEYS[key]
        user.PostMessageW( self.window, 0x100, v, 1 | scan << 16 | ext << 24 )

    def up( self, key ):
        v, scan, ext = KEYS[key]
        user.PostMessageW( self.window, 0x101, v, 1 | scan << 16 | ext << 24 | 3 << 30 )

    def press( self, key, hold = 0.06 ):
        self.down( key )
        time.sleep( hold )
        self.up( key )
        time.sleep( 0.3 )
        if "-v" in sys.argv: print( "        ", key, self.state, flush = True )

    def mouse( self, message, x, y ):
        user.PostMessageW( self.window, message, 1 if message != 0x202 else 0, int( y ) << 16 | int( x ) )

    def tap( self, x, y ):
        for m, wait in ( ( 0x200, 0.05 ), ( 0x201, 0.06 ), ( 0x202, 0.3 ) ):
            self.mouse( m, x, y )
            time.sleep( wait )

    def drag( self, x0, x1, y, hold = 0.0 ):
        """A finger lands, goes sideways within 0.3 s and rests before it is lifted."""
        self.mouse( 0x200, x0, y )
        time.sleep( 0.05 )
        self.mouse( 0x201, x0, y )
        for i in range( 1, 11 ):
            time.sleep( 0.03 )
            self.mouse( 0x200, x0 + ( x1 - x0 ) * i / 10, y )
        time.sleep( hold )
        self.mouse( 0x202, x1, y )

    def number( self, name ):
        return float( self.state[name] )

    def wait( self, seconds, **want ):
        end = time.time() + seconds
        while time.time() < end:
            if all( self.state.get( k ) == str( v ) for k, v in want.items() ): return True
            time.sleep( 0.05 )
        return False


bad = 0


def check( ok, text ):
    global bad
    print( ( "ok      " if ok else "FAILED  " ) + text, "" if ok else g.state, flush = True )
    bad += not ok


def text( folder ):
    with open( os.path.join( folder, "settings.ini" ) ) as f: return f.read()


def first( folder ):
    global g
    g = Game( folder )
    try:
        check( not g.shown, "the window stays hidden" )
        check( g.state["page"] == "title", "starts with the title" )
        check( g.wait( 6, music = "menu" ), "the menu's music runs (at volume 0)" )
        for page, steps, back in ( ( "march", 1, "ESC" ), ( "endless", 1, "ESC" ), ( "daily", 1, "ESC" ), ( "upgrades", 1, "ESC" ), ( "deeds", 1, "ESC" ), ( "help", 1, "ESC" ), ( "options", 1, "ESC" ) ):
            for _ in range( steps ): g.press( "DOWN" )
            g.press( "ENTER" )
            check( g.wait( 1, page = page ), f"page {page} opens" )
            g.press( back )
            check( g.wait( 1, page = "title" ), f"back from {page}" )
        for _ in range( 7 ): g.press( "UP" )
        g.press( "ENTER" )
        if not g.wait( 1, page = "levels" ): sys.exit( f"FAILED  page levels opens {g.state}" )
        check( True, "page levels opens" )
        check( g.state["grade"] == "1", "normal is the first choice" )
        g.press( "Q" )
        check( g.wait( 1, grade = 0 ), "Q goes to easy" )
        g.press( "E" )
        g.press( "E" )
        check( g.wait( 1, grade = 2 ), "E twice goes to hard" )
        g.press( "E" )
        check( g.wait( 1, grade = 0 ), "and round to easy" )
        g.press( "RIGHT" )
        g.press( "ENTER" )
        check( g.state["page"] == "levels", "a locked level stays shut" )
        g.press( "LEFT" )
        g.press( "ENTER" )
        check( g.wait( 2, page = "play", level = 1 ), "level 1 starts" )
        g.down( "LEFT" )
        time.sleep( 1.2 )
        g.up( "LEFT" )
        time.sleep( 0.3 )
        check( g.number( "x" ) < -8.0, f"the left arrow leads to the left channel (x {g.state['x']})" )
        time.sleep( 2.0 )
        check( g.number( "count" ) > 2, f"the gates bring comrades ({g.state['count']})" )
        g.down( "D" )
        time.sleep( 1.6 )
        g.up( "D" )
        time.sleep( 0.3 )
        check( g.number( "x" ) > 8.0, f"D leads to the right channel (x {g.state['x']})" )
        check( g.wait( 6, music = "battle_a" ), "the battle has its own music" )
        left, mid, right = [float( v ) for v in g.state["lanes"].split( "/" )]
        check( left < -3.0 and abs( mid ) < 5.0 and right > 7.0, f"the mouse reaches both sides ({g.state['lanes']})" )
        g.press( "P" )
        check( g.wait( 1, page = "pause" ), "P pauses" )
        t = g.number( "time" )
        time.sleep( 0.6 )
        check( g.number( "time" ) == t, "the world stands still" )
        g.press( "ESC" )
        check( g.wait( 1, page = "play" ), "Esc goes on" )
        end = time.time() + 40
        while g.number( "charge" ) < 1.0 and time.time() < end: time.sleep( 0.1 )
        g.down( "LEFT" )
        time.sleep( 0.75 )
        g.up( "LEFT" )
        g.press( "SPACE" )
        time.sleep( 0.4 )
        check( g.number( "charge" ) < 0.5, "space calls the air strike" )
        check( g.wait( 90, page = "result" ), "standing in the middle ends in a result" )
        print( "        ", g.state )
        time.sleep( 0.6 )   # the page ignores keys for a moment, so nobody skips it by accident
        g.press( "R" )
        check( g.wait( 2, page = "play" ), "R plays again" )
        g.press( "ESC" )
        for _ in range( 3 ): g.press( "DOWN" )
        g.press( "ENTER" )
        check( g.wait( 1, page = "levels" ), "giving up leads to the levels" )
        g.press( "ESC" )
        for _ in range( 8 ): g.press( "DOWN" )
        g.press( "ENTER" )
        g.p.wait( 10 )
        check( g.p.returncode == 0, "quits from the title" )
        check( os.path.exists( os.path.join( folder, "settings.ini" ) ) and "grade=0" in open( os.path.join( folder, "settings.ini" ) ).read(), "the settings are kept" )
    finally:
        if g.p.poll() is None: g.p.kill()


def cards( folder ):
    # A squad this large beats the first waves within seconds.
    global g
    g = Game( folder, "--endless", "--count", "3000" )
    try:
        check( g.wait( 60, page = "cards" ), "a beaten wave brings the cards" )
        t = g.number( "time" )
        time.sleep( 0.8 )
        check( g.number( "time" ) == t, "the world waits for the choice" )
        g.press( "ESC" )
        check( g.wait( 1, page = "pause" ), "Esc pauses before the choice" )
        g.press( "ESC" )
        check( g.wait( 1, page = "cards" ), "and the cards are still there" )
        time.sleep( 0.6 )
        g.press( "LEFT" )
        check( g.state["focus"] == "0", "the arrows choose" )
        g.press( "ENTER" )
        check( g.wait( 2, page = "play" ) and g.number( "wave" ) == 2, "the next wave comes" )
        check( g.wait( 60, page = "cards" ), "the second wave brings cards again" )
        time.sleep( 0.7 )
        g.press( "2" )
        check( g.wait( 2, page = "play" ), "key 2 takes the second one" )
        g.press( "ESC" )
        for _ in range( 3 ): g.press( "DOWN" )
        g.press( "ENTER" )
        check( g.wait( 1, page = "result" ), "giving up an endless game leads to its result" )
        k = g.number( "kills" )
        time.sleep( 0.8 )
        check( g.number( "kills" ) == k, "where everything stands still" )
        g.press( "ESC" )
        check( g.wait( 2, page = "endless" ), "and back to the endless page" )
        check( "solo_normal_kills=" in text( folder ), "the record is kept" )
    finally:
        g.p.kill()


def two( folder ):
    global g
    g = Game( folder, "--today", "20261230" )
    try:
        g.press( "ENTER" )
        g.press( "T" )
        check( g.wait( 1, players = 2 ), "T makes it two players" )
        g.press( "ENTER" )
        check( g.wait( 2, page = "play", players = 2 ), "a level with two squads starts" )
        x = g.number( "x2" )
        g.down( "A" )
        time.sleep( 1.2 )
        g.up( "A" )
        time.sleep( 0.3 )
        check( g.number( "x" ) < -6.0, f"A moves the blue squad (x {g.state['x']})" )
        check( abs( g.number( "x2" ) - x ) < 0.5, "and only that one" )
        x = g.number( "x" )
        g.down( "RIGHT" )
        time.sleep( 1.2 )
        g.up( "RIGHT" )
        time.sleep( 0.3 )
        check( g.number( "x2" ) > 6.0, f"the right arrow moves the green squad (x {g.state['x2']})" )
        check( abs( g.number( "x" ) - x ) < 0.5, "and only that one" )
        g.press( "ESC" )
        for _ in range( 3 ): g.press( "DOWN" )
        g.press( "ENTER" )
        g.press( "T" )
        check( g.wait( 1, players = 1 ), "T again: alone" )
        g.press( "ESC" )
        for _ in range( 3 ): g.press( "DOWN" )
        g.press( "ENTER" )
        check( g.wait( 1, page = "daily" ), "the daily run's page" )
        g.press( "ENTER" )
        check( g.wait( 2, page = "play", level = 0 ), "the daily run starts" )
        check( g.wait( 90, page = "result" ), "standing still ends it" )
        check( g.wait( 1, deeds = 1 ), "the first daily run is an achievement" )
        time.sleep( 0.6 )
        g.press( "RIGHT" )
        g.press( "ENTER" )
        check( g.copied.startswith( "Ad Infantry 30.12.2026: Welle " ) and g.state["page"] == "result", f"its text can be copied ({g.copied})" )
        g.press( "ESC" )
        check( g.wait( 2, page = "daily" ), "back to its page" )
        check( "day_20261230_solo_kills" in text( folder ), "the day's result is kept" )
    finally:
        g.p.kill()


def march( folder ):
    # A large squad walks through the first stage; then a way is chosen, the march waits in the menu and goes on.
    global g
    g = Game( folder, "--count", "4000" )
    try:
        g.press( "DOWN" )
        g.press( "ENTER" )
        check( g.wait( 1, page = "march", stage = 0 ), "the march's page" )
        g.press( "ENTER" )
        check( g.wait( 2, page = "play", stage = 1 ), "the first stage starts" )
        check( g.wait( 100, page = "route", stage = 2 ), "after it one chooses the way" )
        check( "march_now_stage=2" in text( folder ), "the march is saved" )
        time.sleep( 0.8 )
        g.press( "ESC" )
        check( g.wait( 1, page = "march" ), "Esc leaves the ways" )
        g.press( "ENTER" )
        check( g.wait( 1, page = "route" ), "and the march's page leads back to them" )
        time.sleep( 0.8 )
        g.press( "RIGHT" )
        g.press( "ENTER" )
        check( g.wait( 2, page = "play", stage = 2 ), "the second stage starts" )
        way = [z for z in text( folder ).split( "\n" ) if z.startswith( "march_now_route" )]
        time.sleep( 1.0 )
        g.press( "ESC" )
        for _ in range( 3 ): g.press( "DOWN" )
        g.press( "ENTER" )
        check( g.wait( 1, page = "march", stage = 2 ), "it can be put off in the middle" )
        g.press( "ENTER" )
        check( g.wait( 2, page = "play", stage = 2 ), "and goes on at the same stage" )
        check( way == [z for z in text( folder ).split( "\n" ) if z.startswith( "march_now_route" )], f"by the same way {way}" )
    finally:
        g.p.kill()


def touch( folder ):
    # The phone's controls, with the mouse as the only finger. 68 mm of screen are 720 pixels: 24 mm lead from the middle to a wall.
    global g
    g = Game( folder, "--touch", "--size", "1280x720" )
    try:
        g.tap( 200, 300 )
        check( g.wait( 1, page = "levels" ), "a tap opens the levels" )
        g.tap( 90, 680 )
        check( g.wait( 1, page = "title" ), "the button at the lower left leads back" )
        g.tap( 200, 300 )
        g.tap( 180, 190 )
        check( g.wait( 2, page = "play", level = 1 ), "a tap starts level 1" )
        x = g.number( "x" )
        g.tap( 900, 300 )
        time.sleep( 0.3 )
        check( abs( g.number( "x" ) - x ) < 0.05, "a tap alone moves nobody" )
        g.drag( 900, 773, 400, 0.8 )
        time.sleep( 0.3 )
        check( abs( g.number( "x" ) - x + 4.2 ) < 0.3, f"12 mm to the left are half the way (x {x} -> {g.state['x']})" )
        g.drag( 900, 500, 400 )
        time.sleep( 1.2 )
        check( g.number( "x" ) < -8.2, f"a quick swipe goes on after the finger has left (x {g.state['x']})" )
        g.drag( 400, 940, 400, 1.6 )
        time.sleep( 0.3 )
        check( g.number( "x" ) > 8.2, f"and all the way to the right (x {g.state['x']})" )
        end = time.time() + 40
        while g.number( "charge" ) < 1.0 and time.time() < end: time.sleep( 0.1 )
        x = g.number( "x" )
        g.tap( 1180, 622 )
        time.sleep( 0.2 )
        check( g.number( "charge" ) < 0.5 and abs( g.number( "x" ) - x ) < 0.05, "the bomb calls the air strike" )
        g.tap( 55, 43 )
        check( g.wait( 1, page = "pause" ), "the button at the upper left pauses" )
        g.tap( 640, 298 )
        check( g.wait( 1, page = "play" ), "and a tap goes on" )
    finally:
        g.p.kill()


# All games at the same time, one process each, so the whole takes as long as the longest.
parts = { "first": first, "cards": cards, "two": two, "march": march, "touch": touch }
if len( sys.argv ) > 1 and sys.argv[1] in parts:
    with tempfile.TemporaryDirectory() as folder: parts[sys.argv[1]]( folder )
    sys.exit( bad > 0 )
runs = [( n, subprocess.Popen( [sys.executable, os.path.abspath( __file__ ), n, *sys.argv[1:]], stdout = subprocess.PIPE, stderr = subprocess.STDOUT, text = True ) ) for n in parts]
for n, r in runs:
    print( f"--- {n}\n" + r.communicate()[0].rstrip() )
sys.exit( any( r.returncode for _, r in runs ) )
