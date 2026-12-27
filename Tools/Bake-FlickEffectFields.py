"""Blender background bake. Linear RGB masks, no project scene changes."""
from pathlib import Path
import bpy
import numpy as np
from mathutils import noise

out=Path(__file__).resolve().parents[1]/'AssetDevelopment/Effects/Afterburn'
out.mkdir(parents=True,exist_ok=True)
def write(name,data):
    h,w,_=data.shape
    image=bpy.data.images.new(name,w,h,alpha=False)
    image.colorspace_settings.name='Non-Color'
    rgba=np.ones((h,w,4),dtype=np.float32)
    rgba[:,:,:3]=np.clip(data[::-1],0,1)
    image.pixels.foreach_set(rgba.ravel())
    image.filepath_raw=str(out/(name+'.png'))
    image.file_format='PNG'
    image.save()

# Tileable Perlin field. Blend the opposite edges in noise space before
# warping the strands so both values and slopes match across the wrap.
def field(x,y):
    def layer(dx,dy):
        return np.fromiter((noise.fractal((6*(i-dx),6*(j-dy),1.35),1.,2.,5,noise_basis='PERLIN_NEW')
                            for i,j in zip(x.flat,y.flat)),np.float32).reshape(x.shape)
    u=x*x*(3-2*x)
    v=y*y*(3-2*y)
    return ((1-u)*layer(0,0)+u*layer(1,0))*(1-v)+((1-u)*layer(0,1)+u*layer(1,1))*v

y,x=(np.mgrid[:512,:512]+.5)/512
n=field(x,y)
phase=2*np.pi*x
fibres=np.zeros_like(n)
for j in range(12):
    d=y-.5-.21*np.sin(phase+j*2.4)-.052*np.sin(phase*3+j)-.09*n
    fibres+=np.exp(-(d/(.009+.004*(j%3)))**2)*(.54+.42*np.cos(phase*2+j))
write('T_FlickFlow',np.stack([.5+n*.68,fibres,np.exp(-((y-.5-.13*n)*9)**2)],axis=-1))

# 64 frames. R pressure front, G spiral current, B turbulent plasma.
# Advect a common noise field radially as the wave expands.
sheet=np.zeros((1024,1024,3))
y,x=(np.mgrid[:128,:128]+.5)/64-1
r=np.hypot(x,y)
a=np.arctan2(y,x)
edge=np.clip((.945-r)*16,0,1)
for frame in range(64):
    t=frame/63
    radius=.21+.66*t*(2-t)
    d=r-radius
    u=(x/(radius+.4)*.68+.54)*512
    v=(y/(radius+.4)*.68+.31+t*.16)*512
    f=n[v.astype(int)%512,u.astype(int)%512]
    ring=np.exp(-(d/.018)**2)*.7+np.exp(-(d/.085)**2)*.26
    rays=np.maximum(0,np.cos(47*a+np.sin(13*a)*7))**8
    ring+=rays*np.exp(-((d+.11)/.125)**2)*.5
    twist=5*a-14*r+t*8+f*1.6
    swirl=np.exp(-((d+.08)/.19)**2)*(.15+.72*(.5+.5*np.cos(twist))**5)
    fire=np.exp(-((d+.09+.19*f)/.156)**2)*(.56+.45*np.sin(15*f+r*13-t*5))
    i,j=divmod(frame,8)
    sheet[i*128:i*128+128,j*128:j*128+128]=np.stack([ring,swirl,fire],axis=-1)*(edge*np.clip(r*8,0,1))[:,:,None]
write('T_FlickWave',sheet)

