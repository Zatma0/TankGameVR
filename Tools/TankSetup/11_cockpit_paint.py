"""Umay's painted cockpit (Substance export, /Game/TankGame/Umay/CockpitInterior) on BP_PlayerTankUgurkan.
Her model is Ugurkan's interior with textures and a few shelves moved, in the same space, so:
- each Int_<part> gets her mesh for that part (extra material pieces become <part>_PieceN children),
- the parts the game moves (levers, boots, rounds, cigarette) keep his meshes and only get her materials,
- the two HE rounds keep the olive nose so HE and AP still look different,
- her materials are made two-sided: the wall plates face outwards.
Parts she left out are hidden. Safe to run again.
Import first: drag blendtank2/Tankgame_Tank_Interior_FinalModel_Colored.gltf into /Game/TankGame/Umay/CockpitInterior."""
import os
import unreal

eal = unreal.EditorAssetLibrary
sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SDL = unreal.SubobjectDataBlueprintFunctionLibrary

BP_PATH = "/Game/TankGame/Blueprints/Tank/BP_PlayerTankUgurkan"
ROOT = "/Game/TankGame/Umay/CockpitInterior/Tankgame_Tank_Interior_FinalModel_Colored/"
HIS = "/Game/TankGame/Ugurkan/Assets/TankAsset/"

# His part name -> her meshes for it (one per material).
PARTS = {
    'Binoculars': ['Mesh_423'],
    'Box007': ['Mesh_415'],
    'Cube_001': ['Cube_002-0', 'Cube_002-1'],
    'Cube_098_Cube_004': ['Cube_098_Cube_001'],
    'Cylinder001': ['Mesh_414'],
    'Cylinder003': ['Mesh_413'],
    'Cylinder003_001': ['Mesh_416'],
    'Cylinder003_002': ['Mesh_417'],
    'Cylinder003_003': ['Mesh_421'],
    'Cylinder003_004': ['Mesh_422'],
    'Cylinder004': ['Mesh_412-0', 'Mesh_412-1'],
    'Cylinder004_001': ['Mesh_411'],
    'Cylinder004_002': ['Mesh_418'],
    'Cylinder004_003': ['Mesh_419'],
    'Cylinder004_004': ['Mesh_420'],
    'Cylinder005': ['Mesh_410'],
    'Cylinder_014': ['Cylinder_022'],
    'Cylinder_015': ['Cylinder_023'],
    'Flashlight': ['Circle_006'],
    'Object003': ['Mesh_409'],
    'Radio': ['Cube_003'],
    'Seat_low': ['Plane_001-0', 'Plane_001-1'],
    'bears': ['escandalosos-0', 'escandalosos-1', 'escandalosos-2', 'escandalosos-3', 'escandalosos-4', 'escandalosos-5'],
    'kol1_001': ['Cube_008-0', 'Cube_008-1'],
    'kol2_001': ['Cube_007-0', 'Cube_007-1'],
    'kulluk': ['Cube_001-0', 'Cube_001-1'],
    'mermi': ['Cylinder_001-0', 'Cylinder_001-1', 'Cylinder_001-2', 'Cylinder_001-3'],
    'mermi_001': ['Cylinder_002-0', 'Cylinder_002-1', 'Cylinder_002-2', 'Cylinder_002-3'],
    'mermi_002': ['Cylinder_003-0', 'Cylinder_003-1', 'Cylinder_003-2', 'Cylinder_003-3'],
    'mermi_003': ['Cylinder_004-0', 'Cylinder_004-1', 'Cylinder_004-2', 'Cylinder_004-3'],
    'mermi_004': ['Cylinder_005-0', 'Cylinder_005-1', 'Cylinder_005-2', 'Cylinder_005-3'],
    'mermi_005': ['Cylinder_006-0', 'Cylinder_006-1', 'Cylinder_006-2', 'Cylinder_006-3'],
    'mermi_006': ['Cylinder_007-0', 'Cylinder_007-1', 'Cylinder_007-2', 'Cylinder_007-3'],
    'pPlane237': ['Mesh_369'],
    'pPlane245_001': ['Mesh_013'],
    'pPlane245_002': ['Mesh_011'],
    'pPlane245_003': ['Mesh_016'],
    'pPlane245_005': ['Mesh_017'],
    'pPlane248': ['Mesh_402'],
    'pPlane249': ['Mesh_404'],
    'pPlane255': ['Mesh_405'],
    'pPlane256': ['Mesh_406'],
    'pPlane257': ['Mesh_408'],
    'polySurface159': ['Mesh_317'],
    'polySurface211': ['Mesh_150-0', 'Mesh_150-1'],
    'polySurface212': ['Mesh_151'],
    'polySurface218': ['Mesh_157'],
    'polySurface219': ['Mesh_158'],
    'polySurface220': ['Mesh_159'],
    'polySurface221': ['Mesh_160'],
    'polySurface226': ['Mesh_120'],
    'polySurface227': ['Mesh_120_aaec6f2030ed06458efbbf9557713e43'],
    'polySurface228': ['Mesh_120_65da390fb07e06a2a5b9b74047337a81'],
    'polySurface229': ['Mesh_121-0', 'Mesh_121-1'],
    'polySurface232': ['Mesh_124'],
    'polySurface233': ['Mesh_125'],
    'polySurface240': ['Mesh_132'],
    'polySurface243': ['Mesh_135'],
    'polySurface244': ['Mesh_136'],
    'polySurface245': ['Mesh_137'],
    'polySurface247': ['Mesh_139'],
    'polySurface249': ['Mesh_141'],
    'polySurface251': ['Mesh_143'],
    'polySurface253': ['Mesh_145'],
    'polySurface254': ['Mesh_146'],
    'polySurface255': ['Mesh_147'],
    'polySurface258': ['Mesh_252'],
    'polySurface259': ['Mesh_253'],
    'polySurface261': ['Mesh_255'],
    'polySurface263': ['Mesh_257'],
    'polySurface264': ['Mesh_258-0', 'Mesh_258-1'],
    'polySurface27': ['Mesh_195'],
    'polySurface275': ['Mesh_269'],
    'polySurface276': ['Mesh_270'],
    'polySurface290': ['Mesh_407'],
    'polySurface293': ['Mesh_277'],
    'polySurface294': ['Mesh_278'],
    'polySurface296': ['Mesh_280'],
    'polySurface298': ['Mesh_282'],
    'polySurface299': ['Mesh_283-0', 'Mesh_283-1'],
    'polySurface310': ['Mesh_294'],
    'polySurface311': ['Mesh_295'],
    'polySurface318': ['Mesh_165'],
    'polySurface319': ['Mesh_166'],
    'polySurface321': ['Mesh_168'],
    'polySurface323': ['Mesh_170'],
    'polySurface324': ['Mesh_171-0', 'Mesh_171-1'],
    'polySurface335': ['Mesh_182'],
    'polySurface336': ['Mesh_183'],
    'polySurface343': ['Mesh_240-0', 'Mesh_240-1'],
    'polySurface355': ['Mesh_302-0', 'Mesh_302-1'],
    'polySurface370': ['Mesh_071'],
    'polySurface372': ['Mesh_073'],
    'polySurface374': ['Mesh_075'],
    'polySurface380': ['Mesh_081'],
    'polySurface382': ['Mesh_083'],
    'polySurface384': ['Mesh_085'],
    'polySurface386': ['Mesh_087'],
    'polySurface388': ['Mesh_089'],
    'polySurface389': ['Mesh_090'],
    'polySurface390': ['Mesh_091'],
    'polySurface397': ['Mesh_095'],
    'polySurface399': ['Mesh_097'],
    'polySurface401': ['Mesh_099'],
    'polySurface408': ['Mesh_106'],
    'polySurface410': ['Mesh_108'],
    'polySurface412': ['Mesh_110'],
    'polySurface414': ['Mesh_112'],
    'polySurface416': ['Mesh_114'],
    'polySurface417': ['Mesh_115'],
    'polySurface418': ['Mesh_116'],
    'polySurface93': ['Mesh_014'],
    'sigara': ['Cylinder'],
    'sweep18': ['Mesh_008'],
}
HIDE = ["polySurface322", "polySurface419"]
HE_ROUNDS = ["ShellCRound", "ShellDRound"]
HE_NOSE = "/Game/TankGame/Materials/MI_Ammo_TipHE"


def handles(bp):
    result = {}
    for handle in sub.k2_gather_subobject_data_for_blueprint(bp):
        data = sub.k2_find_subobject_data_from_handle(handle)
        obj = SDL.get_associated_object(data)
        if obj:
            result[str(SDL.get_variable_name(data))] = (handle, obj)
    return result


def component(bp, name, cls, parent):
    existing = handles(bp)
    if name in existing:
        return existing[name][1]
    params = unreal.AddNewSubobjectParams(parent_handle=existing[parent][0], new_class=cls, blueprint_context=bp)
    handle, fail = sub.add_new_subobject(params)
    if not SDL.is_handle_valid(handle):
        raise RuntimeError(f"could not add {name}: {fail}")
    sub.rename_subobject(handle, unreal.Text(name))
    return handles(bp)[name][1]


def her(name):
    return unreal.load_asset(ROOT + "StaticMeshes/" + name)


def base(slot):
    """'light_metal_009' and 'light_metal' -> 'light_metal'."""
    return "_".join(w for w in str(slot).split("_") if not w.isdigit())


def set_slot(comp, index, mi):
    """Through the property so the Blueprint knows it changed (set_material alone is not saved)."""
    overrides = list(comp.get_editor_property("override_materials"))
    overrides += [None] * (index + 1 - len(overrides))
    overrides[index] = mi
    comp.set_editor_property("override_materials", overrides)


def paint(comp, meshes):
    """His mesh, her materials: match his slots to her pieces by material name,
    exactly first ('Material_002'), then without the Blender number ('light_metal_009' for 'light_metal')."""
    exact, loose = {}, {}
    for m in meshes:
        mi = her(m).static_materials[0].material_interface
        name = mi.get_name()[:-len("_1001")] if mi.get_name().endswith("_1001") else mi.get_name()
        exact[name] = mi
        loose.setdefault(base(name), mi)
    done = 0
    for i, slot in enumerate(comp.static_mesh.static_materials):
        slot = str(slot.material_slot_name)
        mi = exact.get(slot) or loose.get(base(slot))
        if mi:
            set_slot(comp, i, mi)
            done += 1
    return done


bp = unreal.load_asset(BP_PATH)
swapped = painted = hidden = pieces = 0
for name, (handle, comp) in list(handles(bp).items()):
    if not isinstance(comp, unreal.StaticMeshComponent) or not comp.static_mesh:
        continue
    if name.startswith("Int_") and (name[4:] in PARTS or name[4:] in HIDE):
        part = name[4:]
        if part in HIDE:
            comp.set_editor_property("visible", False)
            comp.set_collision_profile_name("NoCollision")
            hidden += 1
            continue
        if part not in PARTS:
            continue
        meshes = PARTS[part]
        comp.set_editor_property("static_mesh", her(meshes[0]))
        comp.set_editor_property("override_materials", [])
        for k, extra in enumerate(meshes[1:], start=1):
            child = component(bp, f"{name}_Piece{k}", unreal.StaticMeshComponent, name)
            child.set_editor_property("static_mesh", her(extra))
            child.set_editor_property("relative_location", unreal.Vector(0, 0, 0))
            child.set_editor_property("relative_rotation", unreal.Rotator(0, 0, 0))
            child.set_editor_property("relative_scale3d", unreal.Vector(1, 1, 1))
            child.set_collision_profile_name(comp.get_collision_profile_name())
            child.set_editor_property("cast_shadow", comp.get_editor_property("cast_shadow"))
            pieces += 1
        swapped += 1
    elif comp.static_mesh.get_path_name().startswith(HIS + "ModularImport/") or name in HE_ROUNDS:
        part = comp.static_mesh.get_name()
        if part in PARTS:
            painted += paint(comp, PARTS[part]) > 0
        if name in HE_ROUNDS:
            # Her two round paints look alike from the seat: keep the olive HE nose.
            slots = [str(x.material_slot_name) for x in comp.static_mesh.static_materials]
            set_slot(comp, slots.index("Material_011"), unreal.load_asset(HE_NOSE))

for path in eal.list_assets(ROOT + "Materials", recursive=False):
    mi = unreal.load_asset(path)
    if isinstance(mi, unreal.MaterialInstanceConstant):
        o = mi.get_editor_property("base_property_overrides")
        if not (o.get_editor_property("override_two_sided") and o.get_editor_property("two_sided")):
            o.set_editor_property("override_two_sided", True)
            o.set_editor_property("two_sided", True)
            mi.set_editor_property("base_property_overrides", o)
            unreal.MaterialEditingLibrary.update_material_instance(mi)
            eal.save_loaded_asset(mi)

# Plain colour maps do not need 2K.
for path in eal.list_assets(ROOT + "Textures", recursive=True):
    tex = unreal.load_asset(path)
    if not isinstance(tex, unreal.Texture2D):
        continue
    files = tex.get_editor_property("asset_import_data").extract_filenames()
    if files and os.path.exists(files[0]) and os.path.getsize(files[0]) < 40000 and tex.max_texture_size != 128:
        tex.set_editor_property("max_texture_size", 128)
        eal.save_loaded_asset(tex)

unreal.BlueprintEditorLibrary.compile_blueprint(bp)
eal.save_loaded_asset(bp, only_if_is_dirty=False)
print(f"COCKPIT DONE swapped {swapped} pieces {pieces} painted {painted} hidden {hidden}")
