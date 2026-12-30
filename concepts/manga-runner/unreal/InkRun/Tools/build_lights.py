"""Paints which windows and shop fronts are lit after dark:  python3 Tools/build_lights.py
White is a lit pane. The frames, plants and curtains in front of it stay dark, because the panes take their detail from the building sheet."""
import os, numpy as np
from PIL import Image, ImageFilter
WORLD = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'ArtSource', 'World'); W, H = 2048, 1024
# left, top, right, bottom on a 700 x 700 view of the sheet, then how bright
PANES = {
    'Facades': [(54, 240, 130, 283, .9), (54, 402, 133, 450, .35), (58, 565, 132, 670, .45), (213, 142, 250, 222, .15), (281, 142, 320, 222, .8), (213, 285, 250, 360, .9), (281, 285, 320, 360, .1), (213, 416, 250, 497, .1), (281, 416, 320, 497, .7), (205, 567, 250, 650, 1.), (275, 572, 306, 675, .8),
                *[(x, y, x + 22, y + h, b) for x, y, h, b in ((380, 203, 102, .8), (424, 203, 102, .1), (469, 203, 102, .75), (380, 368, 100, .15), (424, 368, 100, .85), (469, 368, 100, .8))], (370, 555, 505, 672, .9), (545, 237, 588, 291, .1), (617, 237, 663, 285, .9), (545, 390, 588, 443, .85), (617, 390, 663, 440, .1), (611, 582, 672, 675, 1.)],
    'Facades2': [(54, 177, 95, 250, .9), (113, 177, 155, 250, .1), (54, 310, 95, 376, .15), (113, 310, 155, 376, .85), (54, 443, 95, 506, .8), (113, 443, 155, 506, .8), (60, 568, 165, 665, 1.), (223, 425, 313, 475, .8), (207, 572, 222, 610, 1.), (282, 572, 298, 610, 1.), (232, 590, 320, 672, .5),
                 (379, 178, 497, 264, .3), (379, 302, 497, 388, .95), (379, 428, 497, 512, .7), (379, 550, 497, 672, 1.), (554, 182, 588, 240, .85), (628, 182, 664, 240, .15), (628, 310, 664, 357, .9), (553, 420, 570, 470, .7), (532, 560, 665, 660, .8)]}
for name, panes in PANES.items():
    lum = np.asarray(Image.open(os.path.join(WORLD, f'T_{name}.jpg')).convert('L').resize((W, H), Image.LANCZOS), np.float32) / 255; out = np.zeros((H, W), np.float32)
    for l, t, r, b, k in panes:
        l, r = int(l / 700 * W), int(r / 700 * W); t, b = int(t / 700 * H), int(b / 700 * H); y = np.linspace(0, 1, b - t)[:, None]; out[t:b, l:r] = k * (.75 + .25 * (1 - np.abs(y * 2 - 1.1)))      # brighter towards the middle, like a lamp in the room
        out[t:b, l:r] *= .45 + .55 * np.clip(lum[t:b, l:r] / max(.05, np.percentile(lum[t:b, l:r], 80)), 0, 1)
    im = Image.fromarray((np.clip(out, 0, 1) * 255).astype(np.uint8)); im = Image.blend(im, im.filter(ImageFilter.GaussianBlur(5)), .35); im.save(os.path.join(WORLD, f'T_{name}_Lit.jpg'), quality=90); print(name, len(panes), 'panes')
