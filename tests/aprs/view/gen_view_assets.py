"""Generate the compact GeoNav dial from the original GeoNav geometry."""
from pathlib import Path
import sys,math
here=Path(__file__).resolve().parent
apps=here.parent/'tree/App/apps'
if len(sys.argv)>1:apps=Path(sys.argv[1])
sys.path[:0]=[str(apps/'geonav'),str(apps)]
import gen_assets as geo
p=set();cx=17;cy=14;r=17
geo.circle(p,cx,cy,r)
ring=set(p)
for k in range(0,360,30):
    x,y=geo.polar(cx,cy,r,k)
    start=min(ring,key=lambda q:(q[0]-x)**2+(q[1]-y)**2)
    geo.segment(p,*start,*geo.polar(cx,cy,r-(2 if k%90==0 else 1),k))
for k,ch in ((0,'N'),(90,'E'),(180,'S'),(270,'W')):
    x,y=geo.polar(cx,cy,r-7,k)
    geo.tiny(p,ch,x-1,y-2)
for dy in range(3):p.update((x,dy) for x in range(cx-dy//2,cx+dy//2+1))
geo.circle(p,cx,cy,6,dotted=True)
assert all(0<=x<35 and 0<=y<29 for x,y in p)
dial=geo.pages(p,35,4)
cos=[round(math.cos(math.radians(i))*1000) for i in range(91)]
def arr(name,typ,v,n):
    return f'static const {typ} {name}[{len(v)}] FW_ASSET = {{\n'+''.join('    '+','.join(str(j) for j in v[i:i+n])+',\n' for i in range(0,len(v),n))+'};\n'
(here/'aprs_view_assets.h').write_text('/* Generated from GeoNav; north-up, 5:6 pixel geometry. */\n'+arr('view_dial','uint8_t',dial,16)+arr('view_cos','uint16_t',cos,12))
print(f'Dial {len(dial)} bytes; cosine {2*len(cos)} bytes')
