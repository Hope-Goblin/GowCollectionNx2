# finish.py <folder with 10.ppm 11.ppm 20.ppm 21.ppm>: the pictures as JPEG and the two icons
import sys, os, cv2, numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
t, here = sys.argv[1], os.path.dirname(os.path.abspath(__file__))
for n in ("10", "11", "20", "21"):
    cv2.imwrite(f"{here}/scene{n}.jpg", cv2.imread(f"{t}/{n}.ppm"), [cv2.IMWRITE_JPEG_QUALITY, 92])
box = {1: (700, 20, 1540, 860), 2: (650, 60, 1500, 910)}
for g in (1, 2):
    im = Image.open(f"{t}/{g}{g - 1}.ppm").crop(box[g]).resize((1024, 1024), Image.LANCZOS).convert("RGB")
    d = np.linspace(0, 1, 1024)[:, None, None]
    im = Image.fromarray((np.asarray(im) * (1 - 0.72 * np.clip((d - 0.52) / 0.40, 0, 1))).astype(np.uint8))
    f = ImageFont.truetype(f"{here}/../fonts/Cinzel-Bold.ttf", 270)
    text = "I" * g
    mask = Image.new("L", im.size); ImageDraw.Draw(mask).text((512, 800), text, font=f, fill=255, anchor="mm")
    im.paste((0, 0, 0), (8, 12), mask.filter(ImageFilter.GaussianBlur(10)))
    k = np.clip((np.arange(1024) - 690) / 220, 0, 1)[:, None, None]
    top, bot = ((255, 224, 170), (176, 60, 28)) if g == 1 else ((255, 240, 196), (190, 128, 44))
    gold = np.broadcast_to(np.array(top) * (1 - k) + np.array(bot) * k, (1024, 1024, 3)).astype(np.uint8)
    im.paste(Image.fromarray(gold), (0, 0), mask)
    dr, c = ImageDraw.Draw(im), (150, 96, 48) if g == 1 else (170, 134, 70)
    dr.rectangle((14, 14, 1009, 1009), outline=c, width=10); dr.rectangle((38, 38, 985, 985), outline=c, width=3)
    im.resize((256, 256), Image.LANCZOS).save(f"{here}/icon{g}.jpg", quality=93, subsampling=0)
