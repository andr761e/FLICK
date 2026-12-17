"""Build Midnight Ops on the game's machined class chassis. Run in Blender background mode."""
import math
import sys
from pathlib import Path
import bpy


root = Path(__file__).resolve().parent
project = root.parents[2]
sys.path.insert(0, str(project / "Tools"))
from FlickPuckPortraitViews import VIEWS, apply_view

names = "Standard Toppler Bouncer Compact Blocker Slider Grippy Striker Heavy".split()
# Linear RGB, metallic, roughness, orange emission strength
surfaces = {
    "Housing": ((.034,.037,.043), .82,.285,0),
    "Gasket": ((.009,.011,.014), .05,.57,0),
    "Face": ((.006,.005,.007), .02,.42,0),
    "ControlDeck": ((.245,.251,.264), .93,.25,0),
    "PolishedEdges": ((.27,.28,.30), .94,.23,0),
    "Cyan": ((.78,.048,.004), .18,.26,2.65),
    "Magenta": ((.16,.015,.003), .38,.29,.52),
    "Yellow": ((.032,.034,.036), .82,.32,0),
    "CyanPixels": ((.93,.13,.009), .18,.26,2.85),
    "MagentaPixels": ((.34,.142,.024), .42,.39,0),
    "Stencil": ((.48,.51,.54), .24,.43,0),
}
import json
def portraits(scene,puck,name,views):
    floor=bpy.data.objects["Studio floor, not exported"]
    floor.data.materials[0].node_tree.nodes.get("Principled BSDF").inputs["Base Color"].default_value=(.012,.025,.04,1)
    puck.location.z-=min(v.co.z for v in puck.data.vertices)
    floor.location.z=-.001
    # Slim overhead strip reflected by the machined armour.
    bpy.ops.object.light_add(type='AREA',location=(-.45,.65,1.55))
    strip=bpy.context.object
    strip.data.shape='RECTANGLE';strip.data.size=1.25;strip.data.size_y=.22
    strip.data.energy=48
    scene.cycles.samples=32;scene.cycles.use_denoising=True
    scene.render.use_persistent_data=True
    prefs=bpy.context.preferences.addons['cycles'].preferences
    prefs.compute_device_type='OPTIX';prefs.get_devices()
    if any(d.type=='OPTIX' for d in prefs.devices):
        for d in prefs.devices:d.use=d.type=='OPTIX'
        scene.cycles.device='GPU'
        scene.cycles.denoiser='OPTIX'
    for view in views:
        strip.hide_render = view == "Locker"
        spec=apply_view(scene,scene.camera,view)
        floor.hide_render=spec["transparent"]
        folder=project/"AssetDevelopment/UI/PuckThumbnails"
        if view!="Original":folder/=view
        scene.render.filepath=str(folder/f"{name}_7.png")
        bpy.ops.render.render(write_still=True)

if "--locker-only" in sys.argv:
    for name in names:
        bpy.ops.wm.open_mainfile(filepath=str(root/f"MidnightOps_{name}.blend"))
        portraits(bpy.context.scene,bpy.data.objects[f"SM_Puck_{name}_MidnightOps"],name,["Locker"])
    sys.exit(0)

(root/"surfaces.json").write_text(json.dumps(surfaces, indent=2))
(root/"exports").mkdir(exist_ok=True)
for number,name in enumerate(names,1):
    if "--only" in sys.argv and name!=sys.argv[sys.argv.index("--only")+1]:continue
    bpy.ops.wm.open_mainfile(filepath=str(root.parent/"RetroArcade"/f"RetroArcade_{name}.blend"))
    bpy.context.preferences.filepaths.save_version = 0
    scene = bpy.context.scene
    puck = bpy.data.objects[f"SM_Puck_{name}_RetroArcade"]
    puck.name = f"SM_Puck_{name}_MidnightOps"
    materials = {}
    for key,(rgb,metal,rough,power) in surfaces.items():
        m = bpy.data.materials.get("RetroArcade_"+key) or bpy.data.materials.new(key)
        m.name = "MidnightOps_"+key
        m.use_nodes = True
        shader = m.node_tree.nodes.get("Principled BSDF")
        for socket,value in [("Base Color",(*rgb,1)),("Metallic",metal),("Roughness",rough),
                             ("Emission Color",(1,.065,.003,1)),("Emission Strength",power)]:
            for link in list(shader.inputs[socket].links):
                m.node_tree.links.remove(link)
            shader.inputs[socket].default_value=value
        materials[key]=m
    radius=puck.dimensions.x/2
    height=puck.dimensions.z
    # Strip the arcade matrix and crown lamps, including the tiny magenta
    # clamp slots beneath the new covers. Keep the class inlay and inner halo.
    import bmesh
    bm=bmesh.new()
    bm.from_mesh(puck.data)
    # Remove the arcade panel inserts as complete islands, including bezels.
    # This reveals the continuous turned steel underneath without leaving slivers.
    remove=[]
    for seed in bm.verts:
        if seed.tag:continue
        island=[seed]
        seed.tag=True
        for vertex in island:
            for edge in vertex.link_edges:
                other=edge.other_vert(vertex)
                if not other.tag:
                    other.tag=True
                    island.append(other)
        if not seed.link_faces:continue
        role=puck.data.materials[seed.link_faces[0].material_index].name.removeprefix("MidnightOps_")
        r=math.hypot(seed.co.x,seed.co.y)/radius
        z=seed.co.z/height
        if (.66<r<.84 and z>.32 and role in ("Gasket","Cyan","Magenta","Yellow")) or (
            r>.985 and -.28<z<.26 and role in ("CyanPixels","MagentaPixels","Magenta")) or (
            .997<r<1.005 and abs(z)<.14 and role=="Gasket") or (
            r>.85 and z>.35 and role in ("Cyan","Yellow","Magenta")):
            remove.extend(island)
    bmesh.ops.delete(bm,geom=remove,context="VERTS")
    bm.to_mesh(puck.data);bm.free()
    parts=[puck]
    braced=name in ("Heavy","Toppler","Grippy")

    def part(label,key,verts,faces):
        mesh=bpy.data.meshes.new(label)
        mesh.from_pydata(verts,[],faces);mesh.update()
        obj=bpy.data.objects.new(label,mesh);scene.collection.objects.link(obj)
        mesh.materials.append(materials[key]);parts.append(obj)

    def sector(label,key,center,half,profile):
        # Closed radial cross section, bevels included. Coordinates are fractions
        # of the class radius and height, so the profile follows the chassis.
        steps=max(3,round(half*.95))
        verts=[]
        for j in range(steps+1):
            a=math.radians(center+half*(2*j/steps-1))
            verts.extend((radius*r*math.cos(a),radius*r*math.sin(a),height*z) for r,z in profile)
        n=len(profile)
        faces=[(i*n+j,(i+1)*n+j,(i+1)*n+(j+1)%n,i*n+(j+1)%n)
               for i in range(steps) for j in range(n)]
        faces.extend([tuple(range(n)),tuple(reversed(range(steps*n,(steps+1)*n)))])
        part(label,key,verts,faces)

    for angle in [0,180]:
        for side in (-1,1):
            sector("Vent frame","Gasket",angle+side*16,9,
                   [(.989,-.112),(.998,-.112),(.998,.13),(.989,.13)])
            for h in [-.065,.01,.085]:
                sector("Louver","PolishedEdges",angle+side*16,7,
                       [(.996,h-.02),(1.,h-.02),(1.001,h+.007),(.996,h+.007)])
        if braced:
            sector("Running light","Cyan",angle,24,
                   [(.996,-.357),(1.002,-.357),(1.002,-.315),(.996,-.315)])
    for angle in [-90,90]:
        if braced:
            sector("Serial carrier","Housing",angle,25,
                   [(.986,-.255),(1.,-.255),(1.003,-.23),(1.003,.205),(1.,.23),(.986,.23)])
        for stripe in range(3):
            verts=[]
            for shift,z in [(0,-.16),(2.6,-.16),(-1,.075),(-3.6,.075)]:
                a=math.radians(angle-17+stripe*4.3+shift)
                verts.append((radius*1.006*math.cos(a),radius*1.006*math.sin(a),height*z))
            part("Warning stripe","MagentaPixels",verts,[(0,1,2,3)])
    # Four optical windows, recessed between individual gunmetal covers.
    # Leave space for the folded vertical supports on the reinforced classes.
    for quadrant in range(4):
        axis=90*quadrant
        half=18 if braced else 13
        sector("Signal glass","Cyan",axis,half,
               [(.879,.403),(.966,.403),(.966,.455),(.953,.482),(.898,.482),(.879,.455)])
        spans=[(axis+half+1,axis+89-half)]
        if braced:
            support=axis+(55 if quadrant%2==0 else 35)
            spans=[(axis+half+1,support-9),(support+9,axis+89-half)]
        for start,end in spans:
            sector("Crown cover","Housing",(start+end)/2,(end-start)/2,
                   [(.864,.40),(.977,.40),(.977,.476),(.969,.50),(.876,.50),(.864,.48)])
            sector("Plate inset","ControlDeck",(start+end)/2,(end-start)/2-.65,
                   [(.882,.496),(.962,.496),(.955,.508),(.89,.508)])
        center=axis+(32 if quadrant%2==0 else 58)
        sector("Pilot light","Cyan",center,3.8,
               [(.85,.46),(.972,.46),(.966,.516),(.855,.516)])
        for offset in [half+4,86-half]:
            angle=math.radians(axis+offset)
            x,y=radius*.918*math.cos(angle),radius*.918*math.sin(angle)
            for sides,size,z,mat in [(12,.026,.510,"Gasket"),(12,.020,.513,"PolishedEdges"),(6,.012,.516,"Gasket")]:
                bpy.ops.mesh.primitive_cylinder_add(vertices=sides,radius=radius*size,depth=height*.0028,
                    location=(x,y,height*z),rotation=(0,0,angle))
                bolt=bpy.context.object
                bolt.data.materials.append(materials[mat])
                parts.append(bolt)
    for angle in [-73,107]:
        a=math.radians(angle)
        font=bpy.data.curves.new("Unit number","FONT");font.body=f"{number:02}";font.align_x="CENTER";font.align_y="CENTER";font.size=min(height*.55,radius*.237)
        font.font=bpy.data.fonts.load("C:/Windows/Fonts/bahnschrift.ttf",check_existing=True)
        font.space_character=1.05
        mark=bpy.data.objects.new("Serial stencil",font);scene.collection.objects.link(mark)
        font.materials.append(materials["Stencil"])
        bpy.ops.object.select_all(action="DESELECT");mark.select_set(True);bpy.context.view_layer.objects.active=mark;bpy.ops.object.convert(target="MESH")
        # Wrap each digit around the outer fascia so the chassis cannot hide half a serial.
        for vertex in bpy.context.object.data.vertices:
            x,y,_=vertex.co
            theta=a+x/radius
            vertex.co=(radius*1.007*math.cos(theta),radius*1.007*math.sin(theta),y-height*.035)
        parts.append(bpy.context.object)
    bpy.ops.object.select_all(action="DESELECT")
    for obj in parts: obj.select_set(True)
    bpy.context.view_layer.objects.active=puck;bpy.ops.object.join()
    # Preserve the source bounds and neutral vertex tint on added optics.
    tint=puck.data.color_attributes.get("ArcadeTint")
    if tint:
        for color in tint.data:color.color=(1,1,1,1)
    for vertex in puck.data.vertices:
        vertex.co.z=(vertex.co.z-height*.00885)/1.0177
    # Newly joined armour, louvers and numerals have no authored UVs. Project
    # each face on its dominant plane so even narrow bevels have a tangent.
    puck.data.update()
    uv=puck.data.uv_layers["SurfaceUV"]
    for face in puck.data.polygons:
        normal=face.normal
        axis=max(range(3),key=lambda i:abs(normal[i]))
        a,b=((1,2),(0,2),(0,1))[axis]
        for loop_index in face.loop_indices:
            co=puck.data.vertices[puck.data.loops[loop_index].vertex_index].co
            uv.data[loop_index].uv=(co[a]*2,co[b]*2)
    # Keep the canonical optical coordinates independent of UV0 orientation.
    xy=puck.data.uv_layers["ArcadePositionXY"]
    z=puck.data.uv_layers["ArcadePositionZ"]
    for loop in puck.data.loops:
        v=puck.data.vertices[loop.vertex_index].co
        xy.data[loop.index].uv=(v.x*45/radius,v.y*45/radius)
        z.data[loop.index].uv=(v.z*20/height,float(name=="Standard"))
    bpy.ops.export_scene.fbx(filepath=str(root/"exports"/f"{name}.fbx"),use_selection=True,object_types={"MESH"},axis_forward="-Y",axis_up="Z",mesh_smooth_type="FACE")
    bpy.ops.wm.save_as_mainfile(filepath=str(root/f"MidnightOps_{name}.blend"),compress=True)
    if "--geometry-only" not in sys.argv:
        portraits(scene,puck,name,VIEWS)
