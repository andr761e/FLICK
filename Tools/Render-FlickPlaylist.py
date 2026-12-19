"""Blender -b -P Tools/Render-FlickPlaylist.py -- 880 5 <absolute output folder> Casual:180 ...
Uses Afterburn sets, lens rigs and physics tracks, with continuous 60 Hz camera moves.
Run BOB separately, since it loads a different set of props.
"""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Deliverables/Afterburn-Cinematic/Production'))
bob=sys.argv[sys.argv.index('--')+4].startswith('Bob')
if bob:
 from table import *
else:
 from surge import *

s.render.resolution_y=round(W/2.2)
s.view_settings.exposure=-.73
rig=[(lamp.location.copy(),lamp.rotation_euler.copy()) for lamp in keys]

def sample(track,frame):
 lo=int(frame)
 return [[mix(a,b,frame-lo) for a,b in zip(start,end)]
         for start,end in zip(track[lo],track[min(lo+1,len(track)-1)])]

def preview(n,j,u):
 for lamp,(location,rotation) in zip(keys,rig):
  lamp.location=location
  lamp.rotation_euler=rotation
 v=ramp(0,1,u)
 cam.data.shift_x=0
 cam.data.shift_y=-.045
 if bob:
  if n in ('BobVsBot','BobPockets'):
   shoot_table('pocket',71*u,u)
   if n=='BobPockets':
    # Overhead angle keeps the line to the pocket readable on the practice tile.
    v=ramp(.1,.94,u)
    x=-3.65-.85*v
    view((x-1.6+1.5*u,x+1.8,4.5-2.1*v),(x,x,.04),35,5,bank=-34+9*u)
    cam.data.shift_x=-.10
  else:
   frame=10+53*u
   shoot_table('break',int(frame),u)
   for ob,(x,y,angle) in zip(tokens+[cue,far],sample(pack,frame)):
    pose(ob,x,y,.002,angle)
   phi=-3.48+1.24*u
   cy=-2.17+2.21*ramp(.06,.43,u)
   view((cos(phi)*5.3,cy+sin(phi)*5.3,2.38+5.25*v),(0,cy,.08),29-5*v,4,bank=6-12*v)
  return
 for ob in lineup:ob.hide_render=True
 prepare()
 keys[0].location=(-1.5,1.9,2.1);aim(keys[0],(0,0,.1))
 if n=='Training':
  origin('bank',35*u,u)
 elif n=='PracticePrecision':
  origin('relay',41*u,u)
 elif n=='PracticeKnockouts':
  position_scene('fall',u)
 elif n=='PracticeSwitch':
  origin('trip',35*u,u)
 elif n=='TrainingPracticeWide':
  stage_action('thread',59*u,u)
  cam.data.shift_y=0
  cam.data.shift_x=-.11
 elif n=='BotDuel':
  origin('split',47*u,u)
 elif n=='Competitive':
  position_scene('house',.27+.73*u)
  view((.6-1.2*u,-6.8+1.1*v,1.03+1.47*v),(0,0,.17),26,3.8)
 elif n=='Casual':
  gap=1.05-.56*v
  pose(a,-gap,angle=.55*u)
  pose(b,gap,angle=-.41*u)
  view((-.83+1.45*u,-3.69+1.32*v,1.46-.61*v),(0,0,.099),36+2*v,3.5,bank=-4+7*v)
 elif n=='PrivateMatch':
  for k,(ob,x,y) in enumerate([(r,-.56,-.27),(h,.59,-.3),(vio,1.16,.83),(a,-1.13,.83)]):
   q=1-ramp(.02*k,.76+.065*k,u)
   pose(ob,x*(1+.87*q),y+.95*q,angle=.93*q+.23*x)
  view((1.68-2.25*u,-4.78+1.21*v,2.6-.81*v),(0,.21,.08),33,4,bank=5-8*u)
 elif n=='Tutorial':
  pose(a,angle=-.67+.78*u)
  drive(ab,.08+.87*ramp(.11,.58,u))
  src(0,(-1.6+3*u,1.9,1.86),(0,0,.1),12+54*v)
  view((-.72+.89*u,-1.76-.4*v,.47+.69*u),(-.13,0,.118),44,3.9,bank=6-10*u)
  cam.data.shift_x=-.075
 elif n in ('Doubles','Triples','BotMatch','FreePlay'):
  for ob in gateparts:ob.hide_render=False
  gate.hide_render=True
  count={'BotMatch':1,'Doubles':2,'Triples':3,'FreePlay':0}[n]
  for k,ob in enumerate(lineup):
   col=k%6
   if not 3-count<=col<3+count:continue
   x,y,turn,_,_=pack[0][k]
   slide=.53*(1-ramp(.05*(col%2),.78+.12*((k//6)%2),u))
   pose(ob,x+groups[k]*slide,y,.026,turn+.32*slide)
  src(0,(-1.57,2.4,4.23),(-.83,0,0),195)
  src(3,(1.8,-1.7,3.8),(1.2,0,0),106)
  if count==0:
   phi=-2.15+.93*u
   view((8*cos(phi),8*sin(phi),2.6+5.6*v),(0,0,0),21,5,bank=-6+11*u)
  else:
   phi=-1.57+(u-.5)*[0,.35,-.67,.88][count]
   d=7.85-.92*v
   view((cos(phi)*d,sin(phi)*d,1.45+count*.8+(1.35*count)*v),(0,0,.1),26-count-(2 if count==3 else 0),5.5,bank=4-8*u)
 else:raise ValueError(n)

runshots(preview)
