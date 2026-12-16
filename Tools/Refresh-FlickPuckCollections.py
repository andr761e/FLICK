"""Rebuild finishes, Ops geometry and all five portrait views after Blender renders.

Run via Unreal PythonScript with -FlickMaterialsOnly to retain existing Retro meshes.
"""
import runpy
from pathlib import Path
import unreal as u

tools = Path(__file__).resolve().parent
assert '-FlickMaterialsOnly' in u.SystemLibrary.get_command_line()
u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
for script in ('Build-FlickPuckFinish', 'Import-FlickRetroArcade', 'Import-FlickMidnightOps'):
    runpy.run_path(str(tools / (script + '.py')))
if '-FlickSkipStandardPortraits' not in u.SystemLibrary.get_command_line():
    runpy.run_path(str(tools / 'Import-FlickRetroArcadePortraits.py'))
    for view in ('', 'Hero', 'Presentation', 'Locker', 'ProfileCutout'):
        runpy.run_path(str(tools / 'Import-FlickPuckThumbnails.py'),
                       init_globals={'thumbnail_options': '-Flick' + view + 'Thumbnails'})
u.log('FLICK_COLLECTION_REFRESH_COMPLETE')
