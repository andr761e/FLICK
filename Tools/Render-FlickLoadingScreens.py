"""Render the online travel illustrations with the Afterburn Cycles rig.
From the project root run twice, once per set (arena, bob).
blender -b --factory-startup --python-exit-code 1 -P Tools/Render-FlickLoadingScreens.py -- 2560 64 Content/UI/Loading arena
"""
from pathlib import Path
import sys
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'Deliverables/Afterburn-Cinematic/Production'))
wood=sys.argv[-1]=='bob'
if wood:
 from table import *
else:
 from last import *
s.render.resolution_y=W*9//16
s.render.image_settings.quality=97
s.view_settings.exposure=-.73
out=root/mode
out.mkdir(exist_ok=True,parents=True)

def still(index):
 path=out/f'{index:02}.jpg'
 s.render.filepath=str(path)
 bpy.ops.render.render(write_still=True)
 image=bpy.data.images.load(str(path))
 image.scale(512,288)
 image.filepath_raw=str(out/f'{index:02}-small.jpg')
 image.file_format='JPEG'
 image.save()
 bpy.data.images.remove(image)
 print('STILL',index,path,flush=True)

if wood:
 reset()
 shoot_table('pocket',47,47/71)
 view((-5.66,-3.48,1.53),(-4.05,-4.05,.08),32,5.2,(-4.18,-4.18,.12),bank=-7)
 still(2)
else:
 reset()
 pose(a,-.52,-.09,angle=.15)
 pose(b,.71,.52,angle=-.81)
 setlight(.66,.8,.69)
 src(1,(2.43,.98,1.3),(.71,.52,.1),26)
 view((-.57,-2.77,1.04),(0,.12,.09),39,3.8,(-.36,-.18,.15),bank=-5)
 still(0)
 reset()
 position_scene('house',.91)
 view((1.22,-7.16,4.35),(0,0,.13),28,5.6,bank=8)
 still(1)
 reset()
 setlight(.19,.21,.23)
 drive(tb,1.1)
 pose(t,.12,0,angle=-.36)
 src(0,(-.72,1.41,1.38),(.12,0,0),38)
 src(2,(-1.41,-.56,.54),(.1,0,0),19)
 view((.68,-1.55,1.57),(0,0,.067),45,3.8,(.12,0,.14),bank=12)
 still(3)
 reset()
 pose(r,-.36,-.45,angle=-.34)
 pose(h,.58,.36,angle=.22)
 pose(vio,-.73,.79,angle=.55)
 pose(a,.97,-.93,angle=.31)
 src(0,(-1.15,1.8,2.1),(0,0,.1),61)
 src(1,(2.25,1.11,1.36),(.58,.36,.13),37)
 src(2,(-1.4,-1.4,.77),(0,0,.1),24)
 view((1.22,-3.31,2.32),(.1,-.1,.008),35,5.8,(-.11,-.26,.15),bank=-6)
 still(4)
 reset()
 play('strike',17,17/35)
 src(0,(.59,.48,1.45),(1.6,-.62,.12),38)
 view((1.85,-2.57,.79),(1.96,-.66,.065),32,4.8,(1.98,-.84,.13),bank=9)
 still(5)
