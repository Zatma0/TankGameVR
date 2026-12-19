"""Menu buttons for the other settings (Look to Lock, Hull Lean, Volume) next to Aim Assist, and the ammo hoist the
new rounds come out of, behind the ready rack. Safe to run again."""
import unreal

eal = unreal.EditorAssetLibrary
sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SDL = unreal.SubobjectDataBlueprintFunctionLibrary

menu = unreal.load_asset("/Game/XRFramework/Blueprints/WBP_Menu")
for cls, name in (
    (unreal.LookAimToggleWidget, "LookAimToggle"),
    (unreal.HullLeanToggleWidget, "HullLeanToggle"),
    (unreal.VolumeButtonWidget, "VolumeButton"),
):
    print("menu", name, unreal.TankEditorUtils.add_widget_to_widget_blueprint(menu, "VerticalBox_48", cls, name, True))
eal.save_loaded_asset(menu)
for widget in unreal.TankEditorUtils.list_widget_blueprint_widgets(menu):
    print("  ", widget)


def handles(bp):
    result = {}
    for handle in sub.k2_gather_subobject_data_for_blueprint(bp):
        data = sub.k2_find_subobject_data_from_handle(handle)
        obj = SDL.get_associated_object(data)
        if obj:
            result[str(SDL.get_variable_name(data))] = (handle, obj)
    return result


def box(bp, name, material, location, size_cm):
    existing = handles(bp)
    if name not in existing:
        params = unreal.AddNewSubobjectParams(parent_handle=existing["CockpitRoot"][0], new_class=unreal.StaticMeshComponent, blueprint_context=bp)
        handle, fail = sub.add_new_subobject(params)
        if not SDL.is_handle_valid(handle):
            raise RuntimeError(f"could not add {name}: {fail}")
        sub.rename_subobject(handle, unreal.Text(name))
        existing = handles(bp)
    comp = existing[name][1]
    comp.set_editor_property("static_mesh", unreal.load_asset("/Engine/BasicShapes/Cube"))
    comp.set_editor_property("relative_location", unreal.Vector(*location))
    comp.set_editor_property("relative_scale3d", unreal.Vector(*[s / 100.0 for s in size_cm]))
    comp.set_material(0, unreal.load_asset(f"/Game/TankGame/Materials/{material}"))
    comp.set_collision_profile_name("NoCollision")


# The rack is at y -56, the left wall at -88. The rounds start at z 12 inside the housing.
tank = eal.load_asset("/Game/TankGame/Blueprints/Tank/BP_PlayerTank")
box(tank, "AmmoHoistHousing", "MI_Gun_Breech", (-30, -75, 13), (58, 20, 22))
box(tank, "AmmoHoistRailRear", "MI_Ammo_Rack", (-50, -85, 57), (4, 4, 66))
box(tank, "AmmoHoistRailFront", "MI_Ammo_Rack", (-12, -85, 57), (4, 4, 66))
unreal.BlueprintEditorLibrary.compile_blueprint(tank)
eal.save_loaded_asset(tank)
print("hoist done", [n for n in handles(tank) if n.startswith("AmmoHoist")])
