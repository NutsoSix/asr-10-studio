"""Icon: the instrument's name on its panel, in the gold frame. icon.py <plugin dir> <work dir with tex.png>"""
import sys
from PIL import Image,ImageDraw,ImageFilter
P,A=sys.argv[1:3]; f=Image.open(P+'/Assets/ui/face.jpg').convert('RGB'); n=1024
im=Image.new('RGB',(n,n)); d=ImageDraw.Draw(im)
for y in range(n): v=y/n; d.line((0,y,n,y),fill=(int(52-26*v),int(57-28*v),int(70-34*v)))
t=Image.open(A+'/tex.png'); logo=t.crop((3400,0,4272,520)); k=880/logo.width; logo=logo.resize((880,int(logo.height*k)),Image.LANCZOS); s=Image.new('RGBA',logo.size,(0,0,0,255)); s.putalpha(logo.getchannel('A')); s=s.filter(ImageFilter.GaussianBlur(7)); im.paste(s,(80,66),s); im.paste(logo,(72,54),logo)
keys=f.crop((980,1290,1700,1540)).resize((n,356),Image.LANCZOS); im.paste(keys,(0,650)); d.rectangle((0,640,n,654),fill=(80,235,250))
o=Image.new('RGBA',(n,n),(0,0,0,0)); m=Image.new('L',(n,n),0); ImageDraw.Draw(m).rounded_rectangle((24,24,1000,1000),150,fill=255); g=Image.new('RGB',(n,n),(214,164,84)); o.paste(g,(0,0),m); m=Image.new('L',(n,n),0); ImageDraw.Draw(m).rounded_rectangle((52,52,972,972),126,fill=255); o.paste(im,(0,0),m)
o=o.resize((512,512),Image.LANCZOS); o.save(P+'/Assets/icon.png'); o.save(P+'/Assets/icon.ico',sizes=[(q,q) for q in(16,24,32,48,64,128,256)])
