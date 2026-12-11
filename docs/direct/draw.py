from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
from functools import lru_cache
import csv,string
O=Path(__file__).parent;cols=string.ascii_uppercase[:18]; pages=[]
# module index 0 PSU, 1 buck, 2 C3, 3 buffer, 4 EC11, 5 fan
N=[('12V','#b5422c',[(0,'+12V','B5'),(1,'IN+','D5'),(5,'2 · +12V','P5')]),('电源地','#344957',[(0,'0V','B4'),(1,'IN−','D4'),(5,'1 · GND','P4')]),('3V3','#ac6800',[(1,'OUT+','D1'),(2,'V3','F1')]),('逻辑地','#344957',[(1,'OUT−','D2'),(2,'GD','F2'),(4,'C + SW另一端','N2')]),('直连参考','#b83232',[(2,'GPIO0','F7'),(5,'4 · PWM','P7')]),('旋钮 A','#08745e',[(2,'GPIO4','F8'),(4,'A','N8')]),('旋钮 B','#206395',[(2,'GPIO7','F9'),(4,'B','N9')]),('按键','#ad3462',[(2,'GPIO3','F10'),(4,'SW','N10')])]; NC='P6'; modules=['隔离电源','降压 buck','C3 OLED','','EC11','J1 风扇座']; endpoints={}; wires=[]
for n,c,terms in N:
 for i,k,h in terms:
  assert h not in endpoints and h[0] in cols and 1<=int(h[1:])<=10; endpoints[h]=n
 for (_,_,a),(_,_,b) in zip(terms,terms[1:]):assert a[1:]==b[1:] and a[0]<b[0];wires.append((n,a,b))
assert NC not in endpoints and len({0,4,7,3,5,6})==6
@lru_cache(None)
def font(n):return ImageFont.truetype('/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc',n)
def T(x,y,s,n=25,c='#183c49',a='lm'):d.text((x,y),s,fill=c,font=font(n),anchor=a)
def page(h,s):
 global im,d
 im=Image.new('RGB',(1660,1080),'#fcfcfa');d=ImageDraw.Draw(im);T(55,64,h,47);T(56,141,s,25);d.line((55,188,1600,188),fill='#aabebe',width=2)
def save(fn):im.save(O/(fn+'.png'));pages.append(im.copy())
def wire(a,b,c,opt):
 if not opt:d.line([a,b],fill=c,width=4);return
 x0,x1=sorted([a[0],b[0]]);y=a[1];
 for x in range(x0,x1,24):d.line((x,y,min(x+12,x1),y),fill=c,width=3)
page('01   原理图  /  无驱动级直连参考','本次样机复测开路 2.6V，用户确认直连测试通过；红色实线为 PWM，切勿与反相驱动版混用。');xs=[315,535,755,975,1195,1430]
for x,m in zip(xs,modules):T(x,238,m,26,a='mm')
for j,(n,c,terms) in enumerate(N):
 y=305+j*64;T(58,y,n,25,c);wire((xs[terms[0][0]],y),(xs[terms[-1][0]],y),c,False)
 for i,k,h in terms:
  x=xs[i];d.rounded_rectangle((x-90,y-21,x+90,y+21),9,fill='#f4f7f6',outline=c,width=2);T(x,y,k,21,'#183c49','mm')
for i,s in enumerate(['buck 按非隔离、IN− 与 OUT− 内部共地设计；风扇电流走电源地，不经 C3。J1-3 TACH 悬空。','直连参考：GPIO0 → J1-4，无电阻、无三极管。仅限已确认电平、复位及掉电条件均兼容的风扇。','EC11 用内部上拉，按键另一脚和 C 在旋钮端并接地。OLED 已在 C3 板上，不引线；文字方向以点亮显示为准。','V3 仅在板型允许 3.3V 外供、已实测 buck 为 3.3V 后接；USB 和外部电源互斥。未确认时勿通电。']):T(55,893+i*45,s,22)
save('02-schematic')
page('02   18 × 10 孔单面板  /  焊锡面镜像','从背面看：R 列在左，A 列在右，第 1 行仍在上。圆点为焊点，直线用绝缘线；经过的空孔不焊。');
def xy(h):return 100+(17-cols.index(h[0]))*47,335+(int(h[1:])-1)*54
d.rounded_rectangle((72,304,926,852),10,fill='#f6f0dc',outline='#9b947c',width=2)
for l in cols:T(xy(l+'1')[0],272,l,22,a='mm')
for row in range(1,11):
 T(40,xy('A'+str(row))[1],str(row),19,a='mm');
 for l in cols:
  x,y=xy(l+str(row));d.ellipse((x-4,y-4,x+4,y+4),outline='#a69d89')
x,y=xy('P4');X,Y=xy('P7');d.rounded_rectangle((x-15,y-20,X+15,Y+20),8,outline='#789ca7',width=3)
for n,c,terms in N:
 for (_,_,a),(_,_,b) in zip(terms,terms[1:]):wire(xy(a),xy(b),c,False)
 for _,_,h in terms:
  x,y=xy(h);d.ellipse((x-7,y-7,x+7,y+7),fill='white',outline=c,width=3)
x,y=xy(NC);T(x,y,'×',22,'#83776d','mm');T(970,247,'焊点表：同一行相邻端点逐段接线',26)
for i,(n,c,terms) in enumerate(N):
 yy=310+i*63;T(974,yy,n+'   '+' — '.join(h for _,_,h in terms),23,c);T(975,yy+27,' / '.join(modules[k]+' '+v for k,v,_ in terms),16)
for i,s in enumerate(['J1 四焊脚：P4 = 1 地，P5 = 2 +12V，P6 = 3 空，P7 = 4 PWM。焊前拿原装插头对 Pin 1，不按线色猜。','红实线 F7—P7：本版直连跳线。GPIO0 尾线落 F7，不沿用旧图 F3，不安装反相驱动。','其他样机不要照搬：先核对 PWM 电平、复位与掉电反灌；未知或不兼容时使用隔离电平的驱动级。']):T(56,915+i*55,s,23)
save('03-wiring');pages[0].save(O/'A1-P14-direct.pdf',save_all=True,append_images=pages[1:],resolution=150)
with (O/'wires.csv').open('w') as f:w=csv.writer(f);w.writerow(['net','hole_a','hole_b']);w.writerows(wires)
for n,c,ts in N:
 remaining={h for _,_,h in ts};visited={ts[0][2]}
 for _ in ts:
  for k,a,b in wires:
   if k==n and visited.intersection((a,b)):visited.update((a,b))
 assert visited==remaining
print('validated',len(wires),'jumpers;',len(endpoints),'wired holes; P6 NC; J1 pins aligned; carrier',18*2.54,10*2.54,'mm')
