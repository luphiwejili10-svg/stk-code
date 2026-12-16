import math, sys
from PIL import Image, ImageDraw, ImageFont
OUT=sys.argv[1]
N=512; C=N/2; R=N*0.46
def font(sz):
    for p in ('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf','/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf'):
        try: return ImageFont.truetype(p,sz)
        except Exception: pass
    return ImageFont.load_default()
def pt(ang_deg, r):  # ang measured clockwise from "up"
    a=math.radians(ang_deg); return (C+r*math.sin(a), C-r*math.cos(a))
im=Image.new('RGBA',(N,N),(0,0,0,0)); d=ImageDraw.Draw(im)
d.ellipse((C-R-14,C-R-14,C+R+14,C+R+14),fill=(6,8,12,170))
# arc 0..8 : -135 .. +135 ; red zone 7..8
for i in range(0,271,2):
    ang=-135+i; rpm=i/270*8
    col=(235,235,240,255) if rpm<7 else (230,40,30,255)
    d.line([pt(ang,R-6),pt(ang,R+6)],fill=col,width=5)
for k in range(0,9):
    ang=-135+270*k/8; col=(255,255,255,255) if k<7 else (255,70,60,255)
    d.line([pt(ang,R-34),pt(ang,R+8)],fill=col,width=7)
    tx,ty=pt(ang,R-62); f=font(40); s=str(k)
    w,h=d.textbbox((0,0),s,font=f)[2:]
    d.text((tx-w/2,ty-h/2-4),s,font=f,fill=col)
for k in range(0,16):
    ang=-135+270*(k+0.5)/8*0.5*2/2 if False else -135+270*(k+0.5)/16*2
    if ang<=135: d.line([pt(ang,R-18),pt(ang,R+6)],fill=(200,200,205,255),width=3)
im.save(OUT+'/gt3_dial.png')
nd=Image.new('RGBA',(N,N),(0,0,0,0)); e=ImageDraw.Draw(nd)
e.polygon([(C-6,C+10),(C+6,C+10),(C+3,C-R+2),(C-3,C-R+2)],fill=(255,40,30,255))
e.ellipse((C-18,C-18,C+18,C+18),fill=(30,32,36,255),outline=(255,40,30,255),width=3)
nd.save(OUT+'/gt3_needle.png')
