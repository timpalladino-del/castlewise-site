"""One picture of several:  sheet.py <out.jpg> <width of each> <per row> <picture> ..."""
import sys
from PIL import Image
w, n = int(sys.argv[2]), int(sys.argv[3]); ims = [Image.open(f).convert('RGB') for f in sorted(sys.argv[4:])]; ims = [i.resize((w, round(i.height * w / i.width)), Image.LANCZOS) for i in ims]; h = ims[0].height
S = Image.new('RGB', (w * min(n, len(ims)), h * -(-len(ims) // n))); [S.paste(im, (i % n * w, i // n * h)) for i, im in enumerate(ims)]; S.save(sys.argv[1], quality=90)
