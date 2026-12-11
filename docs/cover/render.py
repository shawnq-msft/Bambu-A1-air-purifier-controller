"""Render released binary STLs using an orthographic depth buffer. Requires numpy, Pillow."""
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFont
D=Path(__file__).resolve().parent; root=D.parents[1]; meshes=[]
for pat,tint in [('front',[166,205,202]),('back',[78,113,133]),('TPU',[224,143,72])]:
 data=next((root/'mechanical/print').glob('*'+pat+'*.stl')).read_bytes(); a=np.frombuffer(data[84:],dtype=[('n','<f4',3),('v','<f4',(3,3)),('attr','<u2')])['v'].astype(float);assert len(a)==int.from_bytes(data[80:84],'little');x,y,z=a.transpose(2,0,1).copy()
 if pat=='front': a=np.stack((-x,y,7.6-z),axis=-1)
 if pat=='back':a[:,:,2]-=4.30
 if pat=='TPU': a=np.stack((x+46.74,4.6506-11.295-z,y+1.95),axis=-1)
 meshes.append((a,tint))
def unit(v):return v/np.linalg.norm(v)
def draw(w,h,explode=False):
 cam=unit(np.array([.47,-.81,.96])); right=unit(np.cross([0,0,1],cam)); up=np.cross(cam,right);mat=np.array([right,-up,cam]).T
 buf=np.full((h,w,3),[237,243,241],dtype=np.uint8);depth=np.full((h,w),-1e9);sc=[]
 for (obj,col),disp in zip(meshes,([0,0,14],[0,0,-12],[10,0,0])):
  obj=obj+(disp if explode else 0); n=np.cross(obj[:,1]-obj[:,0],obj[:,2]-obj[:,0]);n/=np.maximum(np.linalg.norm(n,axis=1)[:,None],1e-12); shade=.62+.37*np.maximum(0,n@unit(np.array([-.45,-.58,1.])))+.12*np.maximum(0,n@right);sc.append((obj@mat,(np.array(col)*shade[:,None]).clip(0,255).astype('uint8')))
 allv=np.concatenate([a.reshape(-1,3) for a,c in sc]);xy=allv[:,:2];mi=xy.min(0);ma=xy.max(0);s=min((w-65)/(ma-mi)[0],(h-50)/(ma-mi)[1]);ctr=(mi+ma)/2
 for ts,cl in sc:
  ts[:,:,:2]=(ts[:,:,:2]-ctr)*s+[w/2,h/2];
  for tri,color in zip(ts,cl):
   x,y,z=tri.T;x0,y0=np.floor(tri[:,:2].min(0)).astype(int);x1,y1=np.ceil(tri[:,:2].max(0)).astype(int);Y,X=np.ogrid[y0:y1+1,x0:x1+1];den=(y[1]-y[2])*(x[0]-x[2])+(x[2]-x[1])*(y[0]-y[2]);
   if abs(den)<1e-9:continue
   u=((y[1]-y[2])*(X-x[2])+(x[2]-x[1])*(Y-y[2]))/den;v=((y[2]-y[0])*(X-x[2])+(x[0]-x[2])*(Y-y[2]))/den;q=1-u-v;zz=u*z[0]+v*z[1]+q*z[2];dd=depth[y0:y1+1,x0:x1+1];ok=(u>=0)&(v>=0)&(q>=0)&(zz>dd);dd[ok]=zz[ok];buf[y0:y1+1,x0:x1+1][ok]=color
 assert (depth>-1e8).sum()>w*h*.08;return Image.fromarray(buf)
im=Image.new('RGB',(1400,650),'#edf3f1');im.paste(draw(820,410),(20,150));im.paste(draw(490,384,True),(865,164));d=ImageDraw.Draw(im)
def t(x,y,s,size,col):d.text((x,y),s,font=ImageFont.truetype('/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc',size),fill=col,anchor='lt')
t(54,34,'OPEN HARDWARE   /   ESP32-C3',22,'#27776d');t(52,82,'A1 净化器风扇控制器',48,'#142d37');t(1045,77,'P14 PRO   /   LAN PWM',26,'#385768');d.line((50,147,1350,147),fill='#b2c8c3',width=2);t(64,569,'01   外壳合装',28,'#173c3e');t(886,569,'02   分解视图',28,'#173c3e');t(65,612,'前壳 R11.10   /   后壳 R11.8   /   TPU 护线套 R11.12',20,'#4e696f');t(887,612,'仅显示打印件 · 非实物照片',20,'#4e696f');im.save(D/'enclosure.png',optimize=True)
