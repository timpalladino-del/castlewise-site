"""Writes Tools/advances.txt: how wide each letter of the two fonts is, for tests and previews that run without Unreal."""
import os
from fontTools.ttLib import TTFont
here = os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(here, 'advances.txt'), 'w') as o:
    for i, n in enumerate(('CinzelDecorative-Black.ttf', 'AlegreyaSans-ExtraBold.ttf')):
        t = TTFont(os.path.join(here, '..', 'Content', 'LastTorch', 'Fonts', n)); cm = t.getBestCmap(); u = t['head'].unitsPerEm
        for c in range(32, 127):
            if c in cm: o.write(f"{i} {c} {t['hmtx'][cm[c]][0] / u:.4f}\n")
