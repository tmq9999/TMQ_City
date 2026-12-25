"""Generate TMQ office glazing, ceiling lights, and masked leaf material in Unreal Editor."""
import os
import unreal
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
folder = os.environ.get("TMQ_SCAN_DIR", os.path.join(os.path.dirname(__file__), "Scans"))
refresh = globals().get("rebuild_city")
def mat(name):
    if refresh:
        return refresh(name)
    return tools.create_asset(name, "/Game/City", unreal.Material, unreal.MaterialFactoryNew())
def pin(name):
    p = unreal.CustomInput()
    p.set_editor_property("input_name", name)
    return p
def make(cls, x, y):
    return lib.create_material_expression(m, cls, x, y)
def wire(a, b, key, out=""):
    if not lib.connect_material_expressions(a,out,b,key):
        raise RuntimeError("Could not connect " + key)
def connect(a, field, output=""):
    if not lib.connect_material_property(a,output,field):
        raise RuntimeError("Could not connect " + str(field))
def uv(idx, x, y):
    v=make(unreal.MaterialExpressionTextureCoordinate,x,y)
    v.set_editor_property("coordinate_index",idx)
    return v
def code(label, args, expr, x, y, scalar=False):
    n=make(unreal.MaterialExpressionCustom,x,y)
    n.set_editor_property("description",label)
    n.set_editor_property("inputs",[pin(s) for s in args])
    n.set_editor_property("output_type",unreal.CustomMaterialOutputType.CMOT_FLOAT1 if scalar else unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    n.set_editor_property("code",expr)
    for key,src in args.items(): wire(src,n,key)
    return n
def save():
    if not assets.save_loaded_asset(m,False):
        raise RuntimeError("Material could not be saved")
    unreal.log("TMQ saved " + m.get_path_name())
if refresh or not assets.does_asset_exist("/Game/City/M_OfficeGlass"):
    m=mat("M_OfficeGlass")
    m.set_editor_property("blend_mode",unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model",unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided",False)
    m.set_editor_property("translucency_pass",unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF)
    m.set_editor_property("disable_depth_test",False)
    eye=make(unreal.MaterialExpressionCameraVectorWS,-1620,-170)
    pos=uv(0,-1620,120)
    norm=uv(1,-1620,295)
    h=uv(2,-1620,480)
    color=make(unreal.MaterialExpressionVertexColor,-560,280)
    solar=make(unreal.MaterialExpressionVectorParameter,-780,-532)
    solar.set_editor_property("parameter_name","SunVector")
    solar.set_editor_property("default_value",unreal.LinearColor(-.654,.568,.5,1.))
    direction=code("Facade reflection with ground-plane parallax",
        {"Eye":eye,"XY":pos,"Outward":norm,"Elevation":h},"""
float3 V = normalize(Eye);
float3 P = float3(XY*10.,Elevation.x);
float along = dot(P.xy,Outward.yx);
float bay = along*4.1+Elevation.x*1.23;
float bow = .0023*sin(bay)+.0014*sin(1.8*bay+frac(Elevation.y)*19.);
float3 N = normalize(float3(Outward + bow*float2(-Outward.y,Outward.x), .002 + .0021*sin(Elevation.x*3.2-.41*along)));
float3 R = reflect(-V,N);
float travel = clamp(P.z/max(.04,-R.z),2.,220.);
float3 hit = P + R * travel;
float3 corrected = normalize(hit - float3(0.,-10.,11.5));
return normalize(lerp(R,corrected,.42*saturate(-R.z*5.)));
""",-1150,-190)
    env=make(unreal.MaterialExpressionTextureSampleParameterCube,-803,-140)
    cube=unreal.load_asset("/Engine/EngineResources/GrayLightTextureCube")
    env.set_editor_property("texture",cube)
    env.set_editor_property("parameter_name","TownReflection")
    env.set_editor_property("sampler_type",unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if cube.get_editor_property("srgb") else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    wire(direction,env,"UVs")
    night=make(unreal.MaterialExpressionScalarParameter,-820,761)
    night.set_editor_property("parameter_name","NightGlow")
    seconds=make(unreal.MaterialExpressionScalarParameter,-833,948)
    seconds.set_editor_property("parameter_name","ShowSeconds")
    pane=uv(3,-809,1164)
    with open(os.path.join(os.path.dirname(__file__),"TowerShow.ush"), encoding="utf-8") as common:
        show=common.read()
    reflection=code("Vinh An | glass, inhabited bays and changing light from the fins",
        {"Town":env,"Tint":color,"Ray":direction,"Elevation":h,"Solar":solar,"Night":night,
         "Seconds":seconds,"Pane":pane,"XY":pos,"Vdir":eye,"Facet":norm},"""
float3 R=normalize(Ray);
float3 env = max(Town.rgb,0.);
float day = smoothstep(-.14,.17,Solar.z);
float3 sky = float3(.046,.096,.145)+float3(.029,.075,.096)*saturate(.02*Elevation.x);
float3 mirror = env*float3(.81,.946,1.);
float glint = pow(saturate(dot(R,normalize(Solar.rgb))),1480.)*smoothstep(.01,.18,Solar.z);
float3 result = min(mirror,3.2)*lerp(.902,.486,Night) + (sky*.141 + Tint.rgb*.045)*(.081+.919*day) + float3(1,.83,.56)*glint*5.;
float h = Elevation.x;
""" + show + """
float floorID = floor(Elevation.y);
float levels = floor(floorID/32.);
floorID -= levels*32.;
if(floorID<.5 || Night<.003) return result;
// Each bay subtends a real furnished room. A softly illuminated rear plane
// shifts with the view vector, with a fixed shadow at sill and mullions.
float2 inward = float2(Facet.y,-Facet.x);
float2 view = float2(dot(inward,Vdir.xy),Vdir.z)/max(.38,abs(dot(Facet,Vdir.xy)));
float2 back = Pane - view*float2(.28,.15);
float2 bayCentre = local + inward*(Pane.x-.5)*.755;
float2 cell = floor(bayCentre*float2(.39,.41)+4.);
float seed = frac(dot(block,float2(.711,.227))+floorID*.617+dot(cell,float2(.359,.438)));
float side = dot(Facet,float2(.251,.417));
float occupancy = frac(floorID*.729+dot(block,float2(.314,.517))+side+.479*seed);
float gate = smoothstep(.058+.35*seed,.26+.39*seed,Night);
float3 lamp = lerp(float3(1.,.556,.243),float3(1.,.812,.601),smoothstep(.13,.51,seed));
lamp = lerp(lamp,float3(.505,.756,1.),smoothstep(.57,.79,seed));
float topLight = exp(-4.05*abs(back.y-.86));
float curtain = lerp(1.,.71+.21*cos(93.*Pane.y)*saturate(1.-fwidth(Pane.y)*23.),step(.78,seed));
float rim = smoothstep(.0,.12,min(Pane.x,1.-Pane.x))*smoothstep(.0,.21,Pane.y);
float pool = .38+.57*saturate(back.y)+topLight*(.61+.21*cos(back.x*6.28));
float level = (floorID<1.5?1.06:occupancy<.25?.049:.68+seed*.52);
float3 room = lamp*level*pool*curtain*(.56+.44*rim);
float edgeDistance = min(Pane.x,1.-Pane.x);
// Narrow vertical runs of addressable LEDs on the outer pane. Filter
// sub-pixel dots to their area average when the camera pulls away.
float2 ledUV = Pane*float2(6.,17.);
float2 d = abs(frac(ledUV)-.5);
float2 footprint = fwidth(ledUV);
float dotMask = 1.-smoothstep(.118,.31,length(d));
dotMask = lerp(dotMask,.147,smoothstep(.18,.84,max(footprint.x,footprint.y)));
float curtainWall = step(1.5,floorID);
float carrier = (.067+.95*ribbon+.18*tail+.23*echoWave)*curtainWall*(levels>=10.?1.:.63);
float3 meshLED = (programme*.88+float3(.026,.451,.92)*echoWave)*carrier*(dotMask*3.45+.276);
float halo = .075+.53*exp(-edgeDistance*10.)+.27*exp(-abs(Pane.y-.94)*7.);
float3 reflectedLED = chase*halo*(.76+.64*tail+1.12*ribbon);
float3 glowing = result + gate*room*(.55-.21*ribbon*curtainWall) + (meshLED+reflectedLED)*twilightGate;
if(levels>=10. && floorID>1.5) {
    float2 center = float2(dot(local,inward),h-(2.594+.8975*(levels-6.)));
    float star=insignia.goldStar(center/1.80);
    float3 flagLED=lerp(float3(2.61,.001,.001),float3(9.7,6.87,.033),star);
    glowing=lerp(glowing,.14*result+flagLED*(.63+dotMask*2.61),twilightGate*flagMix);
}
return glowing;
""",-310,-150)
    opacity=code("Fresnel transmittance",{"Eye":eye,"Outward":norm,"Elevation":h},"""
float facing = abs(dot(normalize(Eye),float3(Outward,0.)));
return saturate(.224 + .641 * pow(1.-saturate(facing),2.68) + .092*frac(Elevation.y));
""",-335,365,True)
    connect(reflection,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    connect(opacity,unreal.MaterialProperty.MP_OPACITY)
    save()
if not assets.does_asset_exist("/Game/City/M_OfficeLights"):
    m=mat("M_OfficeLights")
    m.set_editor_property("shading_model",unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided",True)
    c=make(unreal.MaterialExpressionVertexColor,-720,0)
    power=code("Warm office lighting",{"SourceColor":c},"return SourceColor.rgb*2.8;",-360,0)
    connect(power,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    save()
for material_name, prefix in [("M_Canopy","tree_small_02_leaves"),("M_Needles","pine_tree_01_twig")]:
    if not refresh and assets.does_asset_exist("/Game/City/"+material_name):
        continue
    m=mat(material_name)
    m.set_editor_property("blend_mode",unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("opacity_mask_clip_value",.205)
    m.set_editor_property("two_sided",True)
    srcs=[]
    for idx,name in enumerate([prefix+"_diff",prefix+"_alpha"]):
        task=unreal.AssetImportTask()
        for key,val in dict(filename=os.path.join(folder,name+".jpg"),destination_path="/Game/City",destination_name="T_"+name,automated=True,save=True,replace_existing=False).items():
            task.set_editor_property(key,val)
        if not assets.does_asset_exist("/Game/City/T_"+name):tools.import_asset_tasks([task])
        tex=assets.load_asset("/Game/City/T_"+name)
        t=make(unreal.MaterialExpressionTextureSample,-810,idx*355)
        t.set_editor_property("texture",tex)
        srcs.append(t)
    tint=make(unreal.MaterialExpressionVertexColor,-820,-270)
    twig=uv(1,-1080,726)
    wind=make(unreal.MaterialExpressionScalarParameter,-1090,912)
    wind.set_editor_property("parameter_name","WindSeconds")
    sky=make(unreal.MaterialExpressionScalarParameter,-990,-499)
    sky.set_editor_property("parameter_name","NightGlow")
    leaf=code("Chlorophyll variation along the branch",{"Albedo":srcs[0],"Tint":tint,"Twig":twig},"""
float light = .74+.292*Twig.x+.066*sin(Twig.y*9.73);
float3 pigment = lerp(float3(.89,1.08,1.08),float3(1.29,1.19,.83),.5+.5*sin(Twig.y*3.1));
return pow(max(Albedo.rgb,.001),.829) * Tint.rgb * pigment * light;
""",-391,-110)
    connect(leaf,unreal.MaterialProperty.MP_BASE_COLOR)
    fill=code("Light passing through thin foliage",{"LeafColor":leaf,"Night":sky},
              "return LeafColor.rgb*float3(.188,.185,.14)*lerp(1.,.035,Night);",-210,-240)
    connect(fill,unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    connect(srcs[1],unreal.MaterialProperty.MP_OPACITY_MASK,"R")
    flutter=code("Wind at the free tips, stem pinned",{"Twig":twig,"Seconds":wind},"""
float t = Seconds;
float a = Twig.y;
float gust = sin(t*1.93-a)+.51*sin(t*3.78-a*.73)+.17*sin(t*7.13-a*3.58);
float flick = sin(t*6.49-a*5.271)+.37*sin(t*9.2-a*7.11);
return Twig.x * float3(1.59*gust+.39*flick,-.42*gust+.31*flick,.38*gust+.29*flick);
""",-420,763)
    connect(flutter,unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    shine=make(unreal.MaterialExpressionConstant,-382,122)
    shine.set_editor_property("r",.76)
    connect(shine,unreal.MaterialProperty.MP_ROUGHNESS)
    save()
