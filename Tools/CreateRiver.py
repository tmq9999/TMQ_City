"""Create the lit river graph in Unreal. It requires no external textures."""
import unreal


def noise_layer(target, position, seed):
    # A triangular lattice avoids the two perpendicular seams of a square
    # grid. Accumulate both the height and its analytic spatial derivatives.
    # Emit plain HLSL blocks so Custom nodes need no global shader includes.
    return """
{
    float2 q = POSITION;
    float2 cell = floor(q + (q.x + q.y) * .366025404);
    float2 d0 = q - cell + (cell.x + cell.y) * .211324865;
    float2 stepCell = d0.x > d0.y ? float2(1.,0.) : float2(0.,1.);
    float3 dx = float3(d0.x, d0.x-stepCell.x+.211324865, d0.x-.577350269);
    float3 dy = float3(d0.y, d0.y-stepCell.y+.211324865, d0.y-.577350269);
    float3 ix = cell.x + float3(0.,stepCell.x,1.);
    float3 iy = cell.y + float3(0.,stepCell.y,1.);
    // Hash integer corner positions before selecting a gradient direction.
    uint3 h = uint3(int3(ix))*0x8da6b343u ^ uint3(int3(iy))*0xd8163841u ^ SEED;
    h = (h ^ (h >> 16u))*0x7feb352du;
    h = (h ^ (h >> 15u))*0x846ca68bu;
    h = h ^ (h >> 16u);
    float3 gx = float3(h & 65535u) * (2./65535.) - 1.;
    float3 gy = float3(h >> 16u) * (2./65535.) - 1.;
    float3 inv = rsqrt(max(gx*gx+gy*gy, .00001));
    gx *= inv;
    gy *= inv;
    float3 weight = max(.5 - dx*dx - dy*dy, 0.);
    float3 weight3 = weight*weight*weight;
    float3 weight4 = weight3*weight;
    float3 height = gx*dx + gy*dy;
    float3 derivative = -8.*weight3*height;
    float3 one = float3(1.,1.,1.);
    TARGET = 70. * float3(dot(weight4,height),
        dot(one,weight4*gx+derivative*dx), dot(one,weight4*gy+derivative*dy));
}
""".replace("POSITION", position).replace("TARGET", target).replace("SEED", str(seed) + "u")


def wave_layer(axis, along, across, speed, amplitude, seed):
    # Filter each octave in its own projected coordinates. A grazing camera
    # may resolve the long fronts but cannot resolve tiny ripples up-river.
    return """
{
    float2 dir = normalize(float2(%s,%s));
    float2 crossDir = float2(-dir.y,dir.x);
    float2 qWave = float2(dot(warped,dir)*%s,dot(warped,crossDir)*%s);
    float coverage = max(length(ddx(qWave)),length(ddy(qWave)));
    float resolved = 1.-smoothstep(.17,.58,coverage);
    float3 wave;
""" % (axis[0], axis[1], along, across) + noise_layer(
        "wave", "qWave - float2(%s*t,.037*t)" % speed, seed) + """
    slope += resolved * %s * (dir*wave.y + crossDir*wave.z*%s);
}
""" % (amplitude, across / along)


# All passes use the mesh's unscaled world XY (one UV unit per ten metres).
# Evaluate the two slow currents and the shoreline once for the whole graph.
flow_code = """
float2 p = WaterUV*10.;
float t = Seconds;
float3 gust, curl;
""" + noise_layer("gust", "p*.047 - float2(.012*t,.019*t)", 182047) + noise_layer(
    "curl", "p*.12 + float2(.014*t,-.039*t)", 784897) + """
float d = p.y-20.;
float center = 55.+17.*sin(d/55.)+8.*sin(d/23.)+7.*(1.-cos(d/46.));
float shore = 24.+3.*cos(d/35.)-abs(p.x-center);
return float3(gust.x,curl.x,shore);
"""


def boat_region(i):
    # Five cheap footprint tests select one local frame. Only river pixels
    # inside that frame run the expensive eddy and bubble calculations.
    length, beam, scale = (4.32, 1.37, 1.) if i % 2 == 0 else (3.16, 1.07, .78)
    return """
{
    float2 delta = p - Center%(i)d.xy;
    float2 axis = Heading%(i)d.xy;
    float2 localXY = float2(dot(delta,axis),dot(delta,float2(-axis.y,axis.x)));
    float lateral = abs(localXY.y) / (%(beam)s + 1.35 + .31*max(0.,-localXY.x));
    float ends = max((localXY.x-%(length)s)*1.25,(-localXY.x-%(length)s)/(10.7*%(scale)s));
    float score = max(max(lateral,ends),dot(delta,delta)*.003);
    if (score < best) {
        best = score;
        bow = axis;
        vessel = localXY;
        halfLength = %(length)s;
        halfBeam = %(beam)s;
        scale = %(scale)s;
    }
}
""" % {"i": i, "length": length, "beam": beam, "scale": scale}


wake_code = """
float2 p = WaterUV*10.;
float pixel = max(length(ddx(p)),length(ddy(p)));
float best = 1.;
float2 bow = float2(1.,0.), vessel = 0.;
float halfLength = 4.32, halfBeam = 1.37, scale = 1.;
""" + "".join(boat_region(i) for i in range(5)) + """
[branch] if (best >= 1. || pixel >= 1.4) return float3(0.,0.,0.);

// Downstream distances increase from the transom or the bow, respectively.
// Coordinates are attached to the hull but bubbles drift aft through them.
float t = Seconds;
float aft = (-vessel.x-halfLength)/scale;
float run = (halfLength-vessel.x)/scale;
float y = vessel.y/scale;
float beam = halfBeam/scale;
float side = y*rsqrt(y*y+.005);
float across = abs(y);
float pixelWidth = pixel/scale;
float fine = 1.-smoothstep(.034,.171,pixelWidth);
float detail = 1.-smoothstep(.19,.72,pixelWidth);
float visibility = (1.-smoothstep(.846,1.,best))*(1.-smoothstep(.32,1.4,pixel));
float3 eddy, grain;
""" + noise_layer("eddy", "float2(.89*aft-1.43*t,1.58*y+.084*t)", 42617) + noise_layer(
    "grain", "float2(3.83*aft-6.94*t,5.16*y-.53*t)+float2(.53*eddy.x,.098*eddy.y)", 73181) + """
float chop = detail*eddy.x;
float sparkle = fine*grain.x;
float breakup = saturate(.52 + .48*chop + .43*sparkle);
float flecks = smoothstep(.29,.81,breakup);

// Short pressure wave wrapping the flared stem and falling back along
// the waterline. The narrower transom lets water close behind the boat.
float stem = saturate((run-.171)/lerp(2.18,1.58,smoothstep(.8,1.,scale)));
float breadth = .962*beam*sqrt(saturate(stem*(2.-stem)));
breadth *= 1.-.352*smoothstep(-.862,.05,aft);
float contact = across-breadth-.049+chop*.042;
float bowMask = 1.-smoothstep(.60,3.48,run);
float edgeWidth = .067+.084*bowMask+.31*min(pixelWidth,.31);
float edgeQ = contact/edgeWidth;
float edge = exp2(-edgeQ*edgeQ) * smoothstep(.089,.34,run)*(1.-smoothstep(-.15,.36,aft));
float spray = edge*(.108+.585*bowMask+.144*smoothstep(-1.5,-.36,aft));

// The diverging pressure train is mostly a disturbance of the normal.
// Its crests break near the shoulders and decay into open water.
float shoulder = smoothstep(.48,1.41,run)*(1.-smoothstep(3.55,13.7,run));
float front = across-(.879+.254*run)+.054*chop;
float frontQ = front/(.149+.021*max(run,0.));
float ridge = exp2(-frontQ*frontQ)*shoulder;
float ripple = cos(front*12.6+.43*chop+.22*sin(run*1.7-2.2*t));
float waves = shoulder * exp2(-1.75*abs(front+.197)) * ripple;

// The two screws leave separate aerated cores which merge downstream.
// There is no opaque strip at the stern, even with animation paused.
float tail = max(0.,aft);
float drift = .095*sin(1.73*tail-2.59*t)+.102*chop;
float spread = .165+.109*tail+.12*min(pixelWidth,.5);
float shaft = (abs(y+drift)-.248)/spread;
float prop = exp2(-shaft*shaft)*smoothstep(-.243,.123,aft)*(1.-smoothstep(.42,6.95,aft));
float track = across-(.937+.242*tail)+.119*chop+.036*sparkle;
float trackQ = track/(.15+.026*tail+.087*min(.7,pixelWidth));
float fan = smoothstep(-.59,.203,aft)*(1.-smoothstep(.74,9.36,aft));
float curl = exp2(-trackQ*trackQ)*fan;
float wash = fan*exp2(-1.74*y*y/(.482+.165*tail*tail));
float lace = .26+.74*flecks;
float foam = (spray+.41*curl+.67*prop)*lace + .103*wash*breakup;
foam += .136*ridge*flecks*(1.-smoothstep(1.42,5.3,run));

float2 crossAxis = float2(-bow.y,bow.x);
float2 localSlope = float2(.254,side)*(.043*waves+.079*ridge*frontQ+.091*curl*trackQ);
localSlope += float2(.45*bowMask,side)*(.092*edge*edgeQ);
float energy = saturate(.48*edge+.46*ridge+.63*curl+.9*prop+.49*wash);
localSlope += energy*(.019*detail*eddy.yz+.011*fine*grain.yz);
localSlope.x += .023*wash*cos(7.24*aft-12.3*t+2.13*chop);
float2 slope = (bow*localSlope.x+crossAxis*localSlope.y)*detail;
return float3(slope,saturate(foam))*visibility;
"""

normal_code = """
float2 p = PosUV*10.;
float t = Seconds;
float2 warped = p + .73*Flow.xy + .19*float2(Flow.y,-Flow.x);
float2 slope = float2(0.,0.);
""" + wave_layer((.38, .92), .245, .094, .138, .0124, 1291) + wave_layer(
    (-.46, .89), .61, .207, .273, .0087, 2243) + wave_layer(
    (.23, .97), 1.51, .56, .489, .0066, 5119) + wave_layer(
    (.84, -.54), 3.61, 1.35, .732, .0045, 11801) + wave_layer(
    (-.32, .95), 6.73, 2.42, 1.053, .0029, 77243) + """
// Long fronts persist at a distance while unresolved capillaries are
// transferred to roughness. Wind is patchy and weaker behind the banks.
float wind = (.92+.24*Flow.x+.108*Flow.y)*lerp(.44,1.,smoothstep(.8,7.3,Flow.z));
wind *= lerp(.68,1.,smoothstep(.017,.25,abs(Eye.z)));
return normalize(float3(-slope*wind-Wake.xy,1.));
"""

pigment_code = """
float2 p = WaterUV*10.;
float3 gravel;
""" + noise_layer("gravel", "p*.215", 74189) + """
// Sediment and submerged rock show through the shallows. The deeper
// channel absorbs red first and retains an olive-green cast from silt.
float shoal = Flow.z+1.48*gravel.x+.83*Flow.y;
float depth = smoothstep(.64,9.13,shoal);
float silt = saturate(.48+.31*Flow.x+.19*Flow.y+.079*gravel.x);
float3 shelf = lerp(float3(.045,.079,.043),float3(.119,.125,.063),.54+.408*gravel.x);
float3 channel = lerp(float3(.011,.045,.035),float3(.036,.068,.039),silt);
float3 body = lerp(shelf,channel,depth)*(.94+.085*Flow.y);
float nv = saturate(dot(normalize(Eye),N));
float fresnel = pow(1.-nv,5.);
// The lit surface supplies the reflected sky. Reduce the underlying
// diffuse contribution at grazing angles instead of adding a second sky.
body *= 1.-.24*fresnel;
float froth = saturate(Wake.z);
float3 aerated = lerp(float3(.158,.237,.195),float3(.504,.594,.528),smoothstep(.0,.66,froth));
return lerp(body,aerated,froth);
"""

roughness_code = """
float2 p = WaterUV*10.;
float footprint = max(length(ddx(p)),length(ddy(p)));
float unresolved = smoothstep(.035,.65,footprint);
float grazing = 1.-smoothstep(.036,.293,abs(Eye.z));
float gust = saturate(.50+.39*Flow.x-.18*Flow.y);
float clean = .147+.043*gust+.065*unresolved+.053*grazing;
float churn = saturate(1.31*Wake.z+1.13*length(Wake.xy));
return lerp(clean,.527,churn);
"""


def build_river(harbour=False):
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    lib = unreal.MaterialEditingLibrary
    name = "M_HarbourSurface" if harbour else "M_River"
    material = refresh(name) if refresh else tools.create_asset(name, "/Game/City", unreal.Material, unreal.MaterialFactoryNew())
    if not material:
        raise RuntimeError("Could not create M_River")
    material.set_editor_property("two_sided", True)
    material.set_editor_property("tangent_space_normal", False)

    def node(kind, x, y):
        return lib.create_material_expression(material, kind, x, y)

    def custom(description, code, inputs, x, y, scalar=False):
        expr = node(unreal.MaterialExpressionCustom, x, y)
        expr.set_editor_property("description", description)
        pins = []
        for key in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", key)
            pins.append(pin)
        expr.set_editor_property("inputs", pins)
        expr.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1
                                 if scalar else unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        expr.set_editor_property("code", code)
        for key, source in inputs.items():
            if not lib.connect_material_expressions(source, "", expr, key):
                raise RuntimeError("Could not connect river input " + key)
        return expr

    uv = node(unreal.MaterialExpressionTextureCoordinate, -2130, -680)
    time = node(unreal.MaterialExpressionScalarParameter, -2130, -490)
    time.set_editor_property("parameter_name", "FlowSeconds")
    time.set_editor_property("default_value", 0.)
    eye = node(unreal.MaterialExpressionCameraVectorWS, -2130, -290)
    flow = custom("Vinh An | current and bank distance", flow_code,
                  {"WaterUV": uv, "Seconds": time}, -1590, -630)
    wake_pins = {"WaterUV": uv, "Seconds": time}
    for i in range(5):
        # Use RG of each vector. UE's default VectorParameter output masks
        # off alpha, so the bow direction has its own signed world XY vector.
        for j, (pin, parameter, x, y) in enumerate((
                ("Center", "Boat", 9900., 9900.), ("Heading", "BoatDir", 1., 0.))):
            vector = node(unreal.MaterialExpressionVectorParameter, -2250 + 305*j, 15 + 263*i)
            vector.set_editor_property("parameter_name", parameter + str(i))
            vector.set_editor_property("default_value", unreal.LinearColor(x, y, 0., 1.))
            wake_pins[pin + str(i)] = vector
    program = wake_code
    if harbour:
        # One twelve-metre dinner cruiser, with the same flow units as the work boats.
        program = program.replace("4.32", "6.0").replace("1.37", "1.55")
    wake = custom("Vinh An | hull contact, divergent waves and prop wash", program,
                  wake_pins, -1550, 120)
    normals = custom("Vinh An | filtered wind waves", normal_code,
                     {"PosUV": uv, "Seconds": time, "Eye": eye, "Flow": flow, "Wake": wake}, -973, -207)
    color = custom("Vinh An | gravel shelf, deep channel and aerated water", pigment_code,
                   {"WaterUV": uv, "N": normals, "Eye": eye, "Flow": flow, "Wake": wake}, -493, -483)
    roughness = custom("Vinh An | unresolved ripples and broken crests", roughness_code,
                       {"WaterUV": uv, "Eye": eye, "Flow": flow, "Wake": wake}, -493, 94, scalar=True)
    specular = node(unreal.MaterialExpressionConstant, -493, 416)
    specular.set_editor_property("r", .242)
    prop = unreal.MaterialProperty
    for source, output in ((normals, prop.MP_NORMAL), (color, prop.MP_BASE_COLOR),
                           (roughness, prop.MP_ROUGHNESS), (specular, prop.MP_SPECULAR)):
        if not lib.connect_material_property(source, "", output):
            raise RuntimeError("Could not connect river output " + str(output))
    if harbour:
        # Reflection across z=-1.16, from the mirrored eye at (64,0,-8.87).
        # Keep this path exclusive to the dedicated fixed river panorama.
        coords = custom("Vinh An | reflected camera projection", """
float2 p=P*10.;
float z=7.71,dx=p.x-64.;
float f=max(.5,-.996345*dx-.085417*z);
float up=-.085417*dx+.996345*z;
float2 uv=float2(.5-.555306*p.y/f,.5-.98721*up/f);
float2 distortion=float2(Slope.y*.113,(Slope.x*.56+Slope.y*.21)*1.28);
distortion.y+=.011*Flow.x+.003*Flow.y;
uv+=distortion*lerp(.51,1.,smoothstep(14.,38.,p.x));
float2 edge=min(uv,1.-uv);
float fade=saturate(f*.23)*smoothstep(0.,.033,min(edge.x,edge.y));
return float3(clamp(uv,.002,.998),fade*(1.-.62*Foam.z));
""", {
            "P":uv,"Slope":normals,"Flow":flow,"Foam":wake}, -309, 849, False)
        mirror = node(unreal.MaterialExpressionTextureSampleParameter2D, 99, 865)
        mirror.set_editor_property("parameter_name","RiverMirror")
        mirror.set_editor_property("texture",unreal.load_asset("/Game/City/T_asphalt_02_Rough"))
        mirror.set_editor_property("sampler_type",unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        mask=node(unreal.MaterialExpressionComponentMask,-92,891)
        mask.set_editor_property("r",True)
        mask.set_editor_property("g",True)
        mask.set_editor_property("b",False)
        mask.set_editor_property("a",False)
        if not lib.connect_material_expressions(coords,"",mask,"") or not lib.connect_material_expressions(mask,"",mirror,"UVs"):
            raise RuntimeError("Cannot connect harbour projection")
        reflected=custom("Vinh An | broken light on tidal water", """
float3 c = min(max(0.,Reflected.rgb),6.);
float nv=saturate(dot(normalize(Eye),Slope));
float incidence=pow(1.-nv,3.);
float glint = .335+.45*incidence;
return c*glint*UV.z*float3(.95,.968,1.)+float3(.004,.012,.023)+
       Foam.z*float3(.16,.175,.196);
""",{"Reflected":mirror,"UV":coords,"Eye":eye,"Slope":normals,"Foam":wake},475,822)
        if not lib.connect_material_property(reflected,"",prop.MP_EMISSIVE_COLOR):
            raise RuntimeError("Cannot connect river reflection")
    if not unreal.EditorAssetLibrary.save_loaded_asset(material, False):
        raise RuntimeError("Could not save M_River")
    unreal.log("TMQ River material created.")


refresh = globals().get("rebuild_city")
if refresh or not unreal.EditorAssetLibrary.does_asset_exist("/Game/City/M_River"):
    build_river()
if refresh or not unreal.EditorAssetLibrary.does_asset_exist("/Game/City/M_HarbourSurface"):
    build_river(True)
