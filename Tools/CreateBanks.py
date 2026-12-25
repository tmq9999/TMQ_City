"""Build the lit M_Riparian graph for riverbanks, riprap, quays and tree bark."""
import os
import unreal

assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
prop = unreal.MaterialProperty
source = os.environ.get("TMQ_SCAN_DIR", os.path.join(os.path.dirname(__file__), "Scans"))
refresh = globals().get("rebuild_city")


def node(cls, x, y, **settings):
    result = lib.create_material_expression(m, cls, x, y)
    for key, value in settings.items():
        result.set_editor_property(key, value)
    return result


def custom(title, inputs, code, x, y, scalar=False):
    pins = []
    for key in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", key)
        pins.append(pin)
    typ = unreal.CustomMaterialOutputType
    result = node(unreal.MaterialExpressionCustom, x, y, description=title, inputs=pins,
                  code=code, output_type=typ.CMOT_FLOAT1 if scalar else typ.CMOT_FLOAT3)
    for key, expression in inputs.items():
        if not lib.connect_material_expressions(expression, "", result, key):
            raise RuntimeError("Failed to connect " + title + " / " + key)
    return result


def sample(name, uv, x, y):
    key = "/Game/City/T_" + name
    if not assets.does_asset_exist(key):
        task = unreal.AssetImportTask()
        for setting, value in dict(filename=os.path.join(source, name + ".jpg"),
                                   destination_path="/Game/City", destination_name="T_" + name,
                                   automated=True, save=True, replace_existing=False).items():
            task.set_editor_property(setting, value)
        tools.import_asset_tasks([task])
    texture = assets.load_asset(key)
    if not texture:
        raise RuntimeError("Missing riverbank scan " + key)
    sampler = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
    if name.endswith("_Normal"):
        # The scans on disk are DirectX normals. Let Unreal decode BC5 before blending.
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("flip_green_channel", False)
        assets.save_loaded_asset(texture, True)
        sampler = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
    result = node(unreal.MaterialExpressionTextureSample, x, y, texture=texture, sampler_type=sampler)
    if not lib.connect_material_expressions(uv, "", result, "UVs"):
        raise RuntimeError("Failed to connect UVs to " + key)
    return result


def output(expression, channel):
    if not lib.connect_material_property(expression, "", channel):
        raise RuntimeError("Failed to connect M_Riparian " + str(channel))


if refresh or not assets.does_asset_exist("/Game/City/M_Riparian"):
    m = refresh("M_Riparian") if refresh else tools.create_asset(
        "M_Riparian", "/Game/City", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("two_sided", True)
    m.set_editor_property("tangent_space_normal", True)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)

    # UV0 = plan position in metres, UV1 = surface ID and signed elevation.
    # UV3 follows the tangent frame, including the upright faces of the quay.
    pos = node(unreal.MaterialExpressionTextureCoordinate, -2440, -1080, coordinate_index=0)
    surface = node(unreal.MaterialExpressionTextureCoordinate, -2440, -890, coordinate_index=1)
    face = node(unreal.MaterialExpressionTextureCoordinate, -2440, -700, coordinate_index=3)
    rain = node(unreal.MaterialExpressionScalarParameter, -2440, -510,
                parameter_name="RainFilm", default_value=1.0)
    pigment = node(unreal.MaterialExpressionVertexColor, -1240, -1060)
    colors, normals = {}, {}
    for i, (label, name, u, v) in enumerate((
            ("Shingle", "coast_sand_rocks_02", .415, .415),
            ("Riprap", "rocky_terrain_02", .79, .79),
            ("Quay", "concrete_wall_006", .338, .338),
            ("Willow", "bark_willow_02", 1.16, .76))):
        y = -190 + i * 360
        uv = node(unreal.MaterialExpressionTextureCoordinate, -2440, y,
                  coordinate_index=3, u_tiling=u, v_tiling=v)
        colors[label] = sample(name, uv, -2050, y)
        normals[label] = sample(name + "_Normal", uv, -1590, y + 80)

    grass_uv = node(unreal.MaterialExpressionTextureCoordinate, -2440, 1290,
                    coordinate_index=0, u_tiling=.235, v_tiling=.235)
    grass = sample("grass_ground", grass_uv, -2050, 1290)
    # A second, oblique sample breaks up the repeated coast scan on long banks.
    oblique = custom("Cross-grain sediment in plan view", dict(Pos=pos), """
return float3(dot(Pos,float2(.139,.091)),dot(Pos,float2(-.091,.139)),0.);
""", -2460, 1640)
    mask = node(unreal.MaterialExpressionComponentMask, -2160, 1640, r=True, g=True, b=False, a=False)
    if not lib.connect_material_expressions(oblique, "", mask, ""):
        raise RuntimeError("Failed to connect secondary sediment UVs")
    sediment = sample("coast_sand_rocks_02", mask, -1850, 1640)

    weather = custom("Waterline, plant cover and runoff",
                     dict(Pos=pos, Surface=surface, Face=face, Rain=rain,
                          Grains=colors["Shingle"], Silt=sediment, Wall=colors["Quay"]), """
struct BankField {
    float noise(float2 p) {
        float2 j=floor(p), f=frac(p);
        f=f*f*(3.-2.*f);
        float4 a=j.x+139.*j.y+float4(0.,1.,139.,140.);
        a=frac(a*.1031);
        a*=a+33.33;
        a=frac(a*(a+a));
        return lerp(lerp(a.x,a.y,f.x),lerp(a.z,a.w,f.x),f.y);
    }
};
BankField field;
float k=round(Surface.x);
float broad=field.noise(Pos*.237+41.7);
float small=field.noise(Face*2.42+18.3);
float grit=clamp((Grains.g-Silt.g)*1.76,-.43,.43);
float local=clamp(.63*broad+.37*small+.23*grit,0.,1.);
float h=Surface.y+1.16+.088*(small-.5)+.037*grit;
float splash=1.-smoothstep(.035,.30+.18*local,h);
float cover=smoothstep(.55,1.08,h+.46*(local-.5)+.16*grit);
float stain=local;
if(k==3.){
    float runs=field.noise(Face*float2(5.8,.37)+13.7);
    stain=saturate(.39*broad+.45*runs+.16*small+.26*(.21-Wall.g));
    splash=1.-smoothstep(.015,.15+.28*stain,h);
    cover=smoothstep(.34,.72,stain)*smoothstep(-.07,.10,h)*(1.-smoothstep(.15,.54,h));
} else if(k==2.){
    cover=smoothstep(.43,.78,local)*(1.-smoothstep(.18,.67,h));
} else if(k==4.){
    cover=.32*smoothstep(.48,.81,local)*(1.-smoothstep(.12,1.82,h));
    splash*=.38;
}
float wet=saturate(splash+.25*saturate(Rain)*(.51+.49*stain));
return float3(wet,cover,stain);
""", -1120, -630)

    base = custom("Wet alluvium, riprap, streaked concrete and willow",
                  dict(Surface=surface, Pigment=pigment, Weather=weather, Silt=sediment,
                       Turf=grass, **colors), """
float k=round(Surface.x);
float wet=Weather.x, cover=Weather.y, stain=Weather.z;
float3 paint=max(Pigment.rgb,.008);
float3 moss=Turf.rgb*float3(.69,.80,.49);
float3 albedo;
if(k==1.){
    float3 gravel=lerp(Shingle.rgb,Silt.rgb,.13+.38*smoothstep(.22,.78,stain));
    float3 mud=gravel*float3(.73,.64,.51)+paint*.20;
    float3 bank=lerp(gravel,mud,.17+.61*stain);
    float3 upper=lerp(float3(.065,.097,.032),float3(.183,.195,.086),saturate(.3+1.12*Turf.g+.26*stain));
    upper*=clamp(.66+2.8*Turf.g,.54,1.38);
    albedo=lerp(bank,upper,cover);
} else if(k==2.){
    float3 rock=Riprap.rgb*clamp(.76+paint*2.55,.73,1.54);
    albedo=lerp(rock,moss,.53*cover);
} else if(k==3.){
    float tide=1.-smoothstep(.009,.052,abs(Surface.y+1.022+.073*(stain-.5)));
    float3 cement=Quay.rgb*clamp(.51+paint*1.54,.62,1.34);
    cement*=1.-.29*smoothstep(.35,.84,stain);
    cement+=float3(.034,.030,.021)*tide;
    albedo=lerp(cement,moss,.69*cover);
} else {
    float3 wood=Willow.rgb*clamp(.57+paint*3.22,.63,1.27);
    albedo=lerp(wood,moss,cover);
}
return saturate(albedo*(.90+.20*stain)*(1.-wet*float3(.38,.33,.29)));
""", -570, -930)
    output(base, prop.MP_BASE_COLOR)

    micro = custom("Tangent-space relief and water film",
                   dict(Surface=surface, Weather=weather, **normals), """
float k=round(Surface.x);
float3 n=Shingle.rgb;
float strength=lerp(.84,.32,Weather.y);
if(k==2.){n=Riprap.rgb; strength=.83;}
else if(k==3.){n=Quay.rgb; strength=.63;}
else if(k==4.){n=Willow.rgb; strength=.82;}
float2 slope=n.xy/max(.42,n.z);
return normalize(float3(slope*strength*(1.-.23*Weather.x),1.));
""", -570, -180)
    output(micro, prop.MP_NORMAL)

    roughness = custom("Porous surface and damp edges", dict(Surface=surface, Weather=weather), """
float k=round(Surface.x);
float porous=k==4. ? .88 : k==3. ? .76 : k==2. ? .79 : .83;
float dry=porous+.10*(Weather.z-.5)+.045*Weather.y;
return lerp(dry,k==4. ? .49 : .28+.12*Weather.y,Weather.x);
""", -570, 410, True)
    output(roughness, prop.MP_ROUGHNESS)
    specular = custom("Dielectric reflectance", dict(Weather=weather), """
return lerp(.37,.47,Weather.x);
""", -570, 740, True)
    output(specular, prop.MP_SPECULAR)
    if not assets.save_loaded_asset(m, False):
        raise RuntimeError("Failed to save M_Riparian")
    unreal.log("TMQ created M_Riparian")
