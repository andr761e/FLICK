"""Run in Unreal after baking the motion fields."""
import unreal as u
from pathlib import Path
import runpy
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
src=root/'AssetDevelopment'
jobs=[]
for path in [src/f'Effects/Afterburn/T_Flick{name}.png' for name in ('Flow','Wave')]:
    assert path.is_file(),path
    job=u.AssetImportTask()
    job.filename=str(path)
    job.destination_path='/Game/Cosmetics/Trails'
    job.destination_name=path.stem
    job.automated=True
    job.replace_existing=True
    job.replace_existing_settings=True
    jobs.append(job)
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks(jobs)
for job in jobs:
    tex=u.load_asset(job.destination_path+'/'+job.destination_name)
    assert job.imported_object_paths and isinstance(tex,u.Texture2D)
    props=dict(srgb=False, compression_settings=u.TextureCompressionSettings.TC_MASKS,
               mip_gen_settings=u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE, never_stream=True)
    for k,v in props.items():
        tex.set_editor_property(k,v)
    assert u.EditorAssetLibrary.save_loaded_asset(tex,only_if_is_dirty=False)
runpy.run_path(str(root/'Tools/Build-FlickEffects.py'))
u.log('FLICK_FX_ART_READY')
