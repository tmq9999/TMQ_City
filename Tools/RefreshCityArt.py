"""Regenerate the runtime materials from the project's existing scans in Unreal."""
import os
import runpy
import unreal

root = os.path.dirname(os.path.abspath(__file__))
assets = unreal.EditorAssetLibrary


def rebuild(name):
    path = "/Game/City/" + name
    if assets.does_asset_exist(path):
        m = assets.load_asset(path)
        if not isinstance(m, unreal.Material):
            raise RuntimeError("Expected a generated material at " + path)
        unreal.MaterialEditingLibrary.delete_all_material_expressions(m)
        return m
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, "/Game/City", unreal.Material, unreal.MaterialFactoryNew())


# The occupied-room and vehicle lighting graphs extend the same daytime
# shaders. Build the shared base once so changes reach both game and movie.
for script in ("CreateDistrict", "CreateStreet", "CreateEvening", "CreateGlass",
               "CreatePaving", "CreateRiver", "CreateBanks", "CreateDaySky"):
    unreal.log("Rebuilding city art from " + script)
    runpy.run_path(os.path.join(root, script + ".py"), init_globals={"rebuild_city": rebuild})
unreal.log("TMQ art refresh complete")
