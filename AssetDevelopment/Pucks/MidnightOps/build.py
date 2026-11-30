"""Build Midnight Ops on the game's machined class chassis. Run in Blender background mode."""
import math
import sys
from pathlib import Path
import bpy
from mathutils import Euler

root = Path(__file__).resolve().parent
project = root.parents[2]
sys.path.insert(0, str(project / "Tools"))
from FlickPuckPortraitViews import VIEWS, apply_view

names = "Standard Toppler Bouncer Compact Blocker Slider Grippy Striker Heavy".split()
# Linear RGB, metallic, roughness, orange emission strength
surfaces = {
    "Housing": ((.027,.030,.033), .78,.31,0),
    "Gasket": ((.009,.011,.014), .05,.57,0),
    "Face": ((.015,.014,.016), .40,.44,0),
    "ControlDeck": ((.080,.085,.093), .91,.34,0),
    "PolishedEdges": ((.27,.28,.30), .94,.23,0),
    "Cyan": ((.86,.085,.006), .28,.25,2.4),
    "Magenta": ((.54,.044,.004), .38,.29,.9),
    "Yellow": ((.032,.034,.036), .82,.32,0),
    "CyanPixels": ((.93,.13,.009), .18,.26,2.0),
    "MagentaPixels": ((.13,.085,.038), .64,.38,0),
    "Stencil": ((.80,.81,.79), .08,.53,0),
}
import json
(root/"surfaces.json").write_text(json.dumps(surfaces, indent=2))
(root/"exports").mkdir(exist_ok=True)
for number,name in enumerate(names,1):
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
                             ("Emission Color",(1,.035,.002,1)),("Emission Strength",power)]:
            for link in list(shader.inputs[socket].links):
                m.node_tree.links.remove(link)
            shader.inputs[socket].default_value=value
        materials[key]=m
    radius=puck.dimensions.x/2
    height=puck.dimensions.z
    # Strip the arcade matrix from the sidewall and machine the glowing display
    # bays in steel. Keep the independent central class inlay and outer lenses.
    import bmesh
    bm=bmesh.new()
    bm.from_mesh(puck.data)
    slots={m.name:i for i,m in enumerate(puck.data.materials)}
    matrix=[]
    for face in bm.faces:
        center=face.calc_center_median()
        r=math.hypot(center.x,center.y)/radius
        role=puck.data.materials[face.material_index].name.removeprefix("MidnightOps_")
        if role in ("CyanPixels","MagentaPixels") and r>.985 and -.28< center.z/height <.26:
            matrix.append(face)
        if .655<r<.842 and center.z>0 and role in ("Cyan","Yellow","Magenta"):
            face.material_index=slots["MidnightOps_ControlDeck"]
        if r>.99 and abs(center.z/height)<.11 and role=="Magenta":
            face.material_index=slots["MidnightOps_Housing"]
    bmesh.ops.delete(bm,geom=matrix,context="FACES")
    bm.to_mesh(puck.data);bm.free()
    parts=[puck]
    for bay in range(8):
        for stripe in range(3):
            verts=[]
            for shift,z in [(0,-.15),(2,-.15),(5,.025),(3,.025)]:
                a=math.radians(22.5+45*bay+stripe*3.8+shift)
                verts.append((radius*.995*math.cos(a),radius*.995*math.sin(a),height*z))
            mesh=bpy.data.meshes.new("Diagonal marking")
            mesh.from_pydata(verts,[],[(0,1,2,3)]);mesh.update()
            obj=bpy.data.objects.new("Warning stripe",mesh);scene.collection.objects.link(obj)
            mesh.materials.append(materials["MagentaPixels"]);parts.append(obj)
    # Interrupted machined armour across the crown leaves six recessed signal windows.
    for quadrant in range(6):
        for offset,width,inner,outer,key in [(0,35,.865,.971,"Housing"),(1.5,32,.875,.96,"ControlDeck")]:
            verts=[]
            for z in [.448,.503 if key=="Housing" else .509]:
                for r in [inner,outer]:
                    for j in range(17):
                        a=math.radians(quadrant*60+offset+width*j/16)
                        verts.append((radius*r*math.cos(a),radius*r*math.sin(a),height*z))
            faces=[]
            for j in range(16):
                for base,step in [(34,17),(17,34)]:
                    faces.append((base+j,base+step+j,base+step+j+1,base+j+1) if base==34 else (base+j,base+j+1,base+step+j+1,base+step+j))
            faces.extend([(0,17,51,34),(16,50,67,33)])
            mesh=bpy.data.meshes.new("Crown plate");mesh.from_pydata(verts,[],faces);mesh.update()
            obj=bpy.data.objects.new("Machined crown",mesh);scene.collection.objects.link(obj)
            mesh.materials.append(materials[key]);parts.append(obj)
    for angle in [-73,107]:
        a=math.radians(angle)
        font=bpy.data.curves.new("Unit number","FONT");font.body=f"{number:02}";font.align_x="CENTER";font.align_y="CENTER";font.size=height*.56
        font.font=bpy.data.fonts.load("C:/Windows/Fonts/bahnschrift.ttf",check_existing=True)
        font.space_character=1.05
        mark=bpy.data.objects.new("Serial stencil",font);scene.collection.objects.link(mark)
        font.materials.append(materials["Stencil"])
        bpy.ops.object.select_all(action="DESELECT");mark.select_set(True);bpy.context.view_layer.objects.active=mark;bpy.ops.object.convert(target="MESH")
        # Wrap each digit around the outer fascia so the chassis cannot hide half a serial.
        for vertex in bpy.context.object.data.vertices:
            x,y,_=vertex.co
            theta=a+x/radius
            vertex.co=(radius*1.004*math.cos(theta),radius*1.004*math.sin(theta),y-height*.035)
        parts.append(bpy.context.object)
    bpy.ops.object.select_all(action="DESELECT")
    for obj in parts: obj.select_set(True)
    bpy.context.view_layer.objects.active=puck;bpy.ops.object.join()
    bpy.ops.export_scene.fbx(filepath=str(root/"exports"/f"{name}.fbx"),use_selection=True,object_types={"MESH"},axis_forward="-Y",axis_up="Z",mesh_smooth_type="FACE")
    bpy.ops.wm.save_as_mainfile(filepath=str(root/f"MidnightOps_{name}.blend"),compress=True)
    floor=bpy.data.objects["Studio floor, not exported"]
    floor.data.materials[0].node_tree.nodes.get("Principled BSDF").inputs["Base Color"].default_value=(.012,.025,.04,1)
    puck.location.z-=min(v.co.z for v in puck.data.vertices)
    floor.location.z=-.001
    scene.cycles.samples=10;scene.cycles.use_denoising=True
    for view in VIEWS:
        spec=apply_view(scene,scene.camera,view)
        floor.hide_render=spec["transparent"]
        folder=project/"AssetDevelopment/UI/PuckThumbnails"
        if view!="Original":folder/=view
        scene.render.filepath=str(folder/f"{name}_7.png")
        bpy.ops.render.render(write_still=True)
