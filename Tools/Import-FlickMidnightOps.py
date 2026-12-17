"""Import Midnight Ops visual meshes and their five standard UI portrait views."""
import json
from pathlib import Path
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
source = root / "AssetDevelopment/Pucks/MidnightOps"
destination = "/Game/Cosmetics/Pucks/MidnightOps"
library = u.EditorAssetLibrary
assets = u.AssetToolsHelpers.get_asset_tools()
edit = u.MaterialEditingLibrary
library.make_directory(destination)
parent = u.load_asset("/Game/Cosmetics/Pucks/RetroArcade/M_RetroArcadeSurface")
assert parent
materials = {}
# Optical treatments on the shared Retro Arcade parent. Unlisted slots
# retain their ordinary lit metal or existing emissive inlay.
finish = {"Cyan":1, "Face":2, "Housing":3, "MagentaPixels":4, "Stencil":5,
          "Magenta":6, "ControlDeck":7, "CyanPixels":8}
for role, (rgb, metal, rough, emission) in json.loads((source/"surfaces.json").read_text()).items():
    slot = "MidnightOps_" + role
    name = "MI_" + slot
    mi = u.load_asset(destination+"/"+name) if library.does_asset_exist(destination+"/"+name) else assets.create_asset(name,destination,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
    edit.set_material_instance_parent(mi,parent)
    edit.set_material_instance_vector_parameter_value(mi,"BaseColor",u.LinearColor(*rgb,1))
    edit.set_material_instance_vector_parameter_value(mi,"LEDColor",u.LinearColor(1,.105 if role=="CyanPixels" else .068,.003,1))
    for key,value in {"Metallic":metal,"Roughness":rough,"Emission":emission,"PuckEnvironmentResponse":.65,
                      "OpsFinish":float(finish.get(role,0)), "TurnedCrown":float(role=="ControlDeck"),
                      "Specular":.065 if role=="Face" else .32,
                      "Grain":.025 if metal>.3 else 0,"StudioReflection":{"ControlDeck":.045,"PolishedEdges":.38,"Housing":.075}.get(role,0)}.items():
        edit.set_material_instance_scalar_parameter_value(mi,key,value)
    library.save_loaded_asset(mi)
    materials[slot] = mi

options = u.FbxImportUI()
options.import_mesh=True
options.import_materials=False
options.import_textures=False
options.import_as_skeletal=False
options.automated_import_should_detect_type=False
options.mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH
data=options.static_mesh_import_data
data.combine_meshes=True
data.auto_generate_collision=False
data.generate_lightmap_u_vs=False
data.normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
data.vertex_color_import_option=u.VertexColorImportOption.REPLACE

def job(path,folder,name):
    assert path.is_file(),str(path)
    task=u.AssetImportTask()
    task.filename=str(path)
    task.destination_name=name
    task.destination_path=folder
    task.automated=True
    task.replace_existing=True
    task.replace_existing_settings=True
    task.save=False
    return task

portraits=[]
classes = "Standard Toppler Bouncer Compact Blocker Slider Grippy Striker Heavy".split()
if globals().get('puck_class'):
    assert puck_class in classes, puck_class
    classes = [puck_class]
for name in ([] if '-FlickFinishOnly' in u.SystemLibrary.get_command_line() else classes):
    asset=f"SM_Puck_{name}_MidnightOps"
    task=job(source/"exports"/(name+".fbx"),destination,asset)
    task.options=options
    task.factory=u.FbxFactory()
    assets.import_asset_tasks([task])
    mesh=u.load_asset(destination+"/"+asset)
    assert isinstance(mesh,u.StaticMesh)
    for i,slot in enumerate(mesh.get_editor_property("static_materials")):
        mesh.set_material(i,materials[str(slot.material_slot_name)])
    ext=mesh.get_bounds().box_extent
    previous=u.load_asset(f"/Game/Cosmetics/Pucks/RetroArcade/SM_Puck_{name}_RetroArcade").get_bounds().box_extent
    assert max(abs(getattr(ext,k)-getattr(previous,k)) for k in ("x","y","z"))<.25,name
    library.save_loaded_asset(mesh,only_if_is_dirty=False)
    for view in ("","Locker","Hero","Presentation","ProfileCutout"):
        portraits.append(job(root/"AssetDevelopment/UI/PuckThumbnails"/view/f"{name}_7.png","/Game/UI/PuckThumbnails"+("/"+view if view else ""),f"T_Puck_{name}_7"))
if portraits: assets.import_asset_tasks(portraits)
for task in portraits:
    tex=u.load_asset(task.destination_path+"/"+task.destination_name)
    assert isinstance(tex,u.Texture2D)
    tex.set_editor_property("lod_group",u.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_BC7)
    tex.set_editor_property("power_of_two_mode",u.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO)
    tex.set_editor_property("mip_gen_settings",u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    tex.set_editor_property("srgb",True)
    library.save_loaded_asset(tex,only_if_is_dirty=False)
u.log("MIDNIGHT_OPS_IMPORT_COMPLETE")
