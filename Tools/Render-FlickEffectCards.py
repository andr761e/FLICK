"""Blender background authoring of effect cards from the Afterburn studio and game palettes."""
from pathlib import Path
import math, re, sys, random, colorsys
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'Deliverables/Afterburn-Cinematic/Production'))
from stage import *
out=root/'AssetDevelopment/UI/EffectCards'
out.mkdir(parents=True,exist_ok=True)
s.render.resolution_x=448
s.render.resolution_y=208
s.render.image_settings.file_format='PNG'
s.cycles.samples=48
s.cycles.max_bounces=4
# Rebuild the Cycles light cache when switching between volume and surface shots.
s.render.use_persistent_data=False
if not any(d.type=='OPTIX' for d in p.devices):
    s.cycles.device='CPU'
    s.cycles.denoiser='OPENIMAGEDENOISE'
s.view_settings.exposure=-.9
s.world.color=(.04,.06,.10)
cam.data.type='ORTHO'
cam.data.ortho_scale=3.65
view((0,-4,2.4),(0,0,.24),70,0)
bpy.ops.mesh.primitive_plane_add(size=24)
bpy.context.object.data.materials.append(material("Obsidian",(.018,.034,.056),.77,.25,texture='floor'))
for name,xyz,c,w,h,en in [('Key',(-1,2,2),(.85,.94,1),.6,3,68),('Fill',(.4,-2,1.15),(.66,.8,1),.46,2,25),
                          ('Cold',(-2,1,1.2),(.01,.5,1),.15,2,12),('Hot',(2,1,1),(1,.35,.04),.13,2,12)]:
    light(name,xyz,(0,0,.07),c,w,h,en)
disc=puck('ClassicBlue','Standard',blue)
drive(bank(disc),.63)
g=bpy.data.node_groups.new('Halation','CompositorNodeTree')
s.compositing_node_group=g
g.interface.new_socket(name='Image',in_out='OUTPUT',socket_type='NodeSocketColor')
glow=g.nodes.new('CompositorNodeGlare')
for k,v in [('Type','Fog Glow'),('Quality','High'),('Threshold',.42),('Strength',1.25),('Size',.64)]:
    glow.inputs[k].default_value=v
g.links.new(g.nodes.new('CompositorNodeRLayers').outputs['Image'],glow.inputs['Image'])
g.links.new(glow.outputs[0],g.nodes.new('NodeGroupOutput').inputs[0])

def draw(group,i,name,a,b):
    rand=random.Random(137+i)
    uniform=rand.uniform
    trail=group=='Trail'
    spawn=group=='Spawn'
    disc.hide_render=group=='Knockout'
    disc.location=(.98 if trail else 0,0,.1 if spawn else .001)
    disc.scale=(1.34,)*3
    for m in disc.data.materials:
        if 'cyan' in m.name:
            m.node_tree.nodes.get('Principled BSDF').inputs['Emission Color'].default_value=(*a,1)
    rainbow=name in ('Prism','Confetti','Rainbow')
    mats=[material('Plasma',c,.2,.24,c,3.8) for c in ([colorsys.hsv_to_rgb(j/7,.98,1) for j in range(7)] if rainbow else [a,b])]
    objs=[]
    def stroke(points,w,j):
        cr=bpy.data.curves.new('Light','CURVE')
        cr.dimensions='3D'
        cr.bevel_depth=w
        cr.bevel_resolution=1
        cr.materials.append(mats[j%len(mats)])
        line=cr.splines.new('POLY')
        line.points.add(len(points)-1)
        for q,pnt in zip(line.points,points):
            q.co=(*pnt,1)
        objs.append(add(cr))
    def ring(r,z,w,j,t=0,span=2*pi):
        stroke([(r*cos(t+span*n/80),r*sin(t+span*n/80),z) for n in range(81)],w,j)
    def voxel(x,y,z,d,j):
        bpy.ops.mesh.primitive_cube_add(size=d,location=(x,y,z))
        cube=bpy.context.object
        cube.data.materials.append(mats[j%len(mats)])
        objs.append(cube)
    def shard(x,y,z,dx,dz,d,j):
        # Faceted prisms, with lit edges and a contrasting side.
        me=bpy.data.meshes.new('Ice')
        me.from_pydata([(x,y,z),(x+dx*.42-d,y,z+dz*.42),(x+dx*.42,y-d,z+dz*.42),
                        (x+dx*.42+d,y,z+dz*.42),(x+dx,y,z+dz)],[],
                       [(0,1,2),(0,2,3),(1,4,2),(2,4,3)])
        for mat in mats:me.materials.append(mat)
        for index,poly in enumerate(me.polygons):poly.material_index=(index+j)%len(mats)
        objs.append(add(me))
    def plume(center,scale,tint):
        # Integrate emissive turbulent gas only for offline cards.
        bpy.ops.mesh.primitive_cube_add(size=2,location=center)
        cloud=bpy.context.object
        cloud.scale=scale
        objs.append(cloud)
        mat=bpy.data.materials.new('Afterburn vapour')
        mat.use_nodes=True
        cloud.data.materials.append(mat)
        nodes=mat.node_tree.nodes
        link=mat.node_tree.links.new
        vol=nodes.new('ShaderNodeVolumePrincipled')
        vol.inputs['Emission Color'].default_value=(*tint,1)
        link(vol.outputs[0],nodes['Material Output'].inputs['Volume'])
        nodes.remove(nodes['Principled BSDF'])
        pos=nodes.new('ShaderNodeTexCoord').outputs['Generated']
        turbulence=nodes.new('ShaderNodeTexNoise')
        for key,val in [('Scale',4.5),('Detail',5),('Roughness',.62),('Distortion',.55)]:
            turbulence.inputs[key].default_value=val
        link(pos,turbulence.inputs['Vector'])
        distance=nodes.new('ShaderNodeVectorMath')
        distance.operation='DISTANCE'
        distance.inputs[1].default_value=(.5,.5,.5)
        link(pos,distance.inputs[0])
        def op(kind,a,b):
            node=nodes.new('ShaderNodeMath')
            node.operation=kind
            for index,value in enumerate((a,b)):
                if isinstance(value,float):node.inputs[index].default_value=value
                else:link(value,node.inputs[index])
            return node.outputs[0]
        body=op('SUBTRACT',turbulence.outputs[0],op('MULTIPLY',distance.outputs['Value'],.83))
        density=op('MAXIMUM',0.,op('SUBTRACT',body,.285))
        link(op('MULTIPLY',density,13.),vol.inputs['Density'])
        link(op('MULTIPLY',density,18. if name=='Smoke' else 42.),vol.inputs['Emission Strength'])
    if name in ('Fire','Smoke','Spirit','Galaxy','Toxic'):
        plume((0,.24,.46),(1.72,.79,1.04),a)
    if trail and i in (2,4,9,12):
        plume((-.84,.04,.16),(1.45,.42,.48),a)
    if trail and i:
        for j in range(2 if name=='Pixel' else 7):
            points=[]
            for n in range(60):
                u=n/59
                y=(j-3)*(.12-.08*u)
                if i in (2,4,5,9,12):
                    y+=sin(u*9+j)*.21*(1-u)
                z=.145+.035*(j-3)+(.1*sin(6*u+j)+uniform(-.12,.12)*(i==6))*(1-u)
                points.append((-1.94+2.55*u,y,z))
            if name=='Pixel':
                for n in range(0,60,3):
                    if uniform(0,1)>.25:voxel(*points[n],.09,j)
            else:
                stroke(points,.009 if j%2 else .021,j)
    elif not trail:
        ring(.79 if spawn else 1.23,.02,.012,0)
        if i or not spawn:
            for j in range(6):
                ring(.86+j*.054,.026+j*.018,.008,j,j*2.39,1.5)
            if name in ('Galaxy','Vortex','Portal','Arcane','Spirit'):
                for j in range(5):
                    stroke([((.13+t)*cos(j*1.257+4*t),(.13+t)*sin(j*1.257+4*t),.77-.7*t) for t in (n/60 for n in range(61))],.012,j)
            elif name=='Ice':
                for j in range(15):
                    u=j/7-1
                    shard(u*.75,.25,.04,u*.62,uniform(.42,1.02),uniform(.045,.13),j)
            elif name=='Pixel':
                for j in range(15):
                    for row in range(1,rand.randint(3,8)):
                        if uniform(0,1)>.3:
                            voxel((j-7)*.165,.2,.13*row,.103,j+row)
            elif name=='Beam':
                for j in range(12):
                    x=uniform(-.48,.48)
                    stroke([(x,.14,.12),(x,.14,1.4)],uniform(.004,.024),j)
            elif name in ('Shock','Pulse','Water','Hologram'):
                for j in range(4):
                    ring(.39+.123*j,.54-.097*j,.016,j)
            else:
                for j in range(0 if name=='Smoke' else 7 if name in ('Toxic','Fire','Hearts') else 23):
                    x=uniform(-1.48,1.48)
                    z=uniform(.38,1.04)*(1-abs(x)*.32)
                    jitter=.13 if name=='Lightning' else .04 if name in ('Smoke','Fire','Toxic') else .002
                    stroke([(x*n/12+uniform(-jitter,jitter),.16,.08+z*n/12) for n in range(13)],uniform(.004,.023),j)
    if i or group=='Knockout':
        for j in range(58):
            x=uniform(-1.57,.35 if trail else 1.57)
            z=uniform(.04,.66 if trail else .95)
            y=uniform(-.46,.46)
            d=uniform(.006,.038)
            if name=='Hearts':
                stroke([(x+d*sin(t)**3,y,z+d*(.8*cos(t)-.32*cos(2*t)-.13*cos(3*t))) for t in (n*pi/10 for n in range(21))],.006,j)
            elif name=='Ice':
                shard(x,y,z,x*d,d*4,d,j)
            elif name=='Pixel':
                voxel(x,y,z,d*2.35,j)
            elif name in ('Confetti','Prism'):
                stroke([(x-d,y,z),(x+d,y,z+d)],d*.77,j)
            else:
                stroke([(x,y,z),(x+d*(2 if trail else x),y,z+d)],d*.32,j)
    s.render.filepath=str(out/f'T_FX_{group}_{i}.png')
    bpy.ops.render.render(write_still=True)
    for o in objs:
        bpy.data.objects.remove(o,do_unlink=True)
    bpy.data.orphans_purge(do_recursive=True)

for group,count in [('Trail',13),('Spawn',14),('Knockout',20)]:
    src=(root/f'Source/FLICK/Core/Flick{group}Style.cpp').read_text()
    styles=re.findall(r'\{(?:EPattern::(\w+),\s*)?\{([.\df, ]+)\},\s*\{([.\df, ]+)\}',src)
    assert len(styles)==count, (group,len(styles))
    def rgb(c):return tuple(float(v.strip().rstrip('f')) for v in c.split(','))
    for i,(name,a,b) in enumerate(styles):
        if group=='Trail':name={6:'Lightning',7:'Rainbow',10:'Pixel',11:'Hearts',3:'Ice'}.get(i,'')
        if '--' in sys.argv and name not in sys.argv[sys.argv.index('--')+1:]: continue
        draw(group,i,name,rgb(a),rgb(b))

