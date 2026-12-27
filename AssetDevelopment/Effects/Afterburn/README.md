# FLICK effect art

Run from the project root in PowerShell. These are offline authoring steps. The game uses the imported assets in Content.

## Rebuild

```powershell
$blender = 'C:/Program Files (x86)/Steam/steamapps/common/Blender/blender.exe'
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
& $blender -b --factory-startup --python-exit-code 1 -P Tools/Bake-FlickEffectFields.py
& $editor "$pwd/FLICK.uproject" -run=pythonscript "-script=$pwd/Tools/Import-FlickEffectArt.py" -NullRHI -NoSound -NoSteam -Unattended -NoP4
```

- The bake writes linear masks. Flow packs noise, strands and a soft core. Wave packs pressure, spiral and plasma in RGB across 64 frames, ordered left to right then top to bottom. Keep the 8 by 8 layout and the 128-pixel tile size in sync with Tools/Shaders/FlickWave.hlsl.
- Spawn and knockout effects reuse the ring mesh. FlickWave.h offsets the quad's U coordinates to select a channel. MaskShape carries negative normalized time for this section only. The animation uses the existing effect clock.
- Locker symbols are drawn in Slate by SFlickCosmeticSwatch. The older Cycles images in AssetDevelopment/UI/EffectCards are reference art only.
- The import replaces both field textures, then rebuilds all five materials. Check each exit code and look for FLICK_FX_ART_READY in the Unreal log. Keep the imported assets and their source files together in version control.

## Verification

Run the editor tests for FLICK.Cosmetics, FLICK.UI.Locker, FLICK.Frontend.PreviewRecovery, FLICK.Replay.Cosmetics and FLICK.Replays.Clips. In Profile > Customize, hover a card, leave it and check the equipped effect returns. Click to equip. Check the preview across a full cycle with a non-standard display puck.

```powershell
python Tools/Benchmark-Flick.py --label EffectIdle --modes 3v3
python Tools/Benchmark-Flick.py --label EffectBurst --modes 3v3 --effect-stress
```

Use a fresh label per run. The stress case triggers three spawns and three knockouts every two seconds on a stationary 24-puck board. It measures local rendering with overlapping effects. Network play and moving trails require separate checks.
