"""Shared material expressions for the production puck importers."""
import unreal as u

edit = u.MaterialEditingLibrary


def optical_node(parent, code, **sources):
    node = edit.create_material_expression(parent, u.MaterialExpressionCustom)
    node.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT3)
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
float2 light = normalize(float2(.91,.42) + V.xy*.43);
float x = dot(radial,light);
float fan = saturate(4.*x*x*(1.-x*x));
float bands = .36 + .66*fan + .39*pow(fan,6.) + .31*pow(abs(x),28.);
float footprint = fwidth(r);
float grooves = sin(r*6.7 + .45*sin(r*2.7)) * (1.-smoothstep(.10,.43,footprint));
float polish = sin(r*2.35) * (1.-smoothstep(.28,1.15,footprint));
float finish = bands * (1.+.14*grooves+.07*polish);
// Narrow shadow and polished shoulder where the glass meets the bezel.
float lip = (r-27.) / max(.45,footprint);
finish *= 1.-.38*exp(-lip*lip)+.14*exp(-(lip-1.6)*(lip-1.6));
return Base.rgb * lerp(1.,finish,Gain*step(5.,P.z)*step(20.,r));
""", P=position, W=axis, V=edit.create_material_expression(parent,u.MaterialExpressionCameraVectorWS),
                        Base=base, Gain=gain)
