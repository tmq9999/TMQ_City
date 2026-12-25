"""Generate optional dusk materials without editing the daytime assets.

NightGlow is a continuous 0..1 day-to-night control. The district keeps its
usual rain and scan graph. Only TX1 tags with a negative U carry light data.
For window backs, TX1.V is the negative of a stable random number shared by
both triangles of one pane. Traffic uses the original TX2.Y lamp finish.
"""
import os
import unreal

with open(os.path.join(os.path.dirname(__file__), "TowerShow.ush"), encoding="utf-8") as common:
    show = common.read()

assets = unreal.EditorAssetLibrary
lib = unreal.MaterialEditingLibrary
folder = "/Game/City/"
refresh = globals().get("rebuild_city")


def copy_material(source, target):
    src, dst = folder + source, folder + target
    if refresh:
        if target == "M_EveningOfficeLights":
            mat = refresh(target)
            mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
            mat.set_editor_property("two_sided", True)
            return mat
        return assets.load_asset(dst)
    if assets.does_asset_exist(dst):
        unreal.log("Leaving existing evening asset intact: " + dst)
        return None
    if not assets.does_asset_exist(src):
        raise RuntimeError("Create the daytime material first: " + src)
    result = assets.duplicate_asset(src, dst)
    if not result or result.get_name() != target:
        raise RuntimeError("Failed to duplicate " + src + " as " + dst)
    return result


def node(material, kind, x, y):
    result = lib.create_material_expression(material, kind, x, y)
    if not result:
        raise RuntimeError("Cannot create material expression in " + material.get_name())
    return result


def channel(material, index, x, y):
    result = node(material, unreal.MaterialExpressionTextureCoordinate, x, y)
    result.set_editor_property("coordinate_index", index)
    return result


def parameter(material, x, y):
    result = node(material, unreal.MaterialExpressionScalarParameter, x, y)
    result.set_editor_property("parameter_name", "NightGlow")
    result.set_editor_property("default_value", 0.0)
    return result


def wire(source, target, pin):
    if not lib.connect_material_expressions(source, "", target, pin):
        raise RuntimeError("Could not connect evening input " + pin)


def emissive(material, title, inputs, code, y):
    result = node(material, unreal.MaterialExpressionCustom, -398, y)
    pins = []
    for key in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", key)
        pins.append(pin)
    result.set_editor_property("description", title)
    result.set_editor_property("inputs", pins)
    result.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    result.set_editor_property("code", code)
    for key, source in inputs.items():
        wire(source, result, key)
    if not lib.connect_material_property(result, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("Cannot connect emissive output on " + material.get_name())
    if not assets.save_loaded_asset(material, False):
        raise RuntimeError("Cannot save " + material.get_name())
    unreal.log("Saved evening material " + material.get_path_name())


district = copy_material("M_District", "M_EveningDistrict")
if district:
    fill=node(district,unreal.MaterialExpressionScalarParameter,-1370,-953)
    fill.set_editor_property("parameter_name","QuayFill")
    emissive(district, "Occupied rooms, civic clock and LED street heads", {
        "Metro":fill,
        "Paint":node(district,unreal.MaterialExpressionVertexColor,-1360,-705),
        "LightCode": channel(district, 1, -1150, -1310),
        "Pane": channel(district, 0, -1150, -1550),
        "ViewDir": node(district, unreal.MaterialExpressionCameraVectorWS, -1150, -1840),
        "Outward": node(district, unreal.MaterialExpressionPixelNormalWS, -1150, -2010),
        "Night": parameter(district, -1150, -1100),
    }, """
float stage = saturate(Night);
float item = round(-LightCode.x);
if (item == 2.) {
    // The die-cast head stays dark. Only the downward-facing diffuser glows.
    return float3(1., .734, .448) * (15.0 * smoothstep(.30,.455,stage));
}
if (item == 3.) {
    // Backlight the ivory dial, keeping the indices and hands opaque.
    return float3(1., .752, .49) * (1.22 * smoothstep(.188,.435,stage));
}
if (item == 4.) return float3(1.,.655,.271)*3.2*smoothstep(.11,.42,stage);
if (item == 5.) return float3(.52,.692,.75)*.24*smoothstep(.18,.41,stage);
if (item != 1.) return Paint.rgb*float3(.14,.186,.272)*Metro;
float seed = saturate(-LightCode.y);
float occupancy = frac(seed * 19.71 + .286);
float schedule = frac(seed * 37.91 + .631);
float tint = frac(seed * 71.03 + .292);
float power = frac(seed * 13.67 + .162);
// Some homes stay dark. Each occupied room fades on once, without temporal
// noise or brightness changes when the camera moves across a window.
float start = .105 + .707 * schedule;
float active = (occupancy < .718 ? 1. : 0.) * smoothstep(start,start+.089,stage);
float3 warm = lerp(float3(1.,.399,.143),float3(1.,.715,.401),tint);
float3 colour = tint > .868 ? float3(.806,.905,1.) : warm;
// The window backing stores frame-local UVs. A shallow virtual recess
// shifts the far wall, sill shadow and furniture as the viewer passes by.
float3 V = normalize(ViewDir);
float side = dot(V.xy,float2(Outward.y,-Outward.x));
float facing = max(.26,abs(dot(V,Outward)));
float2 room = Pane-.31*float2(side,V.z)/facing;
float rim = saturate(min(min(Pane.x,1.-Pane.x),min(Pane.y,1.-Pane.y))*9.5);
float falloff = .68+.32*rim;
float3 back = float3(.55,.504,.48)+float3(.38,.39,.39)*smoothstep(-.28,.95,room.y);
float recess = smoothstep(.025,.08,room.x)*(1.-smoothstep(.92,.975,room.x));
float lamp = exp(-4.7*abs(room.x-.22-.56*tint)-3.1*abs(room.y-.93));
float cabinet = (1.-smoothstep(.18,.22,room.y+.13*seed))*smoothstep(.17,.21,room.x)*step(.49,tint);
float blinds = lerp(1.,.78+.17*sin(102.*Pane.y)*saturate(1.-fwidth(Pane.y)*21.),step(.81,power));
float3 interior = (back*(.62+.38*recess)+lamp*1.01)*(1.-.82*cabinet)*blinds*falloff;
return colour * interior * ((.68+1.49*power*power)*active + .027*(1.-stage));
""", -1220)


coach = copy_material("M_Coachwork", "M_EveningCoachwork")
if coach:
    # Preserve the original cloud and town cubemap contributions in daylight.
    # The duplicated graph retains all bodywork, tyre, metal and window inputs.
    ray = node(coach, unreal.MaterialExpressionReflectionVectorWS, -1730, 1280)
    sky = node(coach, unreal.MaterialExpressionTextureSample, -1320, 1050)
    sky.set_editor_property("texture", assets.load_asset(folder + "T_Clouds"))
    sky.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    wire(ray, sky, "UVs")
    town = node(coach, unreal.MaterialExpressionTextureSampleParameterCube, -1320, 1460)
    cube = unreal.load_asset("/Engine/EngineResources/GrayLightTextureCube")
    town.set_editor_property("texture", cube)
    town.set_editor_property("parameter_name", "TownReflection")
    sampler = (unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if cube.get_editor_property("srgb")
               else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    town.set_editor_property("sampler_type", sampler)
    wire(ray, town, "UVs")
    emissive(coach, "Dusk clearcoat, dipped beams and tail lenses", {
        "TypeUV": channel(coach, 2, -940, 775),
        "Night": parameter(coach, -940, 943),
        "Body": node(coach, unreal.MaterialExpressionVertexColor, -940, 1150),
        "Sky": sky, "Town": town, "RayDir": ray,
        "Eye": node(coach, unreal.MaterialExpressionCameraVectorWS, -1270, 1850),
    }, """
float stage = saturate(Night);
float kind = round(TypeUV.y);
if (kind == 10.) {
    // Existing headlight and brake lenses share a finish ID. Their vertex
    // colours distinguish the cool white LEDs from the ruby tail lamps.
    float front = step(.35,Body.g);
    float3 led = lerp(float3(5.75,.095,.037),float3(17.5,16.3,13.8),front);
    return lerp(Body.rgb*.95,led,smoothstep(.19,.49,stage));
}
float3 horizon = lerp(float3(.021,.028,.026),min(Sky.rgb,1.9),smoothstep(-.17,.19,RayDir.z));
float facing=sqrt(saturate(.5+.5*dot(normalize(Eye),normalize(RayDir))));
float edge=pow(1.-facing,3.6);
float3 coat = kind==7. ? float3(.121,.159,.18)+.46*edge : kind==8. ? float3(.041,.045,.05)+.105*edge : kind==9.?.16:.004;
float3 env = lerp(horizon*lerp(1.,.024,stage),min(Town.rgb,1.82),.81);
return coat*env;
""", 1090)


fixtures = copy_material("M_OfficeLights", "M_EveningOfficeLights")
if fixtures:
    show_time = node(fixtures, unreal.MaterialExpressionScalarParameter, -1450, 300)
    show_time.set_editor_property("parameter_name", "ShowSeconds")
    emissive(fixtures, "Vinh An | animated curtain wall, brass coves and roof lanterns", {
        "Fixture": channel(fixtures, 1, -1410, 50),
        "Bay": channel(fixtures, 2, -1450, -371),
        "XY": channel(fixtures, 0, -1400, -155),
        "Seconds": show_time,
        "Night": parameter(fixtures, -1150, 453),
        "SourceColour": node(fixtures, unreal.MaterialExpressionVertexColor, -1150, 675),
        "ElevationUV": channel(fixtures, 3, -1150, 891),
    }, """
float h = abs(ElevationUV.y);
""" + show + """
float unitID = round(Fixture.x);
if(unitID>=6.) {
    if(unitID==6.) {
        float3 tone=SourceColour.rgb;
        float3 result=tone*1.93;
        if(Fixture.y>.5) {
            float2 centre=floor((XY*10.+.018)*float2(1.88,1.71));
            float key=frac(dot(centre,float2(.314,.431))+floor(h*1.21)*.712);
            float2 shade=abs(Bay-.5);
            float falloff=.62+.38*saturate(1.64-2.56*max(shade.x,shade.y));
            float interior=lerp(.28,1.,smoothstep(.02,.93,Bay.y));
            float furniture=smoothstep(.18,.239,Bay.y+.068*key)*smoothstep(.02,.108,1.-shade.x);
            float blinds=lerp(1.,.68+.24*cos(36.*Bay.y)*saturate(1.-fwidth(Bay.y)*5.),step(.73,key));
            float lamp=exp(-23.*abs(Bay.y-.834))*(.22+.81*smoothstep(.11,.4,Bay.x));
            result*=falloff*blinds*(.19+.83*furniture)*(.39+.69*interior+lamp*1.41);
            result+=float3(.002,.005,.008);
        }
        return result;
    }
    if(unitID==7.)return SourceColour.rgb*5.76;
    if(unitID==8.)return lerp(chase*3.6,float3(3.8,.018,.006),flagMix);
    if(unitID==10.)return lerp(float3(.018,.335,1.),float3(.968,.066,.447),.53+.47*cos(swing+.32))*3.2;
    // The screen occupies the actual facade, interrupted by its steel grid.
    float2 q=float2(-XY.y*10.-4.,h-20.165);
    float2 px=q*float2(14.,14.);
    float2 f=abs(frac(px)-.5);
    float leds=lerp(1.-smoothstep(.267,.493,length(f)),.465,smoothstep(.32,.94,max(fwidth(px).x,fwidth(px).y)));
    float star=insignia.goldStar(q/3.19);
    float3 redPanel=lerp(float3(.966,.001,.001),float3(3.42,1.97,.004),star);
    float laneMask=.22+.78*pow(.5+.5*cos(q.x*9.39),3.);
    float3 bars=chase*(.47+1.78*ribbon+tail)*laneMask+float3(.033,.015,.058);
    return lerp(bars,redPanel,flagMix)*(.249+leds*1.04)*(.853+.147*sin(q.x*18.1));
}
if(unitID>0.) {
    float3 metal = SourceColour.rgb*.372;
    float3 radiance = chase*(2.31+2.61*tail+6.02*ribbon+1.74*echoWave);
    if(unitID==2.) {
        // A fine line of warm white around setbacks, picking up the wave as it passes.
        radiance = lerp(float3(1.,.56,.208),chase,.74+.25*tail)*(2.75+3.71*ribbon);
    } else if(unitID==3.) {
        float curtain = .5+.5*cos(6.283185*(3.*clockPhase+dot(local,float2(.32,.25))-lane));
        radiance = lerp(programme,float3(.41,.87,1.),.14*curtain)*(2.8+6.5*curtain);
    } else if(unitID==4.) {
        float key = frac(dot(block,float2(.163,.313))+.618*floor(h*.565));
        float3 white = lerp(float3(1.,.56,.226),float3(.571,.808,1.),smoothstep(.37,.65,key));
        radiance = white*(key<.167?.12:1.18+1.24*key);
    } else if(unitID==5.) {
        // Soft aviation beacon, deliberately independent of the facade sequence.
        radiance=float3(1.,.021,.004)*(.58+17.*pow(saturate(.5+.5*cos(6.283185*Seconds*.6666667)),8.));
    }
    if(unitID<=3.)radiance=lerp(radiance,float3(3.68,.036,.014),flagMix*.86*step(6.,h));
    return lerp(metal,radiance,twilightGate);
}
float storey = floor(h*.54+.25);
float bias = frac(.377*storey+.146);
float gate = smoothstep(.111+.413*bias,.254+.413*bias,saturate(Night));
float3 colour = lerp(float3(1.,.71,.48),float3(1.,.905,.793),bias);
float3 day = SourceColour.rgb*2.8;
return lerp(day,colour*(5.7+3.1*bias),gate);
""", 580)
