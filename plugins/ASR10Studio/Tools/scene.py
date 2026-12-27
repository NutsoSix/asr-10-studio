"""The instrument: every part with its place, in centimetres. scene.py <work dir> <fonts dir>: writes scene.txt and the printed panel (tex.raw)."""
import sys, math
from PIL import Image, ImageDraw, ImageFont
out=sys.argv[1]; F=sys.argv[2]
K=2.35; X0=-37.6; PZ,PY,TILT=16.2,1.9,8.0; S=40; TX0,TX1,TD=-53.4,53.4,20.6
objs=[]
def add(name,id,c,h,r,mat,kind='box',tilt=0,piv=(0,0)): objs.append((name,id,kind,*c,*h,r,tilt,*piv,mat))      # name id kind centre half-size radius tilt pivot material
def on(name,id,x,z,h,r,mat,lift=0,kind='box'): add(name,id,(x,PY+lift+h[1],PZ+z),h,r,mat,kind,TILT,(PY,PZ))
add('base',0,(0,-3.1,17.5),(54,1.7,19),0.5,'case'); add('lip',0,(0,-1.9,-1.0),(54,1.5,0.7),0.35,'case'); add('cheekR',0,(50.4,-0.6,7.7),(3.4,2.3,8.6),0.4,'case'); add('wheelbox',0,(-46.0,-0.6,7.7),(8.0,2.3,8.6),0.4,'case')
add('keybed',0,(4.7,-2.6,8),(42.4,0.6,8.2),0.05,'dark'); on('panel',0,0,10.3,(54,2.2,10.4),0.45,'panel',lift=-4.4); add('back',0,(0,-0.6,36.3),(54,3.6,0.8),0.4,'case'); add('glow',0,(4.7,0.35,15.95),(42.2,0.10,0.10),0.02,'glow')
wi=0
for n in range(36,97):
    pc=n%12; i=n-35
    if pc in(0,2,4,5,7,9,11): add('k%d'%n,i,(X0+(wi+0.5)*K,-1.0,7.6),(K/2-0.045,1.0,7.6),0.12,'white%d'%(wi%2),piv=(0,24)); wi+=1
    else: add('k%d'%n,i,(X0+wi*K+{1:-.14,3:.14,6:-.18,8:0,10:.18}[pc],0.25,10.45),(0.56,0.95,4.75),0.2,'black',piv=(0,26))
for j,x in enumerate((-48.6,-43.4)): add('well%d'%j,0,(x,1.55,7.0),(1.5,0.22,4.4),0.2,'dark'); add('wheel%d'%j,90+j,(x,0.2,7.0),(0.85,3.35,3.35),0.18,'wheel',kind='cyl')
for j,x in enumerate((-48.6,-43.4)): add('patch%d'%j,92+j,(x,1.95,13.6),(1.35,0.3,0.62),0.12,'led')
# the drive: a bay let into the panel, a slot, a flap and a button
on('bay',0,-44.4,11.6,(8.0,0.16,6.9),0.12,'case'); on('bayin',98,-44.4,11.6,(7.3,0.03,6.2),0.02,'dark',lift=0.30); on('drive',98,-44.4,11.4,(6.6,0.30,3.7),0.15,'case',lift=0.30); on('slot',98,-44.4,12.3,(5.6,0.03,0.62),0.02,'dark',lift=0.90); on('flap',98,-44.4,12.05,(5.4,0.05,0.24),0.03,'btn',lift=0.92); on('eject',98,-39.9,9.3,(1.0,0.25,0.42),0.1,'btnlite',lift=0.88); on('dled',98,-48.9,9.3,(0.45,0.12,0.18),0.05,'glow',lift=0.88)
def slider(name,id,x): on(name+'slot',id,x,10.0,(0.95,0.05,6.4),0.04,'dark')
slider('vol',95,-32.6); slider('data',96,-3.6)
def btn(name,id,x,z,w=0.95,d=0.55,mat='btn'): on(name,id,x,z,(w,0.28,d),0.12,mat)
rows=[['LOAD','COMMAND','EDIT'],['SAMPLE','CHOP','SEQ'],['SONG','EFFECTS','SLOW']]; pages=['ENV1','ENV2','ENV3','PITCH','FILTER','AMP','LFO','WAVE','MOD','LAYER']
for r in range(3):
    for c in range(3): btn(rows[r][c],110+r*3+c,-27.8+c*3.9,15.2-r*4.9,1.35,.62)
def key(n): return (-14.9+((n-1)%3)*3.3,4.2+((n-1)//3)*3.9+3.9) if n else (-11.6,4.2)
for n in range(10): btn('D%d'%n,120+n,*key(n),1.05,.55)
btn('UP',130,4.0,15.0); btn('DOWN',131,4.0,10.2); btn('LEFT',132,1.5,12.6); btn('RIGHT',133,6.5,12.6); btn('UNDO',134,2.2,4.8,1.25,.6); btn('HEAR',135,6.0,4.8,1.25,.6)
vfd=(19.4,13.7,9.6,3.3); on('vfdrim',97,vfd[0],vfd[1],(vfd[2]+.5,0.22,vfd[3]+.45),0.15,'black'); on('vfd',97,vfd[0],vfd[1],(vfd[2],0.02,vfd[3]),0.01,'vfd',lift=0.44)
for i in range(8): btn('T%d'%(i+1),140+i,10.9+i*2.43,5.4,0.95,0.75,'btnlite')
btn('REC',150,33.4,4.6,1.5,.75,'btnred'); btn('STOP',151,37.8,4.6,1.5,.75); btn('PLAY',152,43.4,4.6,2.6,.85,'btngreen')
with open(out+'/scene.txt','w') as f:
    for o in objs: f.write(' '.join(str(x) for x in o)+'\n')
# ---- print ----
W,H=int((TX1-TX0)*S),int(TD*S); im=Image.new('RGBA',(W,H),(0,0,0,0)); d=ImageDraw.Draw(im)
P=lambda x,z:((x-TX0)*S,(TD-z)*S); fb=F+'/ChakraPetch-Bold.ttf'; fs=F+'/ChakraPetch-SemiBold.ttf'; sym='C:/Windows/Fonts/seguisym.ttf'; CY=(150,205,215,255); GR=(150,156,160,255)
def T(x,z,s,size,font=fs,col=(214,218,220,255),a='mm'): d.text(P(x,z),s,font=ImageFont.truetype(font,int(size*S)),fill=col,anchor=a)
T(-32.6,18.2,'VOLUME',1.0); T(-3.6,18.2,'DATA',1.0)
for r in range(3):
    for c in range(3): T(-27.8+c*3.9,17.2-r*4.9,rows[r][c],.80)
d.line([P(-29.4,3.4),P(-18.4,3.4)],fill=(214,90,170,255),width=5)
for n in range(10):
    x,z=key(n); T(x,z+1.75,str(n),1.35)
T(4.0,17.1,'▲',.9,sym); T(4.0,8.4,'▼',.9,sym); T(-.2,12.6,'◀',.8,sym); T(8.2,12.6,'▶',.8,sym); T(2.2,6.6,'UNDO',.95); T(6.0,6.6,'HEAR',.95)
for i in range(8): T(10.9+i*2.43,3.6,str(i+1),1.1)
T(19.4,7.6,'INSTRUMENT  •  SEQUENCE  TRACKS',.9,col=GR); d.line([P(9.8,2.5),P(29.0,2.5)],fill=(60,190,205,255),width=5)
for x,s in((33.4,'RECORD'),(37.8,'STOP'),(43.4,'PLAY')): T(x,6.7,s,.95)
x,y=P(35.6,18.3); w=11.6*S; d.rounded_rectangle((x,y-1.0*S,x+w,y+1.0*S),14,outline=(220,224,226,255),width=8); T(41.4,18.25,'ENSONIQ',1.85,fb)
# the coloured waves behind the name
def wave(col,a,ph,z0,wd):
    pts=[P(33.0+i*.1,z0+a*math.sin(i*.034+ph)*(.35+.65*math.sin(min(1,i/170)*math.pi))) for i in range(181)]; d.line(pts,fill=col,width=wd,joint='curve')
for j in range(4): wave((40,170-j*18,190,255),1.5-.28*j,.4+j*.10,12.6,5)
for j in range(4): wave((150,60+j*8,190-j*14,255),1.5-.28*j,2.5+j*.10,12.4,5)
it='C:/Windows/Fonts/timesbd.ttf'
for x,c,q in((36.0,'A',(232,170,70,255)),(40.6,'S',(226,142,62,255)),(45.2,'R',(214,112,60,255))): T(x,12.7,c,5.2,it,q)
T(49.3,14.2,'10',2.7,it,(232,170,70,255)); T(41.6,8.6,'Advanced Sampling Recorder',1.12)
im.save(out+'/tex.png'); open(out+'/tex.raw','wb').write(im.tobytes()); print(W,H,len(objs))
