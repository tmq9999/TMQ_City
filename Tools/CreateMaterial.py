"""Run once via UnrealEditor-Cmd -run=pythonscript -script=... to regenerate the project material."""
import unreal

asset = "/Game/City/M_Town"
if not unreal.EditorAssetLibrary.does_asset_exist(asset):
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    material = tools.create_asset("M_Town", "/Game/City", unreal.Material, unreal.MaterialFactoryNew())
    if not material:
        raise RuntimeError("Could not create M_Town")
    material.set_editor_property("two_sided", True)
    lib = unreal.MaterialEditingLibrary
    color = lib.create_material_expression(material, unreal.MaterialExpressionVertexColor, -375, 0)
    if not lib.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError("Could not connect the vertex color")
    rough = lib.create_material_expression(material, unreal.MaterialExpressionConstant, -375, 280)
    rough.set_editor_property("r", 0.78)
    lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    if not unreal.EditorAssetLibrary.save_loaded_asset(material, False):
        raise RuntimeError("Could not save M_Town")
    unreal.log("TMQ City material created.")

