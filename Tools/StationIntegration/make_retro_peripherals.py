"""Original low-poly late-1980s office peripherals, centimetres, no external assets."""
from pathlib import Path
import math
from PIL import Image,ImageDraw,ImageFont
OUT=Path(__file__).parent/'SourceArt/RetroDesk';OUT.mkdir(exist_ok=True)
class Mesh:
 def __init__(self):self.lines=[];self.n=0
 def surface(self,verts,faces,mat):
  self.lines.append('usemtl '+mat)
  self.lines += ['v %.5f %.5f %.5f'%tuple(v) for v in verts]
  self.lines += ['f '+' '.join(str(self.n+i+1) for i in face) for face in faces];self.n+=len(verts)
 def box(self,x,y,z,dx,dy,dz,mat,bevel=.12):
  v=[];r=min(bevel,dx*.1,dy*.1,dz*.3)
  for h,inset in [(0,r),(r,0),(dz-r,0),(dz,r)]:
   a=dx*.5-inset;b=dy*.5-inset
   v += [(x-a,y-b,z+h),(x+a,y-b,z+h),(x+a,y+b,z+h),(x-a,y+b,z+h)]
  f=[(3,2,1,0),(12,13,14,15)]
  for ring in range(3):
   for j in range(4):f.append((ring*4+j,ring*4+(j+1)%4,(ring+1)*4+(j+1)%4,(ring+1)*4+j))
  self.surface(v,f,mat)
 def cable(self,points,r=.12):
  v=[]
  for x,y,z in points:
   v += [(x,y+math.cos(a*math.tau/8)*r,z+math.sin(a*math.tau/8)*r) for a in range(8)]
  f=[]
  for i in range(len(points)-1):
   for j in range(8):f.append((i*8+j,i*8+(j+1)%8,(i+1)*8+(j+1)%8,(i+1)*8+j))
  self.surface(v,f,'Cable')
 def save(self,n): (OUT/(n+'.obj')).write_text('mtllib RetroDesk.mtl\n'+'\n'.join(self.lines),encoding='ascii')
atlas=Image.new('RGBA',(1024,512),(0,0,0,0));draw=ImageDraw.Draw(atlas);font=ImageFont.truetype('C:/Windows/Fonts/consola.ttf',28)
label_index=0
k=Mesh();k.box(0,0,0,17,43,2.4,'Ivory',.65);k.box(-.2,0,2.4,13.5,40.5,.2,'Dark',.1)
# Numeric keypad, function row and main alphanumeric group, with large space/enter keys.
for row in range(6):
 for col in range(20):
  if col==15 or (row==0 and col%5==4) or (row==5 and 3<=col<=9):continue
  x=5.7-row*2.15;y=-19+col*1.96
  k.box(x,y,2.55,1.85,1.72,.8,'Keys' if row not in [0,5] and col<14 else 'Modifier',.12)
  label=('F'+str(col+1)) if row==0 else ('1234567890-=<>789+' if row==1 else 'QWERTYUIOP[]EN456+' if row==2 else 'ASDFGHJKL;EN0123+' if row==3 else 'ZXCVBNM,./SH0123+' if row==4 else 'CTRL ALT SPACE ALT CTRL').split()[0]
  if row!=0:label=label[col%len(label)]
  cellx=(label_index%16)*64;celly=(label_index//16)*64
  draw.text((cellx+32,celly+32),label,font=font,fill=(28,26,22,255),anchor='mm')
  vs=[(x-.55,y-.55,3.356),(x-.55,y+.55,3.356),(x+.55,y+.55,3.356),(x+.55,y-.55,3.356)]
  k.lines += ['usemtl Labels']+['v %.5f %.5f %.5f'%v for v in vs]
  uv=[(cellx/1024,1-(celly+64)/512),((cellx+64)/1024,1-(celly+64)/512),((cellx+64)/1024,1-celly/512),(cellx/1024,1-celly/512)]
  k.lines += ['vt %.5f %.5f'%p for p in uv]
  k.lines.append('f '+' '.join('%d/%d'%(k.n+i+1,label_index*4+i+1) for i in range(4)));k.n+=4;label_index+=1
k.box(-5.05,-7.24,2.55,1.85,13.5,.8,'Keys',.15)
k.cable([(8,0,1.2),(10,0,1.2),(12,1,1),(14,2,.3)])
k.save('KeyboardRetro')
atlas.save(OUT/'KeyLabels.png')
m=Mesh();m.box(0,0,0,10.5,6.2,1.3,'Dark',.5);m.box(.3,0,1.1,10.2,6,1.7,'Ivory',.7)
m.box(3,-1.52,2.65,4.3,2.82,.5,'Keys',.2);m.box(3,1.52,2.65,4.3,2.82,.5,'Keys',.2)
m.cable([(5.6,0,1),(8,0,.6),(11,1,.2),(13,3,.2),(16,3,.2)])
m.save('MouseRetro')
e=Mesh();e.box(0,0,0,3.8,1.7,.75,'EraserPink',.25);e.box(.45,0,-.035,2.1,1.79,.82,'Sleeve',.10);e.save('Eraser')
print('Created original retro keyboard, two-button wired mouse, eraser')
(OUT/'RetroDesk.mtl').write_text(''.join('newmtl '+n+'\nKd '+c+'\n' for n,c in [('Ivory','.55 .50 .38'),('Keys','.7 .65 .52'),('Modifier','.3 .29 .23'),('Dark','.06 .055 .045'),('Cable','.025 .02 .015'),('Labels','.05 .04 .03'),('EraserPink','.65 .28 .25'),('Sleeve','.7 .65 .55')]))
