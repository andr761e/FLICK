// UV.x ranges 2..3, 4..5 and 6..7 select the three baked wave channels.
// The ring section supplies negative normalized time in MaskShape.
if (UV.x > 1.5) {
    float channel = floor(UV.x * .5);
    float2 localUV = UV - float2(channel * 2.,0.);
    float frame = saturate(-Shape) * 63.;
    float2 idx = float2(floor(frame),min(63.,floor(frame)+1.));
    float2 row = floor(idx/8.);
    float2 col = idx-row*8.;
    float2 tile = (localUV*127.+.5)/128.;
    float lod = clamp(log2(max(.01,128.*max(length(ddx(localUV)),length(ddy(localUV))))),0.,3.);
    float3 f0 = Texture2DSampleLevel(WaveAtlas,WaveAtlasSampler,(float2(col.x,row.x)+tile)/8.,lod).rgb;
    float3 f1 = Texture2DSampleLevel(WaveAtlas,WaveAtlasSampler,(float2(col.y,row.y)+tile)/8.,lod).rgb;
    float3 f = lerp(f0,f1,frac(frame));
    float value = channel < 1.5 ? f.r : channel < 2.5 ? f.g : f.b;
    return float4(1.,1.,1.,value*(1.-smoothstep(.91,.99,length(localUV*2.-1.))));
}
