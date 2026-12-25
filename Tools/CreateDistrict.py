"""Build the lit city material from Poly Haven's CC0 scans using Unreal Python."""
import os
import unreal
folder = os.environ.get("TMQ_SCAN_DIR", os.path.join(os.path.dirname(__file__), "Scans"))
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
def texture(name):
    path = "/Game/City/T_" + name
    if not assets.does_asset_exist(path):
        task = unreal.AssetImportTask()
        for key, val in dict(filename=os.path.join(folder, name + ".jpg"), destination_path="/Game/City",
                             destination_name="T_" + name, automated=True, save=True, replace_existing=False).items():
            task.set_editor_property(key, val)
        tools.import_asset_tasks([task])
    t = assets.load_asset(path)
    if not t:
        raise RuntimeError("Texture import failed " + path)
    return t
scans = [texture(n) for n in ["grass_ground", "aerial_grass_rock", "clean_asphalt",
                             "concrete_wall_006","brick_wall_001","roof_tiles","aerial_asphalt_01","asphalt_01"]]
def pin(name):
    p = unreal.CustomInput()
    p.set_editor_property("input_name", name)
    return p
def make(cls, x, y):
    return lib.create_material_expression(m, cls, x, y)
refresh = globals().get("rebuild_city")
name = "M_EveningDistrict" if refresh else "M_District"
if refresh or not assets.does_asset_exist("/Game/City/" + name):
    m = refresh(name) if refresh else tools.create_asset(name, "/Game/City", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("two_sided", True)
    node = make(unreal.MaterialExpressionCustom, -450, 0)
    names = ["Pigment", "PosUV", "Kind", "Surface", "Planar", "WetMask", "SmallGrass", "FieldScan",
             "AsphaltScan", "Plaster", "Brick", "Tiles", "RoadScan", "Aggregate"]
    node.set_editor_property("description", "Vinh An | weathering and vegetation")
    node.set_editor_property("inputs", [pin(n) for n in names])
    node.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    node.set_editor_property("code", """
float2 q = PosUV * 10.0;
float3 col = Pigment.rgb;
float code = round(Surface.y);
float3 grain = Texture2DSample(AsphaltScan, AsphaltScanSampler, q*.31).rgb;
float3 stone = Texture2DSample(Plaster,PlasterSampler,Planar*.303).rgb;
float3 s = Texture2DSample(SmallGrass, SmallGrassSampler, q*.21).rgb;
float3 b = Texture2DSample(FieldScan, FieldScanSampler, float2(.884*q.x+.467*q.y,-.467*q.x+.884*q.y)*.029).rgb;
float3 brick = Texture2DSample(Brick,BrickSampler,Planar*.61).rgb;
float3 roof = Texture2DSample(Tiles,TilesSampler,Planar*.66).rgb;
float3 worn = Texture2DSample(RoadScan,RoadScanSampler,q*.068).rgb;
float3 fine = Texture2DSample(Aggregate,AggregateSampler,q*.49).rgb;
float weather = clamp(.45 + dot(stone,float3(1.6,2.72,1.26)),.41,1.45);
float3 finish = col * lerp(1.,weather,(code==3.)?.87:(code==4.)?.93:.18);
if (code==1.) {
    float3 clay = brick / float3(.138,.074,.048);
    finish = col * clamp(lerp(1.,clay,.67),.21,1.62)*.86;
}
// Splashback on the bottom courses, mineral streaks from rain, and larger
// patches of faded render. All distances are in facade metres.
float age = Texture2DSample(Plaster,PlasterSampler,Planar*float2(.119,.077)+.37).g;
float streak = Texture2DSample(Plaster,PlasterSampler,Planar*float2(.85,.097)+.15).g;
if(code==1. || code==3.) {
    float risingDamp = 1.-smoothstep(.04,.34+.33*saturate(4.*streak),-Planar.y);
    float discoloration = clamp((age-.105)*1.21+(streak-.108)*.82,-.23,.186);
    finish *= (1.+discoloration)*lerp(float3(1.,1.,1.),float3(.57,.556,.472),risingDamp);
}
if (code==2.) {
    float3 clay = roof / float3(.439,.284,.164);
    float patina = clamp(.79+age*1.16+.22*streak,.65,1.25);
    finish = col * clamp(clay,.13,1.84)*.84*patina;
}
if (Kind.x>.5 || code==5.) {
    float2 stripe = abs(frac(q*.1+.5)-.5)*10.;
    float lateral = min(stripe.x,stripe.y);
    float tire = exp(-72.*pow(abs(abs(lateral-1.21)-.34),2.));
    float edge = smoothstep(1.96,2.49,lateral);
    float3 paved = float3(.95,.985,1.) * (grain*.33 + worn.g*.298 + fine.g*.23);
    paved *= (1.-tire*.198) * (.75+.56*edge);
    paved *= lerp(1.,.365,WetMask);
    finish = code==5. ? lerp(paved,col,saturate(.31+grain.r*4.2 + fine.g*1.36)) : paved;
}
if (Kind.y>.5 || code==6.) {
    float2 p = float2(q.x*.81-q.y*.586,q.x*.586+q.y*.81);
    float variation = .5+.22*sin(.048*p.x+.007*p.y)+.135*sin(.13*p.y+.11*p.x)+.11*cos(.019*p.y-.039*p.x);
    float3 meadow = lerp(float3(.058,.106,.043),float3(.175,.206,.076),variation+.27*(b.g-.11));
    meadow *= clamp(.25 + dot(s,float3(1.1,1.7,.8))+dot(b,float3(.9,1.32,.5)),.28,1.73);
    meadow += float3(.20,.10,.024)*max(0.,s.r-1.05*s.g);
    float3 ridge = lerp(float3(.032,.071,.054),float3(.169,.181,.093),variation);
    ridge *= clamp(.41+dot(b,float3(1.2,2.62,.6))+.63*s.g,.34,1.6);
    finish = code==6. ? ridge : meadow;
}
return finish;
""")
    v = make(unreal.MaterialExpressionVertexColor, -930, -240)
    uv = make(unreal.MaterialExpressionTextureCoordinate, -930, -60)
    kind = make(unreal.MaterialExpressionTextureCoordinate, -930, 95)
    kind.set_editor_property("coordinate_index", 1)
    rough = make(unreal.MaterialExpressionTextureCoordinate, -930, 218)
    rough.set_editor_property("coordinate_index", 2)
    planar = make(unreal.MaterialExpressionTextureCoordinate, -930, 334)
    planar.set_editor_property("coordinate_index", 3)
    def custom(args,shader,x,y,scalar=False):
        n=make(unreal.MaterialExpressionCustom,x,y)
        n.set_editor_property("inputs",[pin(k) for k in args])
        n.set_editor_property("output_type",unreal.CustomMaterialOutputType.CMOT_FLOAT1 if scalar else unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        n.set_editor_property("code",shader)
        for key,src in args.items():
            if not lib.connect_material_expressions(src,"",n,key):
                raise RuntimeError("Failed connecting " + key)
        return n
    wet=make(unreal.MaterialExpressionScalarParameter,-1440,100)
    wet.set_editor_property("parameter_name","RainFilm")
    wet.set_editor_property("default_value",.91)
    puddles=make(unreal.MaterialExpressionTextureObject,-1590,325)
    puddles.set_editor_property("texture",scans[6])
    moisture=custom({"WorldUV":uv,"Wetness":wet,"RoadMap":puddles},"""
float2 p=WorldUV*10.;
float2 edge=abs(frac(WorldUV+.5)-.5)*10.;
float curb=smoothstep(1.82,2.46,min(edge.x,edge.y));
float2 st=float2(p.x*.892-p.y*.452,p.y*.892+p.x*.452);
float patch=Texture2DSample(RoadMap,RoadMapSampler,st*.036).g;
float cloud=sin(.57*p.x+.47*p.y+.83*cos(p.y*1.53))*.087+.055*sin(2.6*p.y+.84*p.x);
return Wetness*(.18+.82*smoothstep(.21,.36,.52-.033-patch*2.58+cloud+.193*curb));
""",-770,275,True)
    nodes = [v, uv, kind, rough, planar,moisture]
    for i, tex in enumerate(scans):
        t = make(unreal.MaterialExpressionTextureObject, -940, 488+i*260)
        t.set_editor_property("texture", tex)
        nodes.append(t)
    for nm, src in zip(names, nodes):
        if not lib.connect_material_expressions(src, "", node, nm):
            raise RuntimeError("Cannot connect " + nm)
    if not lib.connect_material_property(node, "", unreal.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError("Cannot connect district color")
    reflectance=custom({"Face":rough,"Kind":kind,"Moisture":moisture},"""
float wet = saturate(Moisture);
if(Kind.x>.5)return lerp(.68,.057,pow(wet,.86));
if(round(Face.y)==4.)return lerp(.79,.345,wet);
if(round(Face.y)==5.)return lerp(.61,.14,wet);
return Face.x;
""",-257,470,True)
    lib.connect_material_property(reflectance,"",unreal.MaterialProperty.MP_ROUGHNESS)
    # Explicit texture samples let Unreal decode the BC5 normal maps before blending.
    params={"Kind":kind,"Face":rough,"Wet":moisture}
    for j,(label,asset,scale) in enumerate([("Stone","concrete_wall_006",.303),("Mortar","brick_wall_001",.61),
                                           ("Tile","roof_tiles",.66),("Road","asphalt_01",.49)]):
        image=texture(asset+"_Normal")
        image.set_editor_property("srgb",False)
        image.set_editor_property("compression_settings",unreal.TextureCompressionSettings.TC_NORMALMAP)
        assets.save_loaded_asset(image,False)
        tc=make(unreal.MaterialExpressionTextureCoordinate,-1750,925+j*300)
        tc.set_editor_property("coordinate_index",0 if label=="Road" else 3)
        tc.set_editor_property("u_tiling",scale*10 if label=="Road" else scale)
        tc.set_editor_property("v_tiling",scale*10 if label=="Road" else scale)
        normal=make(unreal.MaterialExpressionTextureSample,-1370,930+j*300)
        normal.set_editor_property("texture",image)
        normal.set_editor_property("sampler_type",unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        lib.connect_material_expressions(tc,"",normal,"UVs")
        params[label]=normal
    micro=custom(params,"""
float2 xy=float2(0.,0.);
float finish=round(Face.y);
if(Kind.x>.5||finish==5.)xy=Road.rg*lerp(.37,.032,Wet);
else if(finish==1.)xy=Mortar.rg*.85;
else if(finish==2.)xy=Tile.rg*.81;
else if(finish==3.||finish==4.)xy=Stone.rg*.53;
else if(finish==11.)xy=Road.rg*.075;
return normalize(float3(xy,1.));
""",-399,980)
    if not lib.connect_material_property(micro,"",unreal.MaterialProperty.MP_NORMAL):
        raise RuntimeError("Could not connect normal maps")
    if not assets.save_loaded_asset(m, False):
        raise RuntimeError("Failed to save M_District")
    unreal.log("TMQ district material created.")
