"""Import one portrait view for the six palettes or a selected collection."""
from pathlib import Path
import unreal

root = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
command = globals().get("thumbnail_options", unreal.SystemLibrary.get_command_line())
def import_view(command):
    presentation = "-FlickPresentationThumbnails" in command
    locker = "-FlickLockerThumbnails" in command
    hero = "-FlickHeroThumbnails" in command
    profile_cutout = "-FlickProfileCutoutThumbnails" in command
    if sum((presentation, locker, hero, profile_cutout)) > 1:
        raise RuntimeError("Choose only one thumbnail view")
    source_dir = root / "AssetDevelopment/UI/PuckThumbnails"
    destination = "/Game/UI/PuckThumbnails"
    if presentation:
        source_dir = source_dir / "Presentation"
        destination += "/Presentation"
    elif locker:
        source_dir = source_dir / "Locker"
        destination += "/Locker"
    elif hero:
        source_dir = source_dir / "Hero"
        destination += "/Hero"
    elif profile_cutout:
        source_dir = source_dir / "ProfileCutout"
        destination += "/ProfileCutout"
    names = ("Standard", "Heavy", "Striker", "Grippy", "Slider", "Blocker", "Compact", "Bouncer", "Toppler")
    tasks = []
    skins = [7] if "-FlickOpsPortraits" in command else range(6)
    if "-FlickAllFinishes" in command:
        skins = range(8)
    for name in names:
        for skin in skins:
            source = source_dir / (name + "_" + str(skin) + ".png")
            if not source.is_file():
                raise RuntimeError("Missing model render: " + str(source))
            task = unreal.AssetImportTask()
            task.filename = str(source)
            task.destination_path = destination
            task.destination_name = "T_Puck_" + name + "_" + str(skin)
            task.automated = True
            task.replace_existing = True
            task.replace_existing_settings = True
            task.save = False
            tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for task in tasks:
        texture = unreal.load_asset(task.destination_path + "/" + task.destination_name)
        if not texture or not task.imported_object_paths:
            raise RuntimeError("Failed to import " + task.destination_name)
        texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        texture.set_editor_property("power_of_two_mode", unreal.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO)
        texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
        texture.set_editor_property("max_texture_size", 1024 if presentation or locker or hero or profile_cutout else 512)
        texture.set_editor_property("srgb", True)
        texture.set_editor_property("never_stream", False)
        texture.modify()
        if not unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False):
            raise RuntimeError("Failed to save " + task.destination_name)
    unreal.log(f"FLICK_PUCK_THUMBNAILS_IMPORTED {len(tasks)}")

if "-FlickAfterburnPortraits" in command:
    for option in ("", "-FlickLockerThumbnails", "-FlickPresentationThumbnails", "-FlickHeroThumbnails", "-FlickProfileCutoutThumbnails"):
        import_view(option + " -FlickAllFinishes")
    unreal.log("FLICK_AFTERBURN_IMPORTED 360")
else:
    import_view(command)
