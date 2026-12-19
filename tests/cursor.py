"""Compare libXcursor's actual lookup against the intended Bibata pixels and hot spots."""
import ctypes as c
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from desktop import ASSETS, CURSOR


class Shape(c.Structure):
    _fields_ = [(n, c.c_uint32) for n in 'version size width height xhot yhot delay'.split()] + [
        ('pixels', c.c_void_p)]


lib = c.CDLL('libXcursor.so.1')
lib.XcursorLibraryLoadImage.argtypes = [c.c_char_p, c.c_char_p, c.c_int]
lib.XcursorFilenameLoadImage.argtypes = [c.c_char_p, c.c_int]
lib.XcursorLibraryLoadImage.restype = lib.XcursorFilenameLoadImage.restype = c.POINTER(Shape)
lib.XcursorImageDestroy.argtypes = [c.POINTER(Shape)]
lib.XcursorImageDestroy.restype = None


def data(ptr):
    try:
        image = ptr.contents
        return (image.width, image.height, image.xhot, image.yhot,
                c.string_at(image.pixels, 4 * image.width * image.height))
    finally:
        if ptr:
            lib.XcursorImageDestroy(ptr)


for name in ['left_ptr', 'xterm', 'hand2']:
    for size in (24, 48):
        actual = data(lib.XcursorLibraryLoadImage(name.encode(), CURSOR.encode(), size))
        expected = data(lib.XcursorFilenameLoadImage(bytes(ASSETS / CURSOR / 'cursors' / name), size))
        assert actual == expected, (name, size)
        print(f'OK  {name} {size}px')
