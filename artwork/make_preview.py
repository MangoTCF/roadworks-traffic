# SPDX-License-Identifier: GPL-3.0-only
# Original schematic artwork for Roadworks Traffic. No game assets are used.
from pathlib import Path
import sys
from PIL import Image, ImageDraw, ImageFont

SCALE = 3
im = Image.new('RGB', (1024*SCALE, 1024*SCALE), '#eee9de')
d = ImageDraw.Draw(im)
INK, RED, CREAM, YELLOW = '#202b30', '#a82d24', '#eee9de', '#e4b754'
FONT = Path('C:/Windows/Fonts/bahnschrift.ttf')

def box(coords, color, radius=0):
    coords = tuple(round(c*SCALE) for c in coords)
    if radius:
        d.rounded_rectangle(coords, radius=radius*SCALE, fill=color)
    else:
        d.rectangle(coords, fill=color)

def poly(points, color):
    d.polygon([(x*SCALE,y*SCALE) for x,y in points], fill=color)

def circle(coords, color):
    d.ellipse(tuple(round(c*SCALE) for c in coords), fill=color)

def line(points, color, width):
    d.line([(x*SCALE,y*SCALE) for x,y in points], fill=color, width=width*SCALE)

def text(x,y,value,size,color=INK):
    f = ImageFont.truetype(str(FONT),size*SCALE) if FONT.exists() else ImageFont.load_default(size=size*SCALE)
    d.text((x*SCALE,y*SCALE),value,font=f,fill=color,anchor='lt')

def cone(x,y,k=1):
    poly([(x,y-57*k),(x-22*k,y),(x+22*k,y)],RED)
    poly([(x-8*k,y-36*k),(x+8*k,y-36*k),(x+13*k,y-24*k),(x-13*k,y-24*k)],CREAM)
    box((x-30*k,y,x+30*k,y+7*k),INK)

box((0,0,1024,286),RED)
text(48,38,'KEEP YOUR REPUBLIC MOVING',26,CREAM)
text(44,90,'ROADWORKS',91,CREAM)
text(48,184,'TRAFFIC',78,CREAM)
text(52,313,'ROADS UNDER CONSTRUCTION',30)

# A construction lane above a usable lane, with a bus and a speed sign.
box((0,370,1024,558),INK)
for x in range(0,1024,88):
    box((x,456,x+44,460),CREAM)
for x in (100,240,380,520,660):
    cone(x,426,0.7)
box((68,478,252,532),YELLOW,8)
for x in (84,127,170,213):
    box((x,487,x+26,508),INK,2)
circle((94,520,116,542),INK)
circle((207,520,229,542),INK)
poly([(384,495),(574,495),(574,477),(615,506),(574,535),(574,517),(384,517)],CREAM)
circle((799,358,969,528),RED)
circle((812,371,956,515),CREAM)
text(843,390,'20',72)
text(848,471,'km/h',25)

text(52,606,'FOOTPATHS UNDER CONSTRUCTION',30)
box((0,665,1024,831),'#987650')
for x in range(30,790,94):
    line([(x,690),(x+43,690)],'#b8956d',5)
    line([(x+32,803),(x+75,803)],'#b8956d',4)
cone(595,747,0.9)
cone(707,747,0.9)

# Walking symbol and direction arrow.
circle((133,675,164,706),CREAM)
line([(148,718),(140,753),(169,784),(166,816)],CREAM,13)
line([(141,750),(114,780),(90,805)],CREAM,13)
line([(148,722),(179,743),(199,743)],CREAM,10)
line([(146,722),(122,739),(108,760)],CREAM,10)
poly([(276,750),(439,750),(439,732),(480,761),(439,790),(439,772),(276,772)],CREAM)
circle((799,652,969,822),INK)
circle((811,664,957,810),CREAM)
text(818,692,'50%',61)
text(834,761,'WALKING',18)

box((0,868,1024,1024),INK)
text(51,894,'CONSTRUCTION CONTINUES.',36,CREAM)
text(52,956,'TesmioLoader plugin  /  WRSR 1.1.1.9',25,YELLOW)

im = im.resize((1024,1024),Image.Resampling.LANCZOS)
output = Path(sys.argv[1]) if len(sys.argv)>1 else Path('previewimage.png')
output.parent.mkdir(parents=True,exist_ok=True)
im.save(output,optimize=True)
print(f'{output}: {output.stat().st_size} bytes, 1024 x 1024')
