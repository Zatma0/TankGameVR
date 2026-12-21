"""Ugurkan's loose cockpit buttons (Ugurkan/Assets/TankAsset/butonlar) on BP_PlayerTankUgurkan.
- Stick buttons on his two levers: they sink with the controller button under the same finger.
- A small panel under the display with five finger buttons: AP, HE, radio, aim assist, cockpit light.
Also maps the right A button to aim assist. Safe to run again: existing parts are moved, not doubled."""
import unreal

eal = unreal.EditorAssetLibrary
sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
SDL = unreal.SubobjectDataBlueprintFunctionLibrary
A = unreal.CockpitButtonAction

BP_PATH = "/Game/TankGame/Blueprints/Tank/BP_PlayerTankUgurkan"
BTN = "/Game/TankGame/Ugurkan/Assets/TankAsset/butonlar/"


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


def keys(*names):
    out = []
    for n in names:
        k = unreal.Key()
        k.set_editor_property("key_name", n)
        out.append(k)
    return out


def place(comp, location, rotation=(0.0, 0.0, 0.0), scale=(1.0, 1.0, 1.0)):
    comp.set_editor_property("relative_location", unreal.Vector(*location))
    comp.set_editor_property("relative_rotation", unreal.Rotator(pitch=rotation[0], yaw=rotation[1], roll=rotation[2]))
    comp.set_editor_property("relative_scale3d", unreal.Vector(*scale))


def button(bp, name, parent, mesh, location, action=A.NONE, mirror=(), rotation=(0.0, 0.0, 0.0), scale=(1.0, 1.0, 1.0),
           axis=(0.0, 0.0, -1.0), travel=0.5, face=1.0):
    comp = component(bp, name, unreal.CockpitButtonComponent, parent)
    comp.set_editor_property("static_mesh", unreal.load_asset(BTN + mesh))
    place(comp, location, rotation, scale)
    comp.set_editor_property("action", action)
    comp.set_editor_property("mirror_keys", keys(*mirror))
    comp.set_editor_property("press_axis", unreal.Vector(*axis))
    comp.set_editor_property("travel", travel)
    comp.set_editor_property("face_offset", face)
    comp.set_collision_profile_name("NoCollision")
    comp.set_editor_property("cast_shadow", False)
    return comp


def knob(mesh):
    """Top of the grip and its front face, in the lever mesh's own units (the parts are imported at 1/10)."""
    pts = []
    for section in range(mesh.get_num_sections(0)):
        verts = unreal.ProceduralMeshLibrary.get_section_from_static_mesh(mesh, 0, section)[0]
        pts += [(v.x, v.y, v.z) for v in verts]
    top = max(p[2] for p in pts)
    cap = [p for p in pts if p[2] > top - 0.15]
    cx = sum(p[0] for p in cap) / len(cap)
    cy = sum(p[1] for p in cap) / len(cap)
    grip = [p for p in pts if top - 1.3 < p[2] < top - 0.5]
    front = max(p[1] for p in grip)
    face = [p for p in grip if p[1] > front - 0.05]
    fx = sum(p[0] for p in face) / len(face)
    fz = sum(p[2] for p in face) / len(face)
    return (cx, cy, top), (fx, front, fz)


bp = unreal.load_asset(BP_PATH)
parts = handles(bp)

# ---- stick buttons: children of the lever meshes so they tilt with them. Lever space: +Y forward, +Z up.
TRIG_L = ("OculusTouch_Left_Trigger_Click", "ValveIndex_Left_Trigger_Click", "PICO_Left_Trigger_Click", "Vive_Left_Trigger_Click")
TRIG_R = ("OculusTouch_Right_Trigger_Click", "ValveIndex_Right_Trigger_Click", "PICO_Right_Trigger_Click", "Vive_Right_Trigger_Click",
          "SpaceBar", "F", "Gamepad_RightTrigger")
VIEW = ("OculusTouch_Left_X_Click", "PICO_Left_X_Click", "ValveIndex_Left_B_Click", "C", "Gamepad_FaceButton_Top")
MENU = ("OculusTouch_Left_Y_Click", "PICO_Left_Y_Click", "OculusTouch_Left_Menu_Click", "Vive_Left_Menu_Click")
ASSIST = ("OculusTouch_Right_A_Click", "PICO_Right_A_Click", "ValveIndex_Right_A_Click", "T", "Gamepad_LeftThumbstick")

(top, front) = knob(parts["DriveLever"][1].get_editor_property("static_mesh"))
print("drive knob top", top, "front", front)
button(bp, "DriveTrigger", "DriveLever", "stickbutton_front_left", (front[0], front[1] + 0.005, front[2]), mirror=TRIG_L,
       axis=(0.0, -1.0, 0.0), travel=0.3, face=0.2)
button(bp, "DriveButtonFront", "DriveLever", "stickbutton_top_front_left", (top[0], top[1] + 0.15, top[2] + 0.03), mirror=VIEW, scale=(0.85, 0.85, 0.85),
       travel=0.3, face=0.6)
button(bp, "DriveButtonBack", "DriveLever", "stickbutton_top_back_left", (top[0], top[1] - 0.15, top[2] + 0.03), mirror=MENU, scale=(0.85, 0.85, 0.85),
       travel=0.3, face=0.6)

(top, front) = knob(parts["AimLever"][1].get_editor_property("static_mesh"))
print("aim knob top", top, "front", front)
button(bp, "AimTrigger", "AimLever", "stickbutton_front_right", (front[0], front[1] + 0.005, front[2]), mirror=TRIG_R,
       axis=(0.0, -1.0, 0.0), travel=0.3, face=0.2)
button(bp, "AimButtonTop", "AimLever", "stickbutton_top_right", (top[0], top[1], top[2] + 0.04), mirror=ASSIST, travel=0.3, face=0.6)

# ---- panel under the display, leaning back to the driver. Panel space: Z out of the face, +X down the slope
# towards the seat, +Y to the driver's left. CockpitRoot sits at (150, -70, 10) in the tank.
root = component(bp, "ButtonPanel", unreal.SceneComponent, "CockpitRoot")
place(root, (59.0, 0.0, 78.0), (-40.0, 180.0, 0.0))
frame_mat = parts["DisplayFrame"][1].get_material(0)
plate = component(bp, "ButtonPanelPlate", unreal.StaticMeshComponent, "ButtonPanel")
plate.set_editor_property("static_mesh", unreal.load_asset("/Engine/BasicShapes/Cube"))
place(plate, (0.0, 0.0, -1.5), scale=(0.10, 0.38, 0.03))
plate.set_material(0, frame_mat)
plate.set_collision_profile_name("NoCollision")
arm = component(bp, "ButtonPanelArm", unreal.StaticMeshComponent, "CockpitRoot")
arm.set_editor_property("static_mesh", unreal.load_asset("/Engine/BasicShapes/Cube"))
place(arm, (69.0, 0.0, 74.5), scale=(0.16, 0.05, 0.03))
arm.set_material(0, frame_mat)
arm.set_collision_profile_name("NoCollision")

PANEL = (("ButtonAP", "button_plus", A.LOAD_AP, "AP", 14.0, (10.0, 10.0, 10.0), (0.0, 0.0, 0.0), 2.0),
         ("ButtonHE", "button_dot", A.LOAD_HE, "HE", 7.0, (10.0, 10.0, 10.0), (0.0, 0.0, 0.0), 2.0),
         ("ButtonRadio", "button_key", A.RADIO, "RADIO", 0.0, (10.0, 10.0, 10.0), (0.0, 0.0, 0.0), 1.0),
         ("ButtonAssist", "button_square", A.TOGGLE_AIM_ASSIST, "ASSIST", -7.0, (4.0, 4.0, 4.0), (0.0, 0.0, 0.0), 2.0),
         ("ButtonLight", "button_longkey", A.COCKPIT_LIGHT, "LIGHT", -14.0, (3.5, 10.0, 10.0), (0.0, 90.0, 0.0), 1.0))
for name, mesh, action, text, y, scale, rot, half in PANEL:
    button(bp, name, "ButtonPanel", mesh, (-1.0, y, half), action=action, rotation=rot, scale=scale, travel=0.6, face=half)
    label = component(bp, name + "Label", unreal.TextRenderComponent, "ButtonPanel")
    label.set_editor_property("text", text)
    label.set_editor_property("world_size", 1.3)
    label.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
    label.set_editor_property("vertical_alignment", unreal.VerticalTextAligment.EVRTA_TEXT_CENTER)
    label.set_editor_property("text_render_color", unreal.Color(r=230, g=230, b=220, a=255))
    place(label, (3.2, y, 0.15), (90.0, 0.0, 0.0))

unreal.BlueprintEditorLibrary.compile_blueprint(bp)
eal.save_loaded_asset(bp)

# ---- right A toggles aim assist, as T does on the keyboard
imc = unreal.load_asset("/Game/TankGame/Input/IMC_Tank")
assist = unreal.load_asset("/Game/TankGame/Input/IA_Tank_ToggleAimAssist")
have = {str(m.get_editor_property("key").get_editor_property("key_name")) for m in imc.get_editor_property("default_key_mappings").get_editor_property("mappings")}
for k in keys("OculusTouch_Right_A_Click", "PICO_Right_A_Click", "ValveIndex_Right_A_Click"):
    if str(k.get_editor_property("key_name")) not in have:
        imc.map_key(assist, k)
eal.save_loaded_asset(imc, False)
print("BUTTONS DONE")
