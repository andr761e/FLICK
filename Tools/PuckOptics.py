"""Shared material expressions for the production puck importers."""
import unreal as u
from pathlib import Path

edit = u.MaterialEditingLibrary


def optical_node(parent, code, output_type=u.CustomMaterialOutputType.CMOT_FLOAT3, **sources):
    node = edit.create_material_expression(parent, u.MaterialExpressionCustom)
    node.set_editor_property('output_type', output_type)
    node.set_editor_property('code', code)
    inputs = []
    for key in sources:
        entry = u.CustomInput()
        entry.set_editor_property('input_name', key)
        inputs.append(entry)
    node.set_editor_property('inputs', inputs)
    for key, source in sources.items():
        assert edit.connect_material_expressions(source, '', node, key)
    return node


def emblem_spill(parent, position, arcade=False):
    """One filtered lookup for the light reflected under the actual metal inlay."""
    folder = '/Game/Cosmetics/Pucks'
    name = 'T_EmblemSpill'
    path = folder + '/' + name
    if not u.EditorAssetLibrary.does_asset_exist(path) or (
            not arcade and '-FlickRebakeEmblems' in u.SystemLibrary.get_command_line()):
        root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
        task = u.AssetImportTask()
        task.filename = str(root/'AssetDevelopment/Pucks/EmblemSpill.png')
        task.destination_path = folder
        task.destination_name = name
        task.automated = task.replace_existing = True
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        tex = u.load_asset(path)
        tex.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property('srgb', False)
        tex.set_editor_property('mip_gen_settings', u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
        assert u.EditorAssetLibrary.save_loaded_asset(tex, only_if_is_dirty=False)
    tile = edit.create_material_expression(parent, u.MaterialExpressionScalarParameter)
    tile.set_editor_property('parameter_name', 'EmblemTile')
    tile.set_editor_property('use_custom_primitive_data', True)
    tile.set_editor_property('primitive_data_index', 5)
    # FBX flips local Y. The packed XY channels retain Blender coordinates.
    code = '''
float row = floor(Index*.25);
float2 tile = float2(Index-4.*row,row);
return (tile+.5+clamp(P.xy/64.,-.48,.48)*float2(1.,Y_SIGN))*.25;
'''.replace('Y_SIGN', '-1.' if arcade else '1.')
    uv = optical_node(parent, code, u.CustomMaterialOutputType.CMOT_FLOAT2, P=position, Index=tile)
    sample = edit.create_material_expression(parent, u.MaterialExpressionTextureSample)
    sample.set_editor_property('texture', u.load_asset(path))
    sample.set_editor_property('sampler_type', u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    assert edit.connect_material_expressions(uv, '', sample, 'UVs')
    return sample


def brushed_ring(parent, position, base, gain):
    # Project the ring radius into world space so the highlights stay aligned
    # with the studio when a puck spins. Filter both machining scales separately.
    axis = edit.create_material_expression(parent, u.MaterialExpressionTransform)
    axis.set_editor_property('transform_source_type', u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    axis.set_editor_property('transform_type', u.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    assert edit.connect_material_expressions(position, '', axis, '')
    return optical_node(parent, r"""
if (Gain == 0.) return Base.rgb;
float r = length(P.xy);
float2 radial = W.xy / max(length(W.xy), .001);
float2 light = normalize(float2(.91,.42) + V.xy*.48);
float x = dot(radial,light);
float fan = saturate(4.*x*x*(1.-x*x));
// Two softboxes reflected across the circular brush. Broad dark sectors
// keep the metal readable even when the arena fills the top reflection.
float bands = .22 + .51*fan + .53*pow(fan,5.) + .22*pow(abs(x),18.);
float footprint = fwidth(r);
float grooves = sin(r*8.1 + .85*sin(r*3.1)) * (1.-smoothstep(.10,.36,footprint));
float polish = sin(r*3.75+.42*sin(r*1.83)) * (1.-smoothstep(.23,.82,footprint));
float finish = bands * (1.+.18*grooves+.105*polish);
// Narrow shadow and polished shoulder where the glass meets the bezel.
float lip = (r-27.) / max(.45,footprint);
finish *= 1.-.48*exp(-lip*lip)+.21*exp(-(lip-1.6)*(lip-1.6));
float3 tint = lerp(float3(.78,.89,1.),float3(1.,.945,.84),.5+.5*dot(radial,float2(.8,.6)));
return Base.rgb * lerp(1.,finish*tint,Gain*step(5.,P.z)*step(20.,r));
""", P=position, W=axis, V=edit.create_material_expression(parent,u.MaterialExpressionCameraVectorWS),
                        Base=base, Gain=gain)
