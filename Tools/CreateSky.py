"""Import the source sky panorama as HDR and build a camera-centred sky."""
import os
import unreal

lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
folder = os.environ.get("TMQ_SCAN_DIR", os.path.join(os.path.dirname(__file__), "Scans"))
path = "/Game/City/T_Clouds"
if not assets.does_asset_exist(path):
    task = unreal.AssetImportTask()
    for key, value in dict(filename=os.path.join(folder, "kloofendal_48d_partly_cloudy_puresky.hdr"),
                           destination_path="/Game/City", destination_name="T_Clouds",
                           automated=True, save=True, replace_existing=False).items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
tex = assets.load_asset(path)
if not isinstance(tex, unreal.TextureCube):
    raise RuntimeError("Sky requires an HDR texture cube, received " + str(tex))
unreal.log("TMQ sky " + str(tex))
if not assets.does_asset_exist("/Game/City/M_Clouds"):
    m = tools.create_asset("M_Clouds", "/Game/City", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model",unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided",True)
    m.set_editor_property("is_sky",True)
    eye = lib.create_material_expression(m,unreal.MaterialExpressionCameraVectorWS,-1400,0)
    def adjust(src, key, expression, x):
        node = lib.create_material_expression(m,unreal.MaterialExpressionCustom,x,0)
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name",key)
        node.set_editor_property("inputs",[pin])
        node.set_editor_property("output_type",unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        node.set_editor_property("code",expression)
        if not lib.connect_material_expressions(src,"",node,key):
            raise RuntimeError("Cannot connect sky " + key)
        return node
    ray = adjust(eye,"Eye","return normalize(float3(-Eye.x,-Eye.y,-Eye.z*1.18));",-1100)
    sample = lib.create_material_expression(m,unreal.MaterialExpressionTextureSample,-675,0)
    sample.set_editor_property("texture",tex)
    sample.set_editor_property("sampler_type",unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    if not lib.connect_material_expressions(ray,"",sample,"UVs"):
        raise RuntimeError("Cannot set sky direction")
    sky = adjust(sample,"Radiance","return min(Radiance.rgb * float3(1.22,1.35,1.48),3.5);",-332)
    if not lib.connect_material_property(sky,"",unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError("Cannot connect sky color")
    if not assets.save_loaded_asset(m,False):
        raise RuntimeError("Failed saving M_Clouds")
    unreal.log("TMQ saved sky")
