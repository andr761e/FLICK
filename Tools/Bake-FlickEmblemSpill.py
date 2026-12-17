"""Blender background script. Bake the light footprint of each actual class inlay.
The inlays themselves stay geometric. The small shared mask shades the glass
underneath them without runtime lights, screen-space glow or additional draws.
"""
from pathlib import Path
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

root = Path(__file__).resolve().parents[1] / 'AssetDevelopment/Pucks'
# EFlickPieceArchetype order. Each 128 px tile spans 64 cm at Standard scale.
types = 'Standard Heavy Striker Grippy Slider Blocker Compact Bouncer Toppler'.split()
tile = 128
atlas = np.zeros((tile*4, tile*4), dtype=np.float32)


def blur(mask, sigma):
    offset = np.arange(-int(3*sigma), int(3*sigma)+1)
    weights = np.exp(-.5 * (offset/sigma)**2)
    weights /= weights.sum()
    for axis in (0, 1):
        mask = np.apply_along_axis(np.convolve, axis, mask, weights, 'same')
    return mask


for index, name in enumerate(types):
    bpy.ops.import_scene.fbx(filepath=str(root / 'ClassicBlue/exports' / (name+'.fbx')))
    obj, = [o for o in bpy.context.selected_objects if o.type == 'MESH']
    scale = .9 / obj.dimensions.x
    faces = [p.vertices[:] for p in obj.data.polygons
             if 'cyan center emblem' in obj.data.materials[p.material_index].name.lower()]
    tree = BVHTree.FromPolygons([(obj.matrix_world @ v.co)*scale for v in obj.data.vertices], faces)
    mask = np.zeros((tile, tile))
    for y, x in np.ndindex(mask.shape):
        origin = ((x-63.5)/200, (63.5-y)/200, 1.)
        mask[y,x] = tree.ray_cast(origin, (0,0,-1))[0] is not None
    assert mask.sum() > 100, name
    glow = .72*blur(mask, 2.8) + .55*blur(mask, 7.)
    row, col = divmod(index, 4)
    atlas[row*tile:(row+1)*tile, col*tile:(col+1)*tile] = np.clip(glow,0,1)
    bpy.data.objects.remove(obj, do_unlink=True)

image = bpy.data.images.new('EmblemSpill', width=tile*4, height=tile*4, alpha=False)
image.colorspace_settings.name = 'Non-Color'
pixels = np.ones((*atlas.shape,4), dtype=np.float32)
pixels[:,:,:3] = atlas[::-1,:,None]
image.pixels.foreach_set(pixels.ravel())
image.filepath_raw = str(root / 'EmblemSpill.png')
image.file_format = 'PNG'
image.save()

