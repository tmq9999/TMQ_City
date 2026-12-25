"""One shared material, with direction and step phase supplied per pedestrian."""
import unreal

lib = unreal.MaterialEditingLibrary
if not unreal.EditorAssetLibrary.does_asset_exist("/Game/City/M_Walkers"):
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    m = tools.create_asset("M_Walkers","/Game/City",unreal.Material,unreal.MaterialFactoryNew())
    m.set_editor_property("two_sided",True)
    def make(cls,x,y):
        return lib.create_material_expression(m,cls,x,y)
    paint=make(unreal.MaterialExpressionVertexColor,-350,-280)
    lib.connect_material_property(paint,"",unreal.MaterialProperty.MP_BASE_COLOR)
    stride=make(unreal.MaterialExpressionVectorParameter,-860,110)
    stride.set_editor_property("parameter_name","Stride")
    stride.set_editor_property("use_custom_primitive_data",True)
    stride.set_editor_property("primitive_data_index",0)
    weights=make(unreal.MaterialExpressionTextureCoordinate,-900,374)
    move=make(unreal.MaterialExpressionCustom,-426,161)
    pins=[]
    for key in ["Swing","Weights"]:
        pin=unreal.CustomInput()
        pin.set_editor_property("input_name",key)
        pins.append(pin)
    move.set_editor_property("inputs",pins)
    move.set_editor_property("output_type",unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    move.set_editor_property("code","""
float2 xy = Swing.xy * Weights.x;
float lift = max(0.,Swing.z * Weights.y);
return float3(xy,lift);
""")
    lib.connect_material_expressions(stride,"",move,"Swing")
    lib.connect_material_expressions(weights,"",move,"Weights")
    if not lib.connect_material_property(move,"",unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET):
        raise RuntimeError("Failed connecting walker stride")
    if not unreal.EditorAssetLibrary.save_loaded_asset(m,False):
        raise RuntimeError("Failed saving M_Walkers")
