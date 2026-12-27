# Afterburn puck portraits

Nine archetypes share the same camera and light rig across Classic Blue, Classic Orange, Emerald, Amethyst, Crimson, Amber, Retro Arcade and Midnight Ops (finish indices 0 through 7). The first six finishes use ClassicBlue geometry. Each view has 72 PNGs and a source FBX hash manifest.

| Location | Resolution | Use |
| --- | --- | --- |
| Root | 512 x 384 | Transparent thumbnails, including match history |
| Locker | 768 x 768 | Reflective square crop for inventory and formation slots |
| Hero | 1024 x 768 | Wide reflective stage for the lineup inspector |
| Presentation | 1024 x 768 | Same stage for the lineup choices |
| ProfileCutout | 1024 x 768 | Transparent overlay for the identity card |

## Rebuilding from the project root

The Blender pass requires the local Afterburn production helpers in `Deliverables/Afterburn-Cinematic/Production` (stage.py and surface.py). Blender 5.3 renders a floor master and a transparent master per combination. The masters are cached under `Saved/AfterburnPortraits/{Hero,ProfileCutout}`. Move the relevant pair out of the cache before rerendering a changed mesh or finish. Move both cache folders before rebuilding the whole set.

```powershell
& 'C:/Program Files (x86)/Steam/steamapps/common/Blender/blender.exe' -b --factory-startup --python-exit-code 1 -P Tools/Render-FlickAfterburnPortraits.py
& ./Tools/Prepare-FlickAfterburnPortraits.ps1
& 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' "$pwd/FLICK.uproject" -run=pythonscript "-script=$pwd/Tools/Import-FlickPuckThumbnails.py" -FlickAfterburnPortraits -unattended -nop4 -nullrhi -nosound
```

Preparation checks master size and alpha before writing any source texture. Unreal imports streamable sRGB BC7 UI textures with mipmaps at the existing asset paths. No runtime scene capture is required.
