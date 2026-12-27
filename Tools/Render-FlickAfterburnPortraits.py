"""Blender -b --factory-startup --python-exit-code 1 -P Tools/Render-FlickAfterburnPortraits.py
Uses Afterburn's production stage and produces staged and transparent masters.
"""
from pathlib import Path
import sys
HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0,str(ROOT / 'Deliverables/Afterburn-Cinematic/Production'))
from stage import *
sys.path.insert(0,str(ROOT / 'Tools'))
from FlickRetroArcadePortraits import matrix_windows
draft = '--draft' in sys.argv
out = ROOT / 'Saved/PortraitStudy' if draft else ROOT / 'Saved/AfterburnPortraits'
out.mkdir(exist_ok=True, parents=True)
if not any(d.type=='OPTIX' for d in p.devices):
    s.cycles.device='CPU'
    s.cycles.denoiser='OPENIMAGEDENOISE'
s.cycles.samples = 16 if draft else 192
s.cycles.max_bounces=5
s.cycles.glossy_bounces=4
s.cycles.diffuse_bounces=2
s.render.resolution_x=s.render.resolution_y=480 if draft else 768
s.render.image_settings.file_format='PNG'
s.render.image_settings.color_mode='RGBA'
s.view_settings.exposure=-.93
s.world.color=(.065,.086,.128)
cam.data.type='ORTHO'
cam.data.ortho_scale=1.28
view((0,-2.16,1.94),(0,0,.069),70,0)
bpy.ops.mesh.primitive_plane_add(size=24)
plinth=bpy.context.object
plinth.data.materials.append(material("Obsidian",(.018,.034,.056),.77,.235,texture='floor'))
target=(0,0,.09)
light('North',(-1.25,1.9,2.1),target,(.85,.94,1),.56,3,68)
light('Gold',(1.6,1.3,1.1),target,(1,.42,.09),.2,2,43)
light('Blade',(-1.8,-.4,.74),target,(.09,.62,1),.18,1.65,46)
light('Bounce',(.4,-2,1.15),target,(.66,.8,1),.46,2,25)
light('Top strip',(.72,1.85,2.45),target,(.89,.94,1),.29,2.8,17)
light('Edge',(.99,-1.23,.21),target,(1,.69,.38),.16,1.1,7)
# Thin vertical sky panels give a readable rim on black housings.
light('Cold card',(-.87,-1.1,.09),target,(.53,.81,1),.29,1.7,14)
light('Silver card',(.54,-1.4,.15),target,(.86,.94,1),.13,1.4,15)
light('Back amber',(.86,1.3,1.16),target,(1,.41,.095),.072,2.4,11)
light('Back cyan',(-.65,1.5,1.42),target,(.025,.55,1),.095,2.3,10)
light('Silver line',(-.35,1.48,1.6),target,(.83,.93,1),.12,1.65,3)
# Distant stadium accents reflected along the rear of the plinth.
for i,colour in ((-1,(.007,.52,1)),(1,(1,.34,.041))):
    light('Ribbon',(i*.57,1.66,1.09),target,colour,.055,1.0,3.35 if i<0 else 4.6)
g=bpy.data.node_groups.new('Afterburn | Lens','CompositorNodeTree')
s.compositing_node_group=g
g.interface.new_socket(name='Image',in_out='OUTPUT',socket_type='NodeSocketColor')
render=g.nodes.new('CompositorNodeRLayers')
output=g.nodes.new('NodeGroupOutput')
bloom=g.nodes.new('CompositorNodeGlare')
for key,val in [('Type','Fog Glow'),('Quality','High'),('Threshold',.38),('Strength',.6),('Size',.5),('Saturation',1.25)]:
    bloom.inputs[key].default_value=val
g.links.new(render.outputs['Image'],bloom.inputs['Image'])
g.links.new(bloom.outputs['Image'],output.inputs[0])
def light_pipe(mat, radius):
    # Shape the light through the centre of the curved outer lens. Leave
    # the emblem and lower running light at a uniform power.
    n=mat.node_tree.nodes
    wire=mat.node_tree.links.new
    def op(code,x,y=0):
        fn=n.new('ShaderNodeMath')
        fn.operation=code
        for sock,val in zip(fn.inputs,(x,y)):
            if isinstance(val,(float,int)):
                sock.default_value=val
            else:
                wire(val,sock)
        return fn.outputs[0]
    pos=n.new('ShaderNodeTexCoord').outputs['Object']
    split=n.new('ShaderNodeSeparateXYZ')
    wire(pos,split.inputs[0])
    x,y,z=split.outputs
    r=op('SQRT',op('ADD',op('MULTIPLY',x,x),op('MULTIPLY',y,y)))
    u=op('DIVIDE',r,radius)
    distance=op('ABSOLUTE',op('SUBTRACT',u,.908))
    beam=op('MAXIMUM',0,op('SUBTRACT',1,op('MULTIPLY',distance,18)))
    ring=op('MULTIPLY',op('GREATER_THAN',u,.835),op('GREATER_THAN',z,.135))
    gain=op('ADD',1,op('MULTIPLY',ring,op('SUBTRACT',op('MULTIPLY',beam,1.58),.56)))
    wire(op('MULTIPLY',gain,power(mat).default_value),power(mat))


kinds = ('Standard','Heavy','Grippy','Blocker','Toppler','Bouncer','Slider','Striker','Compact')
palette = [blue,orange] + [tuple(json.loads((A/'Pucks'/name/'set.json').read_text())['accent_color'])
                           for name in ('Emerald','Amethyst','Crimson','Amber')] + [blue,orange]
sizes = json.loads((A/'Pucks/ClassicBlue/manifests/archetype_dimensions.json').read_text())
radii = {entry['asset']: entry['diameter_cm']/200 for entry in sizes}
radii.update(Standard=.45, Heavy=.4869, Grippy=.45)

def portrait(kind, skin):
    line = 'RetroArcade' if skin==6 else 'MidnightOps' if skin==7 else 'ClassicBlue'
    tint = palette[skin]
    stage_path = out/'Hero'/f'{kind}_{skin}.png'
    cut_path = out/'ProfileCutout'/stage_path.name
    if stage_path.exists() and cut_path.exists():
        return
    obj=puck(line,kind,tint)
    obj.location.z=.0005
    drive(bank(obj),.45 if skin==1 else .54 if skin==7 else .64)
    for m in obj.data.materials:
        sh=m.node_tree.nodes.get('Principled BSDF')
        if 'cyan' in m.name and skin in (0,6):
            sh.inputs['Emission Color'].default_value=(.001,.81 if skin==6 else .61,1,1)
        if 'cyan' in m.name and skin==1:
            sh.inputs['Emission Color'].default_value=(1,.19,.001,1)
        if 'circular' in m.name:
            sh.inputs['Base Color'].default_value=(.395,.46,.54,1)
            sh.inputs['Anisotropic'].default_value=.63
        if skin==7 and m.name=='midnightops_cyan':
            sh.inputs['Emission Color'].default_value=(1,.075,.002,1)
        if skin==7 and m.name in ('midnightops_magentapixels','midnightops_yellow'):
            role='MagentaPixels' if 'pixels' in m.name else 'Yellow'
            c,metal,rough,en=json.loads((A/'Pucks/MidnightOps/surfaces.json').read_text())[role]
            sh.inputs['Base Color'].default_value=(*c,1)
            sh.inputs['Metallic'].default_value=metal
            sh.inputs['Roughness'].default_value=rough
            power(m).default_value=en
        if skin==7 and m.name=='midnightops_cyanpixels':
            sh.inputs['Emission Color'].default_value=(1,.235,.005,1)
            power(m).default_value=2.15
        if 'diffuser' in m.name or m.name=='midnightops_cyan':
            light_pipe(m, radii[kind])
        if 'stencil' in m.name:
            sh.inputs['Base Color'].default_value=(.82,.82,.86,1)
        if 'controldeck' in m.name and skin==7:
            sh.inputs['Base Color'].default_value=(.23,.245,.26,1)
    if skin==6:
        for role in ['cyan','magenta']:
            name='RetroArcade_'+role.title()
            if name in bpy.data.materials:
                bpy.data.materials[name].name='FBX_'+name
            lamp=obj.data.materials['retroarcade_'+role]
            lamp.name=name
            socket=power(lamp)
            value=lamp.node_tree.nodes.new('ShaderNodeValue')
            value.outputs[0].default_value=socket.default_value
            lamp.node_tree.links.new(value.outputs[0],socket)
        matrix_windows(obj)

    # Same framing as the square study with extra horizontal overscan.
    s.render.resolution_x = s.render.resolution_y * 4 // 3
    for path, width, transparent in ((stage_path,1.28*4/3,False),(cut_path,1.42,True)):
        if path.exists():
            continue
        path.parent.mkdir(parents=True,exist_ok=True)
        s.render.filepath=str(path)
        s.render.film_transparent=transparent
        plinth.visible_camera=not transparent
        cam.data.ortho_scale=width
        bpy.ops.render.render(write_still=True)
    # Release imported materials so FBX slot names stay stable between finishes.
    bpy.data.objects.remove(obj,do_unlink=True)
    bpy.data.orphans_purge(do_recursive=True)

for kind in kinds:
    for skin in (0,1,6,7,2,3,4,5):
        portrait(kind,skin)
