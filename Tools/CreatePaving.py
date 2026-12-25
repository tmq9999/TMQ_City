"""Create the street and two-sided flag materials in an Unreal Python commandlet."""
import os
import unreal

assets=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
lib=unreal.MaterialEditingLibrary
source=os.environ.get("TMQ_SCAN_DIR",os.path.join(os.path.dirname(__file__),"Scans"))
prop=unreal.MaterialProperty
refresh=globals().get("rebuild_city")

def begin(name):
    result=refresh(name) if refresh else tools.create_asset(name,"/Game/City",unreal.Material,unreal.MaterialFactoryNew())
    result.set_editor_property("two_sided",True)
    return result

def node(cls,x,y,**settings):
    result=lib.create_material_expression(m,cls,x,y)
    for k,v in settings.items():
        result.set_editor_property(k,v)
    return result

def finish():
    if not assets.save_loaded_asset(m,False):
        raise RuntimeError("Could not save "+m.get_name())
    unreal.log("TMQ created "+m.get_name())

def connect(a,b):
    if not lib.connect_material_property(a,"",b):
        raise RuntimeError("Failed connecting "+str(b))

def custom(title,inputs,code,x,y,scalar=False):
    pins=[]
    for key in inputs:
        p=unreal.CustomInput()
        p.set_editor_property("input_name",key)
        pins.append(p)
    typ=unreal.CustomMaterialOutputType
    result=node(unreal.MaterialExpressionCustom,x,y,description=title,inputs=pins,
                code=code,output_type=typ.CMOT_FLOAT1 if scalar else typ.CMOT_FLOAT3)
    for key,src in inputs.items():
        if not lib.connect_material_expressions(src,"",result,key):
            raise RuntimeError("Could not wire "+key)
    return result

def sample(name,scale,y):
    key="/Game/City/T_"+name
    if not assets.does_asset_exist(key):
        t=unreal.AssetImportTask()
        for k,v in dict(filename=os.path.join(source,name+".jpg"),destination_path="/Game/City",
                        destination_name="T_"+name,automated=True,save=True,replace_existing=False).items():
            t.set_editor_property(k,v)
        tools.import_asset_tasks([t])
    tex=assets.load_asset(key)
    if not tex:
        raise RuntimeError("Required scan missing "+key)
    kind=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
    if name.endswith("_Normal"):
        tex.set_editor_property("compression_settings",unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb",False)
        kind=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
    if name.endswith("_Rough"):
        tex.set_editor_property("compression_settings",unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property("srgb",False)
        kind=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
    assets.save_loaded_asset(tex,True)
    tc=node(unreal.MaterialExpressionTextureCoordinate,-2380,y,u_tiling=scale*10.,v_tiling=scale*10.)
    result=node(unreal.MaterialExpressionTextureSample,-2020,y,texture=tex,sampler_type=kind)
    lib.connect_material_expressions(tc,"",result,"UVs")
    return result

if refresh or not assets.does_asset_exist("/Game/City/M_StreetSurface"):
    m=begin("M_StreetSurface")
    pos=node(unreal.MaterialExpressionTextureCoordinate,-2350,-1120)
    lane=node(unreal.MaterialExpressionTextureCoordinate,-2350,-940,coordinate_index=1)
    color=node(unreal.MaterialExpressionVertexColor,-1400,-1230)
    rain=node(unreal.MaterialExpressionScalarParameter,-2350,-760,parameter_name="RainFilm",default_value=1.0)
    # UVs use metres. The water table is sampled separately from aggregate
    # grain, so puddles stay smooth and stationary at different camera heights.
    weather=custom("Wheel paths, roadside sediment and water depth",
        dict(Pos=pos,Lane=lane,Rain=rain),"""
struct StreetNoise {
    float noise(float2 p) {
        float2 j = floor(p), f = frac(p);
        f = f*f*(3.-2.*f);
        float4 a = j.x + 139.*j.y + float4(0.,1.,139.,140.);
        a = frac(a*.1031);
        a *= a+33.33;
        a = frac(a*(a+a));
        return lerp(lerp(a.x,a.y,f.x),lerp(a.z,a.w,f.x),f.y);
    }
};
StreetNoise field;
float2 p = Pos*10.;
float2 offset = abs(frac(Pos+.5)-.5)*10.;
float2 st = float2(.838*p.x-.546*p.y,.546*p.x+.838*p.y);
float2 distortion = float2(field.noise(st*.61+13.),field.noise(st*.82+92.))-.5;
float broad = field.noise((st+.64*distortion)*.55+26.4);
float fine = field.noise(st*2.26+.72*distortion+81.);
float2 lateral = offset.yx+.11*distortion;
float2 delta = abs(lateral-1.21)-.418;
float2 wheels = exp(-36.*delta*delta);
float mixXY = Lane.x>.5 ? 1. : Lane.x<-.5 ? 0. : smoothstep(-.82,.82,offset.x-offset.y);
float track = lerp(wheels.y,wheels.x,mixXY);
float dist = lerp(offset.x,offset.y,mixXY);
float edge = smoothstep(1.99,2.52,dist+.165*distortion.x);
float bed = .59*broad+.22*fine+.125*field.noise(st*5.8)+.065*field.noise(st*16.7)+.155*edge+.046*track;
float pool = smoothstep(.61,.775,bed);
return float3(track*(.52+.48*fine),edge,Rain*pool);
""",-1730,-910)
    broken=sample("asphalt_02",.231,-470)
    fine=sample("asphalt_01",.749,-180)
    stain=sample("aerial_asphalt_01",.080,110)
    verge=sample("worn_asphalt",.407,400)
    concrete=sample("concrete_pavement",.625,690)
    rough=sample("asphalt_02_Rough",.231,980)
    tarmac=sample("asphalt_02_Normal",.231,1270)
    grit=sample("asphalt_01_Normal",.749,1560)
    blocks=sample("concrete_pavement_Normal",.625,1850)
    base=custom("Scanned aggregate, weathered paint, kerbstones and staggered pavers",
        dict(Pigment=color,Lane=lane,Pos=pos,Weather=weather,Rain=rain,Cracks=broken,Grain=fine,Stains=stain,
             LeafLitter=verge,Paver=concrete,Profile=rough),"""
float3 dye=Pigment.rgb;
float tyre=Weather.x,edge=Weather.y,pool=Weather.z;
float wear=clamp((Stains.g-.123)*4.3,-.47,.48);
float grime=clamp((Grain.g-.082)*3.,-.22,.24);
float3 block=Paver.rgb*float3(.95,1.09,1.25);
float2 p=Pos*10.;
float2 foot=abs(frac(Pos+.5)-.5)*10.;
float2 pixel=fwidth(p);
if(Lane.y>2.5) {
    // Open joints between stone flags, with individual slab variation.
    float2 tileIndex=floor(p*1.25);
    float seed=frac(dot(frac(tileIndex*float2(.7549,.5698)),float2(19.719,71.523)));
    float2 seam=.5-abs(frac(p*1.25)-.5);
    float2 cut=1.-smoothstep(.001,.011+pixel*1.25,seam);
    float joint=max(cut.x,cut.y)*saturate(1.-max(pixel.x,pixel.y)*10.);
    float3 tile=block*(.67+1.03*dye)*(.86+.23*seed+wear*.65+grime*.38);
    return tile*(1.-.15*Rain-.21*pool)*(1.-joint*.44);
}
if(Lane.y>1.5) {
    float3 curb=dye*clamp(.56+2.8*Grain.g+1.55*Stains.g+wear*.42,.40,1.52);
    return curb*(1.-.17*Rain-.22*pool)*(.947+clamp(Profile.r-.73,-.22,.16));
}
float3 tone=float3(.95,.991,1.045);
float3 stones=Cracks.rgb*.49+Grain.rgb*.31+Stains.rgb*.2;
float3 asphalt=lerp(stones.ggg,stones,.52)*tone*(.721+wear*.82+grime*.39);
asphalt*=1.-.335*tyre;
// Narrow resurfacing seams follow the traffic lanes. Uneven sealant
// and restrained edge breakup keep the repair from reading as paint.
float across=Lane.x>.5?foot.y:foot.x;
float along=Lane.x>.5?p.x:p.y;
float dist=abs(across-1.825-.027*sin(along*2.1)-.024*wear-.019*grime);
float aa=max(.006,fwidth(dist));
float repair=(1.-smoothstep(.003,.009+aa,dist))*smoothstep(.19,.68,sin(.4*along+2.7*wear));
asphalt*=1.-.41*repair*abs(Lane.x)*saturate(.024/aa);
float3 dirt=LeafLitter.rgb*float3(1.22,1.49,1.75);
asphalt=lerp(asphalt,dirt,edge*.435);
asphalt*=1.-.29*edge*saturate(.65+.6*grime+.42*wear);
asphalt*=1.-Rain*.24-pool*.36;
if(Lane.y>.5) {
    float binder=.32*wear+.5*grime+(Cracks.g-.091)*2.6+(Grain.g-.082)*1.3;
    float coverage=smoothstep(-.185,.125,binder+.058-.154*tyre);
    float pit=smoothstep(.89,.984,Profile.r);
    float3 paint=dye*(.77+.34*wear+.30*grime-.118*tyre-.08*Rain-.15*pool);
    return lerp(asphalt,paint,(.095+.905*coverage)*(1.-pit*.89));
}
return asphalt;
""",-642,-522)
    connect(base,prop.MP_BASE_COLOR)
    micro=custom("Wet aggregate softens under a continuous film",
           dict(Lane=lane,Weather=weather,Rain=rain,Tar=tarmac,Detail=grit,Pavers=blocks),"""
float2 slope=Tar.rg*.465+Detail.rg*.436;
if(Lane.y>2.5)slope=Pavers.rg*.63;
else if(Lane.y>1.5)slope=Detail.rg*.52;
else if(Lane.y>.5)slope*=.63;
float smoothFilm=1.-Rain*.14-Weather.z*.77;
return normalize(float3(slope*smoothFilm,1.));
""",-635,829)
    connect(micro,prop.MP_NORMAL)
    glossy=custom("Gloss follows standing water and polished tyre paths",
        dict(Lane=lane,Weather=weather,Rain=rain,Profile=rough),"""
float dry=.774+.39*(Profile.r-.806)-.104*Weather.x;
if(Lane.y>1.5)return .82-.17*Rain-.20*Weather.z;
if(Lane.y>.5)dry=.63-.064*Weather.x;
return lerp(dry-.197*Rain,.129,Weather.z);
""",-635,94,True)
    connect(glossy,prop.MP_ROUGHNESS)
    finish()

if refresh or not assets.does_asset_exist("/Game/City/M_FlagCloth"):
    m=begin("M_FlagCloth")
    color=node(unreal.MaterialExpressionVertexColor,-1230,-411)
    tc=node(unreal.MaterialExpressionTextureCoordinate,-1130,40)
    eye=node(unreal.MaterialExpressionCameraVectorWS,-1150,220)
    # Vertex normals are supplied by the cloth solver. Use the pixel normal
    # for view-dependent sheen to keep this graph valid in the pixel shader.
    normal=node(unreal.MaterialExpressionPixelNormalWS,-1150,564)
    base=custom("Dyed cloth with seam stitching",dict(Dye=color,Tex=tc),"""
float2 q=abs(Tex-.5);
float seam=max(q.x-.487,q.y-.481);
float twill=sin(Tex.x*892.)*sin(Tex.y*594.);
float alias=saturate(1.-max(fwidth(Tex.x)*142.,fwidth(Tex.y)*95.));
float stitches=(1.-smoothstep(.0006,.0024,abs(seam)))*(.72+.28*cos((Tex.x+Tex.y)*530.));
return Dye.rgb*(.855+.072*twill*alias-.19*stitches);
""",-598,-480)
    connect(base,prop.MP_BASE_COLOR)
    solar=node(unreal.MaterialExpressionVectorParameter,-1070,865,parameter_name="SunVector",
               default_value=unreal.LinearColor(-.654,.568,.5,1.))
    fill=custom("Light transmitted through thin red and gold fibres",dict(Dye=color,Eye=eye,N=normal,Solar=solar),"""
float rim=pow(1.-abs(clamp(dot(Eye,N),-1.,1.)),3.);
float sun=abs(dot(normalize(Solar.rgb),N));
float daylight=smoothstep(-.138,.14,Solar.z);
return Dye.rgb*(.035+daylight*(.112+.146*sun))+float3(.035,.027,.021)*rim;
""",-603,320)
    connect(fill,prop.MP_EMISSIVE_COLOR)
    connect(node(unreal.MaterialExpressionConstant,-316,82,r=.814),prop.MP_ROUGHNESS)
    finish()

if not assets.does_asset_exist("/Game/City/M_Signals"):
    m=begin("M_Signals")
    m.set_editor_property("shading_model",unreal.MaterialShadingModel.MSM_UNLIT)
    code=node(unreal.MaterialExpressionTextureCoordinate,-1050,-210,coordinate_index=1)
    color=node(unreal.MaterialExpressionVertexColor,-1050,-420)
    x=node(unreal.MaterialExpressionScalarParameter,-1050,10,parameter_name="SignalX",default_value=2.)
    y=node(unreal.MaterialExpressionScalarParameter,-1050,198,parameter_name="SignalY",default_value=0.)
    lamps=custom("Intersection signal lenses",dict(Lens=code,Dye=color,PhaseX=x,PhaseY=y),"""
float active=1.-saturate(abs(lerp(PhaseY,PhaseX,Lens.x)-Lens.y));
return Dye.rgb*(.022+1.87*active)+.003;
""",-458,-92)
    connect(lamps,prop.MP_EMISSIVE_COLOR)
    finish()
