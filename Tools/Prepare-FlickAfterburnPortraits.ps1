# Convert clean Blender masters into the five existing Unreal source layouts.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$root = Split-Path $PSScriptRoot
$src = Join-Path $root 'Saved/AfterburnPortraits'
$dst = Join-Path $root 'AssetDevelopment/UI/PuckThumbnails'
$names = 'Standard','Heavy','Striker','Grippy','Slider','Blocker','Compact','Bouncer','Toppler'
$png = [Drawing.Imaging.ImageFormat]::Png
$manifest = foreach ($type in $names) {
    foreach ($skin in 0..7) {
        $line = switch ($skin) { 6 {'RetroArcade'} 7 {'MidnightOps'} default {'ClassicBlue'} }
        $hash = Get-FileHash "$root/AssetDevelopment/Pucks/$line/exports/$type.fbx"
        foreach ($view in 'Hero','ProfileCutout') {
            $image = [Drawing.Bitmap]::new("$src/$view/${type}_$skin.png")
            try {
                if ($image.Width -ne 1024 -or $image.Height -ne 768 -or
                    ($image.GetPixel(0,0).A -eq 0) -ne ($view -eq 'ProfileCutout') -or
                    $image.GetPixel(512,384).A -ne 255) { throw "Invalid master $view $type $skin" }
            } finally { $image.Dispose() }
        }
        [ordered]@{archetype=$type;skin=$skin;source_sha256=$hash.Hash.ToLowerInvariant()}
    }
}
foreach ($entry in $manifest) {
    $file = "$($entry.archetype)_$($entry.skin).png"
    Copy-Item "$src/Hero/$file" "$dst/Hero/$file" -Force
    Copy-Item "$src/Hero/$file" "$dst/Presentation/$file" -Force
    Copy-Item "$src/ProfileCutout/$file" "$dst/ProfileCutout/$file" -Force
    $stage = [Drawing.Bitmap]::new("$src/Hero/$file")
    $square = $stage.Clone([Drawing.Rectangle]::new(128,0,768,768),$stage.PixelFormat)
    $square.Save("$dst/Locker/$file",$png)
    $square.Dispose()
    $stage.Dispose()
    $cutout = [Drawing.Bitmap]::new("$src/ProfileCutout/$file")
    $small = [Drawing.Bitmap]::new(512,384)
    $g = [Drawing.Graphics]::FromImage($small)
    $g.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $g.PixelOffsetMode = [Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $g.DrawImage($cutout,0,0,512,384)
    $g.Dispose()
    $small.Save("$dst/$file",$png)
    $small.Dispose()
    $cutout.Dispose()
}
foreach ($view in '.','Hero','Locker','Presentation','ProfileCutout') {
    $manifest | ConvertTo-Json | Set-Content "$dst/$view/renders.json" -Encoding ASCII
}
