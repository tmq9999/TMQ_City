"""Generate the optional Vinh An time-lapse sky from the project's HDR sky."""
import unreal

lib = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
path = "/Game/City/M_DaySky"
material = assets.load_asset(path) if assets.does_asset_exist(path) else None
if material:
    lib.delete_all_material_expressions(material)
else:
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_DaySky", "/Game/City", unreal.Material, unreal.MaterialFactoryNew())
material.set_editor_property("two_sided", True)
material.set_editor_property("is_sky", True)
material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)


def make(cls, x, y):
    return lib.create_material_expression(material, cls, x, y)


def scalar(name, y):
    node = make(unreal.MaterialExpressionScalarParameter, -1700, y)
    node.set_editor_property("parameter_name", name)
    return node


def custom(pins, code, x):
    node = make(unreal.MaterialExpressionCustom, x, 0)
    inputs = []
    for name in pins:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        inputs.append(pin)
    node.set_editor_property("inputs", inputs)
    node.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    node.set_editor_property("code", code)
    for name, source in pins.items():
        if not lib.connect_material_expressions(source, "", node, name):
            raise RuntimeError("Missing sky input " + name)
    return node


eye = make(unreal.MaterialExpressionCameraVectorWS, -1700, -290)
time = scalar("DayPhase", 130)
sun = make(unreal.MaterialExpressionVectorParameter, -1160, 550)
sun.set_editor_property("parameter_name", "SunVector")
sun.set_editor_property("default_value", unreal.LinearColor(0, 1, .25, 1))
ray = custom({"Eye": eye, "Phase": time}, """
float3 r = -normalize(Eye);
// Project the wind onto the cloud layer. Its apparent speed drops toward the
// horizon. A slower rotation keeps distant clouds moving along the skyline.
float dt = Phase-.48;
float a = -.75*dt;
float2 p = float2(r.x*cos(a)-r.y*sin(a),r.x*sin(a)+r.y*cos(a));
p += float2(2.04,.28)*dt*max(0.,r.z);
return normalize(float3(p,r.z*1.18));
""", -1260)
clouds = make(unreal.MaterialExpressionTextureSample, -882, 62)
clouds.set_editor_property("texture", assets.load_asset("/Game/City/T_Clouds"))
clouds.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
if not lib.connect_material_expressions(ray, "", clouds, "UVs"):
    raise RuntimeError("Sky projection failed")

metro=scalar("HarbourGlow",946)
sky = custom({"Eye": eye, "Cloud": clouds, "Solar": sun, "Phase": time, "Metro":metro}, """
float3 r = -normalize(Eye);
float h = max(0., r.z);
float3 s = normalize(Solar.rgb);
float altitude = s.z;
float sep = length(r-s);
float day = smoothstep(-.035,.34,altitude);
float blueHour = smoothstep(-.175,-.038,altitude);
float twilight = smoothstep(-.145,.014,altitude)*(1.-smoothstep(.015,.31,altitude));
float west = smoothstep(.42,.65,Phase);
float horizon = exp(-h*5.45);
float3 hdr = max(.001,Cloud.rgb);
float3 normalSky = min(hdr*float3(1.22,1.35,1.48),2.85);
float density = smoothstep(.245,.79,hdr.r*1.25+.23*hdr.g-.1*hdr.b);
float detail = clamp(dot(hdr,float3(.4,.43,.17)),.06,1.65);
float3 blue = lerp(float3(.006,.014,.043),float3(.032,.075,.211),blueHour);
float3 afterglow = lerp(float3(.045,.047,.086),float3(.91,.265,.102),blueHour);
float3 sky = lerp(blue,afterglow,horizon);
sky += density * (.46 + .6*detail) * lerp(float3(.011,.014,.024),float3(.195,.111,.154),blueHour);
// Amber light near the sun fades into the pink band opposite it at dusk.
float sunward = exp(-sep*1.73);
float3 amber = lerp(float3(1.46,.554,.149),float3(1.05,.282,.173),west);
float3 tint = amber * (.026+.88*horizon+1.23*sunward);
sky += twilight * (tint * (.45 + 1.62*density*detail) + float3(.057,.012,.065));
float3 daylight = normalSky * lerp(float3(1.25,.815,.67),float3(1.,1.,1.),smoothstep(.035,.36,altitude));
sky = lerp(sky,daylight,day);
float exposed = smoothstep(-.014,.007,altitude)*(1.-smoothstep(.6,1.28,detail)*.87);
float3 sunlight = lerp(float3(1.,.425,.098),float3(1.,.944,.831),smoothstep(.04,.38,altitude));
float disk = 1.-smoothstep(.009,.0106,sep);
sky += exposed * sunlight * (disk*21. + 2.9*exp(-sep*38.) + .6*exp(-sep*6.9));
// Faint, spatially fixed pinpoints above the night haze.
float2 starUV = r.xz/max(.19,abs(r.y))*104.;
float2 cell = floor(starUV);
float3 v = frac(cell.xyx*float3(.1031,.1030,.0973));
v += dot(v,v.yzx+33.33);
float3 seed = frac((v.xxy+v.yzz)*v.zyx);
float star = 1.-smoothstep(.017,.083,length(frac(starUV)-seed.xy*.72-.14));
sky += star*step(.982,seed.z)*(.2+.82*seed.y)*(1.-blueHour)*(1.-density)*smoothstep(.12,.38,h);
float3 citySky=lerp(float3(.0024,.012,.041),float3(.014,.091,.169),exp(-h*3.21));
citySky+=float3(.097,.057,.038)*exp(-h*7.41);
citySky+=density*(.15+.71*detail)*float3(.028,.045,.07);
citySky+=float3(.004,.033,.037)*exp(-1.8*abs(r.y+.31));
return max(0.,lerp(sky,citySky,Metro));
""", -398)
if not lib.connect_material_property(sky, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
    raise RuntimeError("Cannot connect sky")
if not assets.save_loaded_asset(material, False):
    raise RuntimeError("Cannot save time-lapse sky")
unreal.log("Saved TMQ day sky")
