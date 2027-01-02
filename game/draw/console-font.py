"""Build the game's original 5-column console face. Run with fonttools and brotli."""
from pathlib import Path
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

# Rows, high bit on the left. The last two rows fall below the baseline.
rows = {}
def alphabet(chars, patterns):
    for c, pattern in zip(chars, patterns.split(), strict=True):
        rows[c] = bytes.fromhex(pattern)

alphabet('ABCDEFGHIJKLMNOPQRSTUVWXYZ', '''
0e11111f111111 1e11111e11111e 0f10101010100f 1e11111111111e 1f10101e10101f
1f10101e101010 0f10101311110f 1111111f111111 0e04040404040e 0702020202120c
11121418141211 1010101010101f 111b1515111111 11191513111111 0e11111111110e
1e11111e101010 0e11111115120d 1e11111e141211 0f10100e01011e 1f040404040404
1111111111110e 11111111110a04 1111111515150a 11110a040a1111 11110a04040404 1f01020408101f
''')
alphabet('abcdefghijklmnopqrstuvwxyz', '''
00000e010f110f 10101e1111111e 00000f1010100f 01010f1111110f 00000e111f100e
0608081e080808 00000f1111110f010e 10101e11111111 04000c0404040e 02000602020202120c
10101214181412 0c04040404040e 00001a15151515 00001e11111111 00000e1111110e
00001e1111111e1010 00000f1111110f0101 00001619101010 00000f100e011e 08081e08080906
0000111111110f 00001111110a04 0000111115150a 0000110a040a11 0000111111110f010e 00001f0204081f
''')
alphabet('0123456789', '''
0e11131519110e 040c040404040e 0e11010204081f 1e01010601011e 02060a121f0202
1f10101e01011e 0e10101e11110e 1f010204080808 0e11110e11110e 0e11110f01010e
''')
alphabet(r""" !"#$%&'()*+,-./""", '''
00 04040404040004 0a0a0a 0a0a1f0a1f0a0a 040f140e051e04 19190204081313 0c12140815120d 040408
02040808080402 08040202020408 0004150e1504 0004041f040400 0000000000040408 0000001f 00000000000004 01010204081010
''')
alphabet(r""":;<=>?@[\]^_`{|}~""", '''
000004000004 0000040000040408 01020408040201 00001f001f 10080402040810 0e110102040004 0e11151716100e
0e08080808080e 10100804020101 0e02020202020e 040a11 000000000000001f 080402 03040408040403 04040404040404 18040402040418 0000081502
''')
alphabet('×°·…↑↓←→↗öéₛ±', '''
0000110a040a11 0c12120c 00000004 00000000000015 040e1504040404 04040404150e04 0004081f0804 0004021f0204 001f0305091100
0a000e1111110e 02040e111f100e 000000000e080e020e 00040e0400001f
''')
for src, dst in zip("’‘“”–—− ", "''\"\"--- "):
    rows[src] = rows[dst]

font = FontBuilder(1000, isTTF=True)
names = {ord(c): 'u%04X' % ord(c) for c in rows}
font.setupGlyphOrder(['.notdef', *names.values()])
font.setupCharacterMap(names)
glyphs, widths = {}, {}
for name, bits in [('.notdef', [31,17,17,17,17,17,31]), *zip(names.values(), rows.values())]:
    pen = TTGlyphPen(None)
    for i, mask in enumerate(bits):
        y = 600 - 100*i
        for j in range(5):
            if mask & (16 >> j):
                x = 100*j
                pen.moveTo((x,y))
                for point in [(x,y+100),(x+100,y+100),(x+100,y)]:
                    pen.lineTo(point)
                pen.closePath()
    glyphs[name] = pen.glyph()
    widths[name] = (600, min((p[0] for p in glyphs[name].coordinates), default=0) if bits != bytes([0]) else 0)
font.setupGlyf(glyphs)
font.setupHorizontalMetrics(widths)
font.setupHorizontalHeader(ascent=800, descent=-200)
font.setupNameTable({'familyName':'CPU Console','styleName':'Regular'})
font.setupOS2(sTypoAscender=800, sTypoDescender=-200, usWinAscent=800, usWinDescent=200)
font.setupPost(isFixedPitch=1)
font.font.flavor = 'woff2'
font.save(Path(__file__).parents[1] / 'page/console.woff2')
