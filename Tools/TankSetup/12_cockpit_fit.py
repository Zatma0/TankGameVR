"""Fits the game's cockpit parts to Umay's painted interior on BP_PlayerTankUgurkan. Run after 11_cockpit_paint.py.
- levers and boots: her models (grip plus dark metal shaft),
- the old green display is gone: its lines are split over four of her screens (sight, status, wave, gun), and the tall
  one top left shows the periscope (what the gun looks at),
- radio: her MIL radio becomes the handset, standing where the old set was on the right,
- loader tray: the breech moves to her tray on the right; a loaded tray rides up to the gun (Breech > Use Tray),
- lighter: her lighter lights the cigarette; both lie on a small shelf right of the seat, under the radio.
Safe to run again."""
import unreal

eal = unreal.EditorAssetLibrary
sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SDL = unreal.SubobjectDataBlueprintFunctionLibrary
ML = unreal.MathLibrary

BP_PATH = "/Game/TankGame/Blueprints/Tank/BP_PlayerTankUgurkan"
ROOT = "/Game/TankGame/Umay/CockpitInterior/Tankgame_Tank_Interior_FinalModel_Colored/StaticMeshes/"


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
    return unreal.load_asset(ROOT + name)


def V(x, y, z):
    return unreal.Vector(x, y, z)


def place(comp, loc, rot=(0, 0, 0), scale=(1, 1, 1)):
    comp.set_editor_property("relative_location", V(*loc))
    comp.set_editor_property("relative_rotation", unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]))
    comp.set_editor_property("relative_scale3d", V(*scale))


def set_transform(comp, t):
    comp.set_editor_property("relative_location", t.translation)
    comp.set_editor_property("relative_rotation", t.rotation.rotator())
    comp.set_editor_property("relative_scale3d", t.scale3d)


def rel(comp):
    return unreal.Transform(comp.get_editor_property("relative_location"), comp.get_editor_property("relative_rotation"),
                            comp.get_editor_property("relative_scale3d"))


def hide(comp):
    comp.set_editor_property("visible", False)
    if isinstance(comp, unreal.PrimitiveComponent):
        comp.set_collision_profile_name("NoCollision")


def turn_to(src, dst):
    """Roll of +-90 that takes direction src onto dst."""
    for roll in (90.0, -90.0):
        r = unreal.Transform(V(0, 0, 0), unreal.Rotator(roll=roll), V(1, 1, 1))
        v = ML.transform_direction(r, V(*src))
        if (v - V(*dst)).length() < 0.01:
            return r
    raise RuntimeError("no roll for %s -> %s" % (src, dst))


bp = unreal.load_asset(BP_PATH)
H = handles(bp)
C = lambda n: H[n][1]
cockpit = rel(C("CockpitRoot"))            # cockpit space -> actor space
interior = ML.compose_transforms(rel(C("InteriorRoot")), cockpit)   # her baked meshes -> actor space
cockpit_loc = cockpit.translation


def local(world):
    """Actor-space point -> cockpit space."""
    return (world[0] - cockpit_loc.x, world[1] - cockpit_loc.y, world[2] - cockpit_loc.z)


def baked_child(name, mesh, parent_comp_world, center, turn, target, like):
    """One of her baked meshes, turned about its own centre and moved to target, under a parent at parent_comp_world."""
    comp = component(bp, name, unreal.StaticMeshComponent, like[0])
    comp.set_editor_property("static_mesh", her(mesh))
    comp.set_editor_property("override_materials", [])
    t = ML.compose_transforms(interior, unreal.Transform(V(-center[0], -center[1], -center[2]), unreal.Rotator(), V(1, 1, 1)))
    t = ML.compose_transforms(t, turn)
    t = ML.compose_transforms(t, unreal.Transform(V(*target), unreal.Rotator(), V(1, 1, 1)))
    set_transform(comp, ML.compose_transforms(t, ML.invert_transform(parent_comp_world)))
    comp.set_collision_profile_name(like[1].get_collision_profile_name())
    comp.set_editor_property("cast_shadow", True)
    return comp


# 1. Levers: her grip on the lever, her shaft under it, her boots.
for lever, grip, shaft, boot, boot_mesh in (("DriveLever", "Cube_007-0", "Cube_007-1", "DriveLeverBoot", "Cylinder_023"),
                                            ("AimLever", "Cube_008-0", "Cube_008-1", "AimLeverBoot", "Cylinder_022")):
    lc = C(lever)
    lc.set_editor_property("static_mesh", her(grip))
    lc.set_editor_property("override_materials", [])
    sc = component(bp, lever + "Shaft", unreal.StaticMeshComponent, lever)
    sc.set_editor_property("static_mesh", her(shaft))
    sc.set_editor_property("override_materials", [])
    place(sc, (0, 0, 0))
    sc.set_collision_profile_name("NoCollision")
    bc = C(boot)
    bc.set_editor_property("static_mesh", her(boot_mesh))
    bc.set_editor_property("override_materials", [])

# 2. Screens: glass centre (actor space), facing, glass size in cm, page.
SCREENS = (
    ("ScreenSight", (287.44, -78.85, 66.18), (68.4, 180, 0), 37.5, 17.0, "Sight"),     # low, straight ahead
    ("ScreenStatus", (289.9, -114.65, 164.45), (0, 180, 0), 31.9, 13.7, "Status"),     # upper left
    ("ScreenArena", (282.26, -50.3, 214.64), (-11.5, 180, 0), 53.6, 21.0, "Arena"),    # top, wide
    ("ScreenGun", (262.5, -140.1, 98.9), (0, 90, 0), 69.4, 21.0, "Gun"),               # left wall, by the rack
    ("ScreenPeriscope", (282.8, -122.2, 209.1), (-11.2, 180, 0), 28.4, 37.7, "Camera"),  # top left, tall: the gun's view
)
for name, world, rot, width, height, page in SCREENS:
    sc = component(bp, name, unreal.WidgetComponent, "CockpitRoot")
    draw = unreal.IntPoint(1024, int(round(1024 * height / width)))
    sc.set_editor_property("widget_class", unreal.CockpitDisplayWidget.static_class())
    sc.set_editor_property("draw_size", draw)
    sc.set_editor_property("space", unreal.WidgetSpace.WORLD)
    sc.set_editor_property("tick_when_offscreen", True)
    sc.set_collision_profile_name("NoCollision")
    sc.set_editor_property("cast_shadow", False)
    sc.set_editor_property("component_tags", [page])
    s = width / 1024.0
    place(sc, local(world), rot, (s, s, s))
display = C("Display")
hide(display)
display.set_editor_property("tick_when_offscreen", False)
for name in ("DisplayFrame", "DisplayMount"):
    hide(C(name))

# 3. Radio: her MIL radio as the handset, upright where the old set stood, face to the seat.
radio = C("Radio")
radio_world = ML.compose_transforms(rel(radio), cockpit)
# Antenna (her -Y end) up, keypad (her +Z) to the seat.
antenna_up = unreal.Transform(V(0, 0, 0), ML.make_rotation_from_axes(V(-1, 0, 0), V(0, 0, -1), V(0, -1, 0)), V(1, 1, 1))
baked_child("RadioBody", "Cube_003", radio_world, (287.5, -120.0, 61.0), antenna_up,
            (170.0, -20.0, 97.0), ("Radio", C("RadioHandsetGrip")))
for name in ("RadioSet", "RadioDial", "RadioLamp", "RadioHook", "RadioHandsetGrip", "RadioHandsetEar",
             "RadioHandsetMouth", "RadioHandsetKey", "RadioCable", "Int_Radio"):
    hide(C(name))

# 4. Loader tray: her tray on the right. Mouth on the tray axis, a round home in it lies where her round lay.
shell = C("ShellA")
nose = shell.get_editor_property("nose_offset")
breech = C("Breech")
tray_ram = 40.0
mouth = (112.0 + nose - tray_ram, 54.5, 109.0)
breech.set_editor_property("use_tray", True)
breech.set_editor_property("tray_relative_transform", unreal.Transform(V(*local(mouth)), unreal.Rotator(), V(1, 1, 1)))
breech.set_editor_property("tray_ram_depth", tray_ram)
breech.set_editor_property("tray_capture_radius", 28.0)
breech.set_editor_property("lift_offset", V(0.0, -7.0, 96.0))      # up to her gun housing
breech.set_editor_property("chamber_distance", 80.0)
breech.set_editor_property("carried_component_names", ["Int_pPlane249", "Int_pPlane255", "Int_pPlane256"])
tray_hidden = ["BreechTop", "BreechBottom", "BreechLeft", "BreechRight", "BreechBlock", "Int_mermi_001"]
tray_hidden += [n for n in H if n.startswith("Int_mermi_001_Piece")]
breech.set_editor_property("hidden_with_tray_names", tray_hidden)

# 5. A small shelf right of the seat, within reach: the radio stands on it, the lighter and cigarette lie on it.
SHELF_TOP = 78.0
shelf_mat = C("Int_polySurface27").get_material(0)
for name, lo, hi in (("SideShelf", (156.0, -40.0, SHELF_TOP - 2.0), (190.0, -4.0, SHELF_TOP)),
                     ("SideShelfPost", (158.0, -9.0, 0.0), (161.0, -6.0, SHELF_TOP - 2.0))):
    sc = component(bp, name, unreal.StaticMeshComponent, "CockpitRoot")
    sc.set_editor_property("static_mesh", unreal.load_asset("/Engine/BasicShapes/Cube"))
    sc.set_editor_property("override_materials", [shelf_mat])
    centre = tuple((a + b) / 2 for a, b in zip(lo, hi))
    place(sc, local(centre), (0, 0, 0), tuple((b - a) / 100.0 for a, b in zip(lo, hi)))
    sc.set_collision_profile_name("NoCollision")

# Lighter: upright on the shelf, lid up.
lighter_world = (166.0, -32.0, SHELF_TOP + 4.0)
lighter = component(bp, "Lighter", unreal.CockpitLighterComponent, "CockpitRoot")
place(lighter, local(lighter_world))
lw = ML.compose_transforms(rel(lighter), cockpit)
cig_body = C("CigaretteBody")
lid_up = turn_to((0, -1, 0), (0, 0, 1))
baked_child("LighterBody", "Cube_002-0", lw, (184.5, 19.5, 61.0), lid_up, lighter_world, ("Lighter", cig_body))
baked_child("LighterLid", "Cube_002-1", lw, (184.5, 19.5, 61.0), lid_up, lighter_world, ("Lighter", cig_body))
cig_grab = C("CigaretteGrab")
grab = component(bp, "LighterGrab", cig_grab.get_class(), "Lighter")
place(grab, (0, 0, 0))
for prop in ("GrabType",):
    try:
        grab.set_editor_property(prop, cig_grab.get_editor_property(prop))
    except Exception as e:
        print("grab prop", prop, e)
for name in [n for n in H if n == "Int_Cube_001" or n.startswith("Int_Cube_001_Piece")]:
    hide(C(name))

unreal.BlueprintEditorLibrary.compile_blueprint(bp)

# Cigarette: off the old ashtray (her ammo rack is there now) onto the shelf next to the lighter.
cig_target = V(182.0, -30.0, SHELF_TOP + 2.0)
probe = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(bp.generated_class(), V(0, 0, 0))
body = [c for c in probe.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == "CigaretteBody"][0]
centre, _, _ = unreal.SystemLibrary.get_component_bounds(body)
probe.destroy_actor()
cig = handles(bp)["Cigarette"][1]   # fresh: the compile above made new templates
cig.set_editor_property("relative_location", cig.get_editor_property("relative_location") + (cig_target - centre))

unreal.BlueprintEditorLibrary.compile_blueprint(bp)
eal.save_loaded_asset(bp, only_if_is_dirty=False)

# Check on a spawned copy.
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
a = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(bp.generated_class(), V(0, 0, 0))
for c in a.get_components_by_class(unreal.SceneComponent):
    n = c.get_name()
    if n in ("Display", "RadioBody", "LighterBody", "CigaretteBody", "SideShelf", "DriveLeverShaft", "Breech") or n.startswith("Screen"):
        b = ""
        if isinstance(c, unreal.PrimitiveComponent) and not isinstance(c, unreal.WidgetComponent):
            o, e, _ = unreal.SystemLibrary.get_component_bounds(c)
            b = "bounds %s ext %s" % ([round(v) for v in (o.x, o.y, o.z)], [round(v) for v in (e.x, e.y, e.z)])
        l = c.get_world_location()
        print("FIT", n, [round(v, 1) for v in (l.x, l.y, l.z)], "vis" if c.is_visible() else "hidden", b)
a.destroy_actor()
print("COCKPIT FIT DONE")
