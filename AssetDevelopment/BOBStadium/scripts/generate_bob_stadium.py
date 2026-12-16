"""Build the visual-only BOB Pocket Foundry venue and production exports."""

import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector


ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT.parents[1] / 'Tools'))
from FlickMeshCleanup import optimize_planar_mesh, export_compact_fbx
BOARD_OUTER_HALF_M = 6.54
DECK_INNER_HALF_M = 6.82
DECK_OUTER_X_M = 21.2
DECK_OUTER_Y_M = 20.2
FLOOR_Z_M = -0.54
WALL_TOP_M = 5.6
BOB_SOURCE_SURFACE_Z_M = 2.5
GAMEPLAY_CAMERA_RADIUS_M = 15.8
NEAREST_TALL_FRAME_M = 18.4

bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.delete(use_global=False)
for datablocks in (bpy.data.meshes, bpy.data.materials, bpy.data.cameras, bpy.data.lights):
    for datablock in list(datablocks):
        datablocks.remove(datablock)

scene = bpy.context.scene
scene.unit_settings.system = "METRIC"
scene.unit_settings.length_unit = "METERS"


def material(name, color, metallic, roughness, emission=0.0):
    value = bpy.data.materials.new(name)
    value.diffuse_color = (*color, 1.0)
    value.use_nodes = True
    shader = value.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*color, 1.0)
    shader.inputs["Metallic"].default_value = metallic
    shader.inputs["Roughness"].default_value = roughness
    if emission:
        shader.inputs["Emission Color"].default_value = (*color, 1.0)
        shader.inputs["Emission Strength"].default_value = emission
    return value


foundry_black = material("01_Foundry_Black", (.025, .031, .039), .52, .34)
blue_steel = material("02_Blue_Steel", (.12, .17, .20), .76, .29)
gunmetal = material("03_Gunmetal", (.29, .32, .32), .82, .27)
concrete = material("04_Smoked_Concrete", (.31, .30, .29), .06, .61)
brass = material("05_Aged_Brass", (.68, .47, .20), .84, .28)
warm = material("06_Warm_Pocket_Light", (1.0, .66, .31), .04, .20, 5.0)
cyan = material("07_Cyan_Score_Light", (.04, .66, 1.0), .03, .16, 5.5)
orange = material("08_Orange_Score_Light", (1.0, .22, .04), .03, .16, 5.5)
light_composite = material("09_Light_Composite", (.67, .65, .56), .16, .40)


def finish(obj, name, mat, bevel=0.0, smooth=False):
    obj.name = name
    obj.data.name = name + "_Mesh"
    obj.data.materials.append(mat)
    if bevel:
        modifier = obj.modifiers.new("Machined edge", "BEVEL")
        modifier.width = bevel
        modifier.segments = 2
    if smooth:
        for polygon in obj.data.polygons:
            polygon.use_smooth = True
    return obj


def cube(name, location, size, mat, rotation=0.0, bevel=0.0):
    bpy.ops.mesh.primitive_cube_add(location=location, rotation=(0.0, 0.0, rotation))
    obj = bpy.context.object
    obj.scale = Vector(size) * 0.5
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return finish(obj, name, mat, bevel)


def chamfered_points(half_x, half_y, cut):
    return [(-half_x + cut, -half_y), (half_x - cut, -half_y),
            (half_x, -half_y + cut), (half_x, half_y - cut),
            (half_x - cut, half_y), (-half_x + cut, half_y),
            (-half_x, half_y - cut), (-half_x, -half_y + cut)]


def chamfered_ring(name, inner_x, inner_y, outer_x, outer_y, z0, z1, mat):
    outer = chamfered_points(outer_x, outer_y, .38)
    inner = chamfered_points(inner_x, inner_y, .38)
    verts = [(x, y, z) for z in (z0, z1) for ring in (outer, inner) for x, y in ring]
    faces = []
    for i in range(8):
        n = (i + 1) % 8
        ob, ib, ot, it = i, 8 + i, 16 + i, 24 + i
        obn, ibn, otn, itn = n, 8 + n, 16 + n, 24 + n
        faces.extend(((ot, otn, itn, it), (obn, ob, ib, ibn),
                      (ob, obn, otn, ot), (ibn, ib, it, itn)))
    mesh = bpy.data.meshes.new(name + "_Mesh")
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    scene.collection.objects.link(obj)
    return finish(obj, name, mat, .025)


def gallery_cube(name, angle, radius, tangent_offset, size, z, mat, bevel=.0):
    radial = Vector((math.cos(angle), math.sin(angle), 0.0))
    tangent = Vector((-math.sin(angle), math.cos(angle), 0.0))
    location = radial * radius + tangent * tangent_offset
    location.z = z + size[2] * .5
    return cube(name, location, size, mat, angle, bevel)


structure = []
lights = []

# An open square salon. Keep the whole camera orbit above a flush apron.
structure.append(chamfered_ring("Shadow deck", DECK_INNER_HALF_M, DECK_INNER_HALF_M,
    DECK_OUTER_X_M, DECK_OUTER_Y_M, FLOOR_Z_M-.25, FLOOR_Z_M, foundry_black))
structure.append(cube("Plinth", (0,0,-1.05), (14,14,.78),foundry_black))
for label,inner,outer,z,mat in [
    ("Board reveal",6.56,6.83,.04,gunmetal), ("Walnut shadow",6.83,7.04,.08,foundry_black),
    ("Brass stringer",7.04,7.10,.07,brass), ("Slate apron",7.10,10.8,.05,light_composite),
    ("Expansion joint",10.80,10.91,.03,blue_steel), ("Walkway",10.91,16.75,.05,concrete),
    ("Gallery footing",16.75,18.42,.09,blue_steel)]:
    structure.append(chamfered_ring(label,inner,inner,outer,outer,FLOOR_Z_M+.002,FLOOR_Z_M+z,mat))

for side in range(4):
    angle=side*math.pi/2
    distance=(DECK_OUTER_X_M if side%2==0 else DECK_OUTER_Y_M)
    span=(DECK_OUTER_Y_M if side%2==0 else DECK_OUTER_X_M)
    accent=cyan if side in (0,1) else orange
    def panel(label,r,t,depth,width,z,height,mat,bevel=0):
        group=lights if mat in (warm,cyan,orange) else structure
        group.append(gallery_cube(label,angle,r,t,(depth,width,height),z,mat,bevel))

    # Thin perimeter inserts sit below the wood. Each end stops before the pocket.
    for sign in (-1,1):
        panel("Inlaid light",6.945,sign*3.47,.055,5.63,-.455,.012,accent)
        panel("Brass end stop",6.945,sign*6.37,.13,.08,-.455,.018,brass)
        panel("Floor joint",8.95,sign*4.8,3.54,.032,-.488,.006,foundry_black)
        panel("Floor joint",13.83,sign*4.8,5.72,.032,-.488,.006,foundry_black)
        panel("Gallery plinth",17.68,sign*8.6,1.56,14.4,-.44,.36,foundry_black,.035)
        for tier in range(2):
            r=16.95+tier*.65
            z=-.08+tier*.24
            panel("Floating tier",r+.70,sign*8.6,1.4,14.35,z,.235,blue_steel,.025)
            panel("Step reveal",r-.005,sign*8.6,.02,14.1,z+.13,.043,warm)
        panel("Brass nosing",17.59,sign*8.6,.045,14.1,.35,.035,brass)
    for step in range(5):
        h=.17*(step+1)
        panel("Aisle",16.88+step*.34,0,.335,2.7,-.44,h,gunmetal,.014)
        panel("Aisle light",16.706+step*.34,0,.016,2.45,h-.51,.034,warm)

    # Repeated, deep-set wall bays with a central entry and an open canopy.
    panel("Wall",distance-.18,0,.36,2*(span-(.36 if side%2 else 0)),-.54,6.14,foundry_black)
    for bay in range(-3,4):
        t=bay*5.35
        panel("Wall lining",distance-.46,t,.18,5.24,.15,4.84,blue_steel,.045)
        panel("Smoked inset",distance-.58,t,.095,4.86,.55,3.42,foundry_black,.025)
        panel("Sill",distance-.69,t,.21,4.95,.49,.055,brass)
        panel("Header",distance-.7,t,.2,5.12,4.04,.16,gunmetal)
        panel("Cove",distance-.8,t,.055,5.05,4.06,.052,warm)
        if bay:
            panel("Blade",distance-.83,t,.36,.38,.53,3.52,gunmetal,.025)
            panel("Vertical reveal",distance-1.02,t,.03,.067,.9,2.77,warm)
        else:
            for sign in (-1,1):
                panel("Portal",distance-.72,sign*1.14,.14,2.24,-.45,3.74,blue_steel,.028)
                panel("Door jamb",distance-.81,sign*2.34,.04,.055,-.24,3.52,accent)
    panel("Gallery fascia",18.74,0,.68,36.78,4.89,.71,foundry_black,.04)
    panel("Ceiling return",distance-1.01,0,1.31,36.76,5.1,.32,blue_steel)
    panel("Indirect strip",18.55,0,.08,36.4,4.85,.04,warm)
    panel("Brass edge",18.39,0,.04,36.6,5.03,.04,brass)
    # Diagonal pilasters close the corner sightlines beyond the playable area.
    structure.append(gallery_cube("Corner fin",angle+math.pi/4,25.9,0,(.5,4.4,5.79),-.2,blue_steel,.07))
    lights.append(gallery_cube("Corner beacon",angle+math.pi/4,25.635,0,(.04,.13,3.66),.65,accent))


def join_asset(name, objects):
    bpy.ops.object.select_all(action="DESELECT")
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.object.convert(target="MESH")
    bpy.ops.object.join()
    result = bpy.context.object
    result.name = name
    result.data.name = name + "_Mesh"
    scene.cursor.location = (0, 0, 0)
    bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    return result


def export_asset(obj):
    optimize_planar_mesh(obj)
    # The finish is world projected. Give every face a well-conditioned
    # tangent frame even on thin bevels that collapse in a packed UV atlas.
    mesh = obj.data
    uv = mesh.uv_layers.active or mesh.uv_layers.new()
    for face in mesh.polygons:
        tangent = face.normal.orthogonal().normalized()
        bitangent = face.normal.cross(tangent)
        for loop in face.loop_indices:
            p = mesh.vertices[mesh.loops[loop].vertex_index].co - face.center
            uv.data[loop].uv = (p.dot(tangent), p.dot(bitangent))
    export_dir = ROOT / "exports"
    export_dir.mkdir(parents=True, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    export_compact_fbx(filepath=str(export_dir / f"{obj.name}.fbx"), use_selection=True,
                             object_types={"MESH"}, add_leaf_bones=False,
                             axis_forward="-Y", axis_up="Z", mesh_smooth_type="FACE")
    bpy.ops.export_scene.gltf(filepath=str(export_dir / f"{obj.name}.glb"),
                              use_selection=True, export_format="GLB")


structure_asset = join_asset("SM_BobStadium_Structure", structure)
lights_asset = join_asset("SM_BobStadium_Lights", lights)
for asset in (structure_asset, lights_asset):
    export_asset(asset)
    asset.hide_render = True

# Bring the board into the render only; it remains absent from production exports.
arena_preview = ROOT.parent / "BOB Arena" / "exports" / "SM_BobArena_HighDetail.fbx"
if arena_preview.is_file():
    existing = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=str(arena_preview))
    for obj in set(bpy.data.objects) - existing:
        obj.location.z -= BOB_SOURCE_SURFACE_Z_M

preview = bpy.data.collections.new("POCKET_FOUNDRY_PREVIEW")
scene.collection.children.link(preview)
for asset in (structure_asset, lights_asset):
    copy = asset.copy()
    copy.data = asset.data.copy()
    copy.hide_render = False
    preview.objects.link(copy)


def area_light(name, location, energy, size, color):
    data = bpy.data.lights.new(name, "AREA")
    data.energy = energy
    data.shape = "DISK"
    data.size = size
    data.color = color
    obj = bpy.data.objects.new(name, data)
    scene.collection.objects.link(obj)
    obj.location = location
    obj.rotation_euler = (Vector((0, 0, 0)) - obj.location).to_track_quat("-Z", "Y").to_euler()


area_light("Foundry key", (-7.5, -8.0, 13.0), 2400, 8.0, (.72, .86, 1.0))
area_light("Foundry warm fill", (8.0, -2.0, 9.0), 1650, 6.0, (1.0, .70, .38))
area_light("Board softbox", (0, 0, 15.0), 2700, 9.0, (.88, .95, 1.0))
area_light("Rear architecture wash", (0, 13.5, 10.5), 1850, 8.0, (.64, .82, 1.0))
bpy.ops.object.camera_add(location=(0.0, -28.0, 17.5))
camera = bpy.context.object
camera.rotation_euler = (Vector((0, 0, -.15)) - camera.location).to_track_quat("-Z", "Y").to_euler()
camera.data.lens = 34
scene.camera = camera
scene.render.engine = "BLENDER_EEVEE"
scene.render.resolution_x = 1920
scene.render.resolution_y = 1080
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "PNG"
scene.world.color = (.015, .024, .032)
try:
    scene.view_settings.look = "AgX - Medium High Contrast"
except TypeError:
    pass

(ROOT / "renders").mkdir(exist_ok=True)
scene.render.filepath = str(ROOT / "renders" / "bob_stadium_preview.png")
manifest = {
    "concept": "Pocket Foundry Gallery",
    "board_outer_span_cm": BOARD_OUTER_HALF_M * 200.0,
    "centre_opening_cm": DECK_INNER_HALF_M * 200.0,
    "outer_dimensions_cm": [DECK_OUTER_X_M * 200.0, DECK_OUTER_Y_M * 200.0],
    "floor_z_cm": FLOOR_Z_M * 100.0,
    "wall_top_z_cm": WALL_TOP_M * 100.0,
    "gameplay_camera_radius_cm": GAMEPLAY_CAMERA_RADIUS_M * 100.0,
    "nearest_tall_frame_cm": NEAREST_TALL_FRAME_M * 100.0,
    "camera_clearance_cm": (NEAREST_TALL_FRAME_M - GAMEPLAY_CAMERA_RADIUS_M) * 100.0,
    "enclosure_sides": 4,
    "detail_pass": "brass_gallery",
    "exports": [structure_asset.name, lights_asset.name],
}
(ROOT / "manifest.json").write_text(json.dumps(manifest, indent=2))
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT / "BOBPocketFoundry.blend"), compress=True)
bpy.ops.render.render(write_still=True)
print("FLICK_BOB_STADIUM_GENERATION_COMPLETE", json.dumps(manifest))
