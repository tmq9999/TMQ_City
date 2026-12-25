"""Clear-coat vehicle paint and distant tree clusters for TMQ City."""
import unreal

assets=unreal.EditorAssetLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
lib=unreal.MaterialEditingLibrary
refresh=globals().get("rebuild_city")
def make(cls,x,y):
    return lib.create_material_expression(m,cls,x,y)
def surface(name):
    if refresh:
        return refresh(name)
    return tools.create_asset(name,"/Game/City",unreal.Material,unreal.MaterialFactoryNew())
def connect(src,prop):
    if not lib.connect_material_property(src,"",prop):
        raise RuntimeError("Cannot connect " + str(prop))
def expression(args,shader,x,y,scalar=False):
    node=make(unreal.MaterialExpressionCustom,x,y)
    pins=[]
    for name in args:
        p=unreal.CustomInput()
        p.set_editor_property("input_name",name)
        pins.append(p)
    node.set_editor_property("inputs",pins)
    node.set_editor_property("output_type",unreal.CustomMaterialOutputType.CMOT_FLOAT1 if scalar else unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    node.set_editor_property("code",shader)
    for key,src in args.items():
        if not lib.connect_material_expressions(src,"",node,key):
            raise RuntimeError("Cannot connect " + key)
    return node
def save():
    if not assets.save_loaded_asset(m,False):
        raise RuntimeError("Cannot save " + m.get_name())
if refresh or not assets.does_asset_exist("/Game/City/M_Coachwork"):
    m=surface("M_EveningCoachwork" if refresh else "M_Coachwork")
    m.set_editor_property("two_sided",True)
    color=make(unreal.MaterialExpressionVertexColor,-1200,-570)
    uv=make(unreal.MaterialExpressionTextureCoordinate,-1200,200)
    uv.set_editor_property("coordinate_index",2)
    ray=make(unreal.MaterialExpressionReflectionVectorWS,-1560,-258)
    field=make(unreal.MaterialExpressionTextureSample,-1170,-245)
    field.set_editor_property("texture",assets.load_asset("/Game/City/T_Clouds"))
    field.set_editor_property("sampler_type",unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    lib.connect_material_expressions(ray,"",field,"UVs")
    town=make(unreal.MaterialExpressionTextureSampleParameterCube,-1170,434)
    cube=unreal.load_asset("/Engine/EngineResources/GrayLightTextureCube")
    town.set_editor_property("texture",cube)
    town.set_editor_property("parameter_name","TownReflection")
    town.set_editor_property("sampler_type",unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if cube.get_editor_property("srgb") else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    lib.connect_material_expressions(ray,"",town,"UVs")
    # Raster interpolation of a constant UV tag may produce e.g. 6.9999995.
    # Round it before selecting a finish to prevent bright speckles on glass.
    profile=make(unreal.MaterialExpressionTextureCoordinate,-1220,-870)
    profile.set_editor_property("coordinate_index",3)
    plan=make(unreal.MaterialExpressionTextureCoordinate,-1220,-1080)
    base=expression({"ColorIn":color,"TypeUV":uv,"Profile":profile,"Plan":plan},"""
float kind=round(TypeUV.y);
if(kind==7.) return ColorIn.rgb*.094;
float2 p=Plan*10.;
float z=abs(Profile.y);
float grain=frac(52.982*frac(dot(floor(p*351.+z*697.),float2(.06711,.00583))));
float dirt=(1.-smoothstep(.09,.319,z+grain*.032))*(.69+.31*cos(p.x*15.+p.y*7.));
float3 tone=ColorIn.rgb*(kind==8.?.821:kind==9.?.75:.86);
if(kind==8. || kind==0.) tone=lerp(tone,float3(.105,.079,.056),dirt*(.135+grain*.122));
return tone;
""",-450,-590)
    connect(base,unreal.MaterialProperty.MP_BASE_COLOR)
    gloss=expression({"TypeUV":uv,"Profile":profile},"""
float kind=round(TypeUV.y);
float silt=1.-smoothstep(.13,.36,abs(Profile.y));
return kind==7.?.173:kind==9.?.213:kind==8.?.246+.127*silt:max(TypeUV.x,.23);
""",-430,55,True)
    connect(gloss,unreal.MaterialProperty.MP_ROUGHNESS)
    spec=expression({"TypeUV":uv},"return round(TypeUV.y)==7.?.166:.43;",-440,-88,True)
    connect(spec,unreal.MaterialProperty.MP_SPECULAR)
    reflectance=expression({"TypeUV":uv},"float t=round(TypeUV.y); return t==9.?.78:t==8.?.26:.018;",-440,-364,True)
    connect(reflectance,unreal.MaterialProperty.MP_METALLIC)
    reflection=expression({"TypeUV":uv,"Sky":field,"Town":town,"R":ray,"Body":color},"""
float3 horizon=lerp(float3(.021,.028,.026),min(Sky.rgb,1.9),smoothstep(-.17,.19,R.z));
float3 clearcoat=lerp(horizon,min(Town.rgb,1.54),.68);
float t=round(TypeUV.y);
float3 coat=t==7.?float3(.195,.24,.272):t==8.?float3(.065,.065,.065):float3(.009,.009,.009);
return (t==10.)?Body.rgb*.95:coat*clearcoat;
""",-388,255)
    connect(reflection,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    save()
if refresh or not assets.does_asset_exist("/Game/City/M_Forest"):
    m=surface("M_Forest")
    m.set_editor_property("two_sided",True)
    m.set_editor_property("blend_mode",unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("shading_model",unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("opacity_mask_clip_value",.32)
    color=make(unreal.MaterialExpressionVertexColor,-1080,-330)
    uv=make(unreal.MaterialExpressionTextureCoordinate,-1000,30)
    leaf=make(unreal.MaterialExpressionTextureObject,-1040,260)
    leaf.set_editor_property("texture",assets.load_asset("/Game/City/T_tree_small_02_leaves_alpha"))
    mask=expression({"Coord":uv,"Atlas":leaf},"""
float2 p=Coord*2.-1.;
float2 q=frac(Coord*float2(4.,2.6)+float2(p.y*.83,.27*p.x));
float2 r=frac(Coord.yx*float2(3.1,2.)+float2(1.6*p.x,.19*p.y));
float a=Texture2DSample(Atlas,AtlasSampler,float2(.55,.025)+q*float2(.28,.581)).r;
float b=Texture2DSample(Atlas,AtlasSampler,float2(.55,.025)+r*float2(.28,.581)).r;
float rim=1.-dot(p,p)*1.04+.17*sin(p.x*14.+p.y*9.)-.149*sin(p.y*22.-p.x*15.);
return rim+.76*(a+b-.67);
""",-504,35,True)
    connect(mask,unreal.MaterialProperty.MP_OPACITY_MASK)
    night=make(unreal.MaterialExpressionScalarParameter,-1060,-535)
    night.set_editor_property("parameter_name","NightGlow")
    base=expression({"Pigment":color,"Coord":uv,"Foliage":mask,"Night":night},"""
float light=.30+.60*(1.-Coord.y)+.23*saturate(Foliage);
float3 dusk=lerp(float3(.058,.091,.054),float3(.011,.018,.026),Night);
return light*dusk*(.28+Pigment.rgb*.98);
""",-309,-280)
    connect(base,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    save()
