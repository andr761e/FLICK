"""Rebuild finishes, Ops geometry and all five portrait views after Blender renders.

Run via Unreal PythonScript with -FlickMaterialsOnly to retain existing Retro meshes,
-FlickRebuildCollections for both full specialty collections, or -FlickFinishOnly
to update materials across all three sets without touching meshes or portraits.
Use -FlickPuckClass=Bouncer with -FlickRebuildCollections to limit mesh imports.
"""
import re
import runpy
from pathlib import Path
import unreal as u

tools = Path(__file__).resolve().parent
command = u.SystemLibrary.get_command_line()
assert any(flag in command for flag in ('-FlickMaterialsOnly', '-FlickRebuildCollections', '-FlickFinishOnly'))
target = re.search(r'(?:^|\s)-FlickPuckClass=(\w+)', command)
u.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
for script in ('Build-FlickPuckFinish', 'Import-FlickRetroArcade', 'Import-FlickMidnightOps'):
    runpy.run_path(str(tools / (script + '.py')), init_globals={'puck_class': target.group(1) if target else None})
if '-FlickSkipStandardPortraits' not in command and '-FlickFinishOnly' not in command:
    if '-FlickMaterialsOnly' in command:
        runpy.run_path(str(tools / 'Import-FlickRetroArcadePortraits.py'))
    for view in ('', 'Hero', 'Presentation', 'Locker', 'ProfileCutout'):
        runpy.run_path(str(tools / 'Import-FlickPuckThumbnails.py'),
                       init_globals={'thumbnail_options': '-Flick' + view + 'Thumbnails'})
u.log('FLICK_COLLECTION_REFRESH_COMPLETE')
