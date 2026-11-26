"""Bake HwyDrift's collision splines and indexed pixel artwork."""
from math import dist, hypot, ceil
from pathlib import Path
from random import Random
from PIL import Image, ImageDraw

DEST = Path(__file__).resolve().parents[1] / 'src/games/hwydrift'
START = (85, 113)
# Each cubic continues from the previous endpoint, in race order.
CURVES = [
    ((120, 113), (169, 113), (192, 113)),
    ((213, 113), (222, 103), (222, 84)),
    ((222, 62), (225, 36), (206, 33)),
    ((184, 28), (177, 37), (168, 53)),
    ((161, 68), (157, 81), (145, 81)),
    ((131, 81), (127, 67), (121, 51)),
    ((112, 30), (98, 33), (77, 33)),
    ((52, 33), (27, 32), (20, 48)),
    ((12, 68), (24, 78), (43, 79)),
    ((58, 80), (65, 82), (65, 95)),
    ((65, 107), (71, 113), START),
]
PALETTE = ['16272e','233a3b','365348','52745b','86a470','26343c','43505a','55616a',
           '72948c','b3c8ac','f5e8bd','b45538','ee9352','205467','397b84','78b8ac']


def course(start=START, curves=CURVES, spacing=4):
    points = [start]
    for c1, c2, end in curves:
        start = points[-1]
        n = ceil((dist(start, c1) + dist(c1, c2) + dist(c2, end)) / spacing)
        for i in range(1, n + 1):
            t = i / n
            u = 1 - t
            points.append(tuple(u**3*a + 3*u*u*t*b + 3*u*t*t*c + t**3*d
                                for a,b,c,d in zip(start,c1,c2,end)))
    return points


def artwork(points):
    rng = Random(431)
    im = Image.new('P', (240, 135), 2)
    d = ImageDraw.Draw(im)
    # Printed model railway scenery: grass tufts, a millrace and a timber wharf.
    for _ in range(880):
        x, y = rng.randrange(240), rng.randrange(135)
        d.line((x,y,x+rng.randrange(1,4),y), fill=rng.choice([1,3,3]))
    d.polygon([(0,88),(32,90),(44,100),(48,114),(64,135),(0,135)], fill=8)
    d.polygon([(0,90),(31,92),(42,101),(46,115),(62,135),(0,135)], fill=13)
    for _ in range(110):
        x,y=rng.randrange(57),rng.randrange(90,135)
        if im.getpixel((x,y))==13:
            d.line((x,y,x+rng.randrange(2,6),y),fill=rng.choice([14,14,15]))
    for x,y in [(8,104),(24,112)]:
        d.rectangle((x,y,x+4,y+13),fill=0)
        d.rectangle((x,y,x+3,y+11),fill=12)
    for y in range(99,110,2):
        d.line((0,y,29,y+4),fill=11 if y%4==1 else 12)
    # Sawtooth mill roof, vents, and tanks inside the western infield.
    d.rectangle((51,48,100,66),fill=1)
    for x in (49,64,79):
        d.rectangle((x,46,x+14,62),fill=11)
        d.polygon([(x,46),(x+12,43),(x+12,54),(x,57)], fill=12)
        d.line((x,46,x+12,43),fill=10)
        for i in (2,6,10): d.line((x+i,48,x+i,53),fill=11)
        d.rectangle((x+2,59,x+5,60), fill=0)
    for x,y in [(101,54),(106,64)]:
        d.rectangle((x-4,y-2,x+4,y+3),fill=5)
        d.ellipse((x-4,y-5,x+4,y+1),fill=9,outline=8)
    for x,y in [(192,60),(201,70),(185,83),(201,91),(94,86),(83,76),(8,17),(230,125)]:
        d.ellipse((x-5,y-2,x+7,y+6),fill=1)
        d.ellipse((x-5,y-5,x+5,y+4),fill=3)
        d.line((x-3,y-3,x+1,y-4),fill=4)
    # Loading crane in the eastern yard: ballast, gantry, cable and hook.
    d.rectangle((179,89,191,94),fill=1)
    d.rectangle((178,86,190,91),fill=5)
    d.line((181,88,183,71,187,88),fill=12,width=2)
    d.line((182,73,198,62,200,63,183,77),fill=11,width=2)
    d.line((182,72,198,62),fill=12)
    d.line((198,64,198,73,196,73),fill=9)
    d.rectangle((181,72,185,76),fill=12)
    d.point((184,73),fill=13)

    # Scenery follows the expanded centreline; paint the road at world resolution.
    im=im.resize((600,338),Image.Resampling.NEAREST)
    d=ImageDraw.Draw(im)
    for _ in range(2700):
        x,y=rng.randrange(600),rng.randrange(338)
        if im.getpixel((x,y))==2:
            d.line((x,y,x+2,y-1),fill=rng.choice([1,3,3]))
    return paint_road(im, points, [17.4]*len(points))


def paint_road(im, points, widths):
    d = ImageDraw.Draw(im)
    best=[float('inf')]*(im.width*im.height)
    at=0
    for (ax,ay),(bx,by),wa,wb in zip(points,points[1:],widths,widths[1:]):
        dx,dy=bx-ax,by-ay
        length=hypot(dx,dy)
        reach=ceil(max(wa,wb)+3.6)
        for y in range(max(0,int(min(ay,by))-reach),min(im.height,int(max(ay,by))+reach+1)):
            for x in range(max(0,int(min(ax,bx))-reach),min(im.width,int(max(ax,bx))+reach+1)):
                t=max(0,min(1,((x-ax)*dx+(y-ay)*dy)/length**2))
                r=(x-ax-t*dx)**2+(y-ay-t*dy)**2
                i=y*im.width+x
                width=wa+t*(wb-wa)
                if r>=best[i] or r>=(width+3.6)**2: continue
                best[i]=r
                along=at+t*length
                if r<(width-2)**2:
                    color=6
                    if r<.65**2 and int(along)%28<8: color=8
                    elif ((x*1877+y*991+x*y)%139)==0: color=7
                elif r<width**2: color=10 if int(along/7)%2 else 11
                elif r<(width+1.1)**2: color=5
                elif r<(width+2)**2: color=8
                else: color=1
                im.putpixel((x,y),color)
        at+=length
    x0,y0=map(round,points[0])
    edge=int(widths[0]-2)
    for y in range(y0-edge,y0+edge+1):
        for x in range(x0-2,x0+4):
            d.point((x,y), fill=10 if ((x-x0+2)//3+(y-y0+15)//3)%2 else 5)
    for lane in (-7,7):
        d.line((x0-15,y0+lane-3,x0-15,y0+lane+3,x0-9,y0+lane+3),fill=9)
    for x in (x0+33,x0+39):
        d.line((x,y0-4,x+4,y0,x,y0+4),fill=9,width=2)
    d.rectangle((x0-2,y0-edge-16,x0,y0-edge-5),fill=5)
    d.polygon([(x0-2,y0-edge-17),(x0+10,y0-edge-17),(x0+6,y0-edge-12),(x0-2,y0-edge-12)],fill=12)
    return im


def table(name, data):
    rows=[','.join(f'0x{x:02x}' for x in data[i:i+24]) for i in range(0,len(data),24)]
    return 'constexpr uint8_t '+name+'[] = {\n'+',\n'.join(rows)+'\n};\n'


def packed(im):
    p=im.tobytes()
    return [(a<<4)|b for a,b in zip(p[::2],p[1::2])]


COAST_START = (505, 433)
COAST_LIGHT = (925, 240)
COAST_CURVES = [
    ((525,433),(539,433),(551,433)),   # run-up to the dock esses
    ((587,433),(584,341),(635,341)),
    ((674,341),(674,406),(723,406)),
    ((764,406),(788,403),(813,382)),
    ((914,296),(919,139),(805,93)),    # lighthouse sweeper
    ((720,59),(689,70),(634,108)),
    ((551,166),(504,173),(440,115)),   # diagonal across the tidal basin
    ((397,76),(369,72),(325,72)),
    ((305,72),(279,72),(259,72)),      # narrow sea wall
    ((179,72),(161,109),(151,164)),
    ((140,226),(57,228),(57,311)),     # final salt-pan bend
    ((57,380),(96,433),(155,433)),
    ((255,433),(393,433),COAST_START),  # wide sprint all the way to the line
]
COAST_PALETTE = ['173942','39656a','387e86','66a9a7','a7d5c4','344653','556470','677982',
                 '90aba9','c0cdc0','fff0c9','b64d42','ee9259','459295','6dbbb4','d2dcc1']


def coast_art(points, widths):
    rng = Random(1914)
    im = Image.new('P',(944,500),2)
    d = ImageDraw.Draw(im)
    # Shoals and sand bars under the causeway, salt evaporators in the protected basin.
    for box in [(-90,95,490,538), (575,120,891,382), (76,25,505,305)]:
        d.ellipse(box,fill=13)
    d.polygon([(31,306),(91,204),(176,88),(264,42),(453,41),(519,112),
               (445,228),(323,287),(271,378),(157,445),(75,411)],fill=4)
    for row in range(4):
        for col in range(4):
            x=161+col*66-row*15
            y=108+row*48
            d.polygon([(x,y),(x+60,y),(x+48,y+40),(x-12,y+40)],fill=9,outline=15)
            d.polygon([(x+3,y+3),(x+55,y+3),(x+44,y+36),(x-7,y+36)],
                      fill=[13,14,3][(row+col)%3])
            d.line((x-6,y+35,x+44,y+35,x+54,y+5),fill=4,width=2)
    for _ in range(3700):
        x,y=rng.randrange(im.width-12),rng.randrange(im.height-2)
        if im.getpixel((x,y)) in (2,13):
            d.line((x,y+1,x+3,y+1,x+5,y,x+rng.randrange(6,12),y),fill=rng.choice([3,13,14]))
    # Timber wharf, cleats, and small moored fishing boats.
    d.rectangle((349,400,555,477),fill=5)
    d.rectangle((346,397,552,474),fill=12)
    for x in range(347,552,7):
        d.line((x,398,x,473),fill=11)
    for x in range(354,550,44):
        d.rectangle((x,469,x+4,477),fill=5)
        d.line((x,469,x+3,469),fill=10)
        d.line((x,476,x+5,486),fill=9)
        d.polygon([(x-7,484),(x+9,484),(x+16,489),(x+9,494),(x-7,494)],fill=10,outline=5)
        d.rectangle((x-3,486,x+4,491),fill=11)
    # Granite blocks protect the narrow breakwater. Pairs of channel markers lead out to sea.
    for side in (-1,1):
        for x in range(260,326,6):
            y=72+side*rng.randrange(17,23)
            d.polygon([(x-4,y),(x-1,y-4),(x+4,y-2),(x+5,y+2),(x,y+5)],fill=8,outline=1)
        for x,y in [(438,455),(561,456),(630,112),(542,109),(734,365)]:
            bx,by=x+(side+1)*6,y+(side+1)*3
            d.ellipse((bx-3,by,bx+5,by+4),fill=1)
            d.polygon([(bx-3,by+1),(bx,by-7),(bx+3,by+1)],fill=11 if side<0 else 10)
            d.line((bx-2,by-1,bx+1,by-1),fill=10 if side<0 else 11)
    # Only the islet, ground shadow and circular foundation belong to the rotating atlas.
    x,y=COAST_LIGHT
    d.ellipse((x-29,y-20,x+30,y+29),fill=3)
    d.polygon([(x-24,y-5),(x-9,y-18),(x+15,y-14),(x+26,y+9),(x+4,y+22),(x-20,y+15)],fill=9)
    d.polygon([(x-8,y),(x+6,y-4),(x+23,y+11),(x+13,y+16)],fill=8)
    d.ellipse((x-10,y-7,x+10,y+7),fill=8,outline=5)
    return paint_road(im.resize((1024,548),Image.Resampling.NEAREST), points, widths)


def write_scene(filename, scene, hex_colors, palette_name, pixels_name, landmarks=''):
    colors=[tuple(bytes.fromhex(color)) for color in hex_colors]
    palette=', '.join(f'0x{((r>>3)<<11)|((g>>2)<<5)|(b>>3):04x}' for r,g,b in colors)
    (DEST/filename).write_text('// Generated by tools/hwydrift_assets.py\n' +
        landmarks+f'constexpr uint16_t {palette_name}[] = {{'+palette+'};\n'+table(pixels_name,packed(scene)))


def main():
    points=[(x*2.5,y*2.5) for x,y in course()]
    (DEST/'course_data.inc').write_text('// Generated by tools/hwydrift_assets.py\n' +
        '\n'.join(f'    {{{{{x:.3f}f, {y:.3f}f}}, 17.4f}},' for x,y in points)+'\n')
    write_scene('sprite_data.inc', artwork(points), PALETTE, 'palette', 'mapPixels')
    points=[(x*1024/944,y*548/500) for x,y in course(COAST_START,COAST_CURVES,10)]
    lengths=[0.]
    for a,b in zip(points,points[1:]):
        lengths.append(lengths[-1]+dist(a,b))
    # Half-width keyed by lap distance, smoothly tapered through each transition.
    keys=[(0,26),(.035,24),(.10,22),(.16,25),(.24,31),(.34,29),(.48,23),
          (.55,21),(.59,18),(.64,18),(.72,22),(.80,25),(.84,27),(.97,27),(1,26)]
    widths=[]
    for at in lengths:
        fraction=at/lengths[-1]
        for (a,wa),(b,wb) in zip(keys,keys[1:]):
            if fraction<=b:
                t=(fraction-a)/(b-a)
                widths.append(wa+(wb-wa)*t*t*(3-2*t))
                break
    (DEST/'coast_course.inc').write_text('// Generated by tools/hwydrift_assets.py\n' +
        '\n'.join(f'    {{{{{x:.3f}f, {y:.3f}f}}, {w:.3f}f}},'
                  for (x,y),w in zip(points,widths))+'\n')
    x,y=COAST_LIGHT
    write_scene('coast_map.inc', coast_art(points,widths), COAST_PALETTE, 'coastPalette','coastPixels',
                f'constexpr Vec lighthouseBase = {{{x*1024/944:.3f}f, {y*548/500:.3f}f}};\n')


if __name__=='__main__':
    main()

