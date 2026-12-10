"""Make 'Shed Digits': Chakra Petch digits 0-9 only, all one width (tabular), glyphs centred.
  python3 mkdigits.py <in.woff2> <out.woff2>"""
import sys
from fontTools.ttLib import TTFont
from fontTools import subset
src, dst = sys.argv[1], sys.argv[2]
f = TTFont(src)
opts = subset.Options(); opts.flavor = 'woff2'; opts.layout_features = []; opts.name_IDs = ['*']; opts.notdef_outline = True
ss = subset.Subsetter(opts); ss.populate(unicodes=range(0x30, 0x3A)); ss.subset(f)
cmap = f.getBestCmap(); glyf = f['glyf']; hm = f['hmtx']
names = [cmap[c] for c in range(0x30, 0x3A)]
W = max(hm[n][0] for n in names)
for n in names:
    adv, lsb = hm[n]; g = glyf[n]
    dx = (W - adv) // 2
    if g.isComposite():
        for c in g.components: c.x += dx
    elif g.numberOfContours > 0:
        c = g.coordinates
        for k in range(len(c)): c[k] = (c[k][0] + dx, c[k][1])
    g.recalcBounds(glyf)
    hm[n] = (W, (g.xMin if hasattr(g, 'xMin') else lsb + dx))
style = f['name'].getDebugName(2) or 'Regular'
for rec in f['name'].names:
    if rec.nameID in (1, 16): rec.string = 'Shed Digits'
    elif rec.nameID == 4: rec.string = 'Shed Digits ' + style
    elif rec.nameID == 6: rec.string = 'ShedDigits-' + style.replace(' ', '')
    elif rec.nameID == 3: rec.string = 'ShedDigits-' + style.replace(' ', '') + ' (derived from Chakra Petch, OFL)'
f.flavor = 'woff2'; f.save(dst)
print(dst, 'digit width', W)
