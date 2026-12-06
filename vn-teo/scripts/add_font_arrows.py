"""Add four small outline glyphs to the existing native Vietnamese subset."""
import sys
from fontTools.ttLib import TTFont
from fontTools.pens.ttGlyphPen import TTGlyphPen

def add_arrows(path):
    font=TTFont(path);units=font['head'].unitsPerEm
    # One filled polygon, rotated for the other directions. Coordinates are em fractions.
    up=[(.39,.10),(.51,.10),(.51,.52),(.72,.52),(.45,.80),(.18,.52),(.39,.52)]
    for code,name,turns in [(0x2190,'teo_arrow_left',1),(0x2191,'teo_arrow_up',0),(0x2192,'teo_arrow_right',3),(0x2193,'teo_arrow_down',2)]:
        if code in font.getBestCmap():continue
        pen=TTGlyphPen(None);points=[]
        for x,y in up:
            for _ in range(turns):x,y=.90-y,x
            points.append((round(x*units),round(y*units)))
        pen.moveTo(points[0])
        for point in points[1:]:pen.lineTo(point)
        pen.closePath()
        font.setGlyphOrder(font.getGlyphOrder()+[name]);font['glyf'][name]=pen.glyph();font['hmtx'][name]=(round(.90*units),0)
        for table in font['cmap'].tables:
            if table.isUnicode():table.cmap[code]=name
    font.save(path)
    assert all(code in TTFont(path).getBestCmap() for code in range(0x2190,0x2194))

if __name__=='__main__':add_arrows(sys.argv[1])
