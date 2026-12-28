# mkfont.py: Nunito (OFL) desenhada em 4 bits por ponto para dentro do codigo -> dsmenu_font.h
from PIL import Image,ImageDraw,ImageFont
CH=[c for c in range(0x20,0x7f)]+[c for c in range(0xa0,0x100)]+[0x2026]
out=['/* made by mkfont.py: Nunito 600 and 800, (c) 2014 The Nunito Project Authors, SIL Open Font License 1.1.','   4 bits per pixel, 2 pixels per byte; glyph = offset, w, h, left, top (from the top of the line), advance (1/16) */',
 'typedef struct { unsigned int off; unsigned char w, h; signed char l, t; unsigned short adv; } dsm_glyph;']
for nm,ttf,sz in (('s','N600.ttf',16),('m','N600.ttf',20),('b','N800.ttf',20)):
    f=ImageFont.truetype(ttf,sz,layout_engine=ImageFont.Layout.BASIC); asc,desc=f.getmetrics(); data=bytearray(); g=[]
    for c in CH:
        s=chr(c); x0,y0,x1,y1=f.getbbox(s); w,h=max(0,x1-x0),max(0,y1-y0)
        im=Image.new('L',(max(w,1),max(h,1)),0); ImageDraw.Draw(im).text((-x0,-y0),s,font=f,fill=255)
        px=list(im.getdata()) if w and h else []; off=len(data)
        if c in (0x20,0xa0): w=h=0; px=[]
        px=[(p*15+127)//255 for p in px]
        for y in range(h):
            row=px[y*w:(y+1)*w]+[0]*(w&1)
            for i in range(0,len(row),2): data.append(row[i]|row[i+1]<<4)
        g.append('{%d,%d,%d,%d,%d,%d}'%(off,w,h,x0,y0,round(f.getlength(s)*16)))
    out.append('static const unsigned char dsm_%s_px[%d] = {%s};'%(nm,len(data),','.join(map(str,data))))
    out.append('static const dsm_glyph dsm_%s_g[%d] = {%s};'%(nm,len(g),','.join(g)))
    out.append('#define DSM_%s_H %d'%(nm.upper(),asc+desc)); print(nm,len(data),asc,desc)
open('dsmenu_font.h','w').write('\n'.join(out)+'\n')
