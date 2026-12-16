"""Render only UI portraits from saved source scenes. Never exports geometry."""
import argparse,hashlib,json,sys
from pathlib import Path
import bpy
sys.path.insert(0,str(Path(__file__).resolve().parent))
from FlickPuckPortraitViews import apply_view,VIEWS

NAMES=('Standard','Heavy','Striker','Grippy','Slider','Blocker','Compact','Bouncer','Toppler')

def matrix_windows(puck):
    # Use the same class-independent coordinates as M_RetroArcadeSurface.
    for role in ('Cyan','Magenta'):
        mat=puck.data.materials['RetroArcade_'+role]
        nodes,wire=mat.node_tree.nodes,mat.node_tree.links.new
        def math(op,a,b=0):
            node=nodes.new('ShaderNodeMath');node.operation=op
            for socket,value in zip(node.inputs,(a,b)):
                if isinstance(value,(int,float)):socket.default_value=value
                else:wire(value,socket)
            return node.outputs[0]
        uv=nodes.new('ShaderNodeUVMap');uv.uv_map='ArcadePositionXY'
        sep=nodes.new('ShaderNodeSeparateXYZ');wire(uv.outputs[0],sep.inputs[0])
        x,y=sep.outputs[0],sep.outputs[1]
        r=math('SQRT',math('ADD',math('MULTIPLY',x,x),math('MULTIPLY',y,y)))
        panel=math('MULTIPLY',math('GREATER_THAN',r,30),math('LESS_THAN',r,37.5))
        angle=math('ARCTAN2',y,x)
        def dots(coord,width):
            return math('LESS_THAN',math('ABSOLUTE',math('SUBTRACT',math('FRACT',coord),.5)),width)
        grid=math('MULTIPLY',dots(math('MULTIPLY',angle,30.55775),.38),
                  dots(math('MULTIPLY',math('SUBTRACT',r,30.3),.88235),.245))
        shader=nodes.get('Principled BSDF')
        for key,level in [('Base Color',(.004,.012,.021,1)),('Emission Strength',None)]:
            socket=shader.inputs[key]
            mix=nodes.new('ShaderNodeMixRGB')
            wire(panel,mix.inputs[0])
            if socket.links:wire(socket.links[0].from_socket,mix.inputs[1])
            else:mix.inputs[1].default_value=socket.default_value
            if level:mix.inputs[2].default_value=level
            else:wire(math('ADD',.055,math('MULTIPLY',grid,1.65)),mix.inputs[2])
            wire(mix.outputs[0],socket)

def render_portraits(scene,puck,project,name):
    matrix_windows(puck)
    prefs=bpy.context.preferences.addons['cycles'].preferences
    prefs.compute_device_type='OPTIX';prefs.get_devices()
    if any(d.type=='OPTIX' for d in prefs.devices):
        for d in prefs.devices:d.use=d.type=='OPTIX'
        scene.cycles.device='GPU';scene.cycles.denoiser='OPTIX'
    scene.render.use_persistent_data=True
    scene.cycles.use_denoising=True
    camera=scene.camera
    floor=bpy.data.objects['Studio floor, not exported']
    floor_shader=floor.data.materials[0].node_tree.nodes.get('Principled BSDF')
    floor_shader.inputs['Base Color'].default_value=(.012,.025,.04,1)
    floor_shader.inputs['Metallic'].default_value=.72
    floor_shader.inputs['Roughness'].default_value=.32
    # The classic portrait renderer grounds every model before aiming the camera.
    # Match that coordinate frame, not the centered gameplay mesh's origin.
    bottom=min((puck.matrix_world@v.co).z for v in puck.data.vertices)
    puck.location.z-=bottom;floor.location.z=-.001
    scene.render.image_settings.file_format='PNG';scene.render.image_settings.color_mode='RGBA'
    report=[]
    for view in VIEWS:
        spec=apply_view(scene,camera,view)
        floor.hide_render=spec['transparent']
        scene.cycles.samples=32
        output=project/'AssetDevelopment/UI/PuckThumbnails'
        if view!='Original':output/=view
        output.mkdir(parents=True,exist_ok=True)
        scene.render.filepath=str(output/f'{name}_6.png')
        bpy.ops.render.render(write_still=True)
        report.append(dict(archetype=name,skin=6,view=view,**spec))
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--only',choices=NAMES)
    args=parser.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
    project=Path(__file__).resolve().parent.parent
    source=project/'AssetDevelopment/Pucks/RetroArcade'
    report=[]
    for name in NAMES:
        if args.only and name!=args.only:continue
        fbx=source/f'exports/{name}.fbx';before=hashlib.sha256(fbx.read_bytes()).hexdigest()
        bpy.ops.wm.open_mainfile(filepath=str(source/f'RetroArcade_{name}.blend'))
        report.extend(render_portraits(bpy.context.scene,bpy.data.objects[f'SM_Puck_{name}_RetroArcade'],project,name))
        assert hashlib.sha256(fbx.read_bytes()).hexdigest()==before,'Portrait render modified geometry'
        print('RETRO_ARCADE_PORTRAITS_MATCHED',name,flush=True)
    (source/'manifests/portrait_views.json').write_text(json.dumps(report,indent=2))
