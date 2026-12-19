"""Smoke and fire for the blast effects (ATankBlast): a ball whose edge is eaten away by noise, so it reads as a cloud.
"Erode" goes up while the puff gets older and tears holes into it. Safe to run again."""
import unreal

DIR = "/Game/TankGame/Materials"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def load_or_create(name, cls, factory):
    path = f"{DIR}/{name}"
    return eal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(name, DIR, cls, factory)


def link(source, output, target, pin):
    # A wrong pin name only returns False, which is easy to miss.
    if not mel.connect_material_expressions(source, output, target, pin):
        raise RuntimeError(f"no pin '{pin}' on {target.get_name()}: {mel.get_material_expression_input_names(target)}")


def build_master():
    m = load_or_create("M_BlastPuff", unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(m)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)

    def node(cls, x, y):
        return mel.create_material_expression(m, cls, x, y)

    def scalar(name, value, y):
        p = node(unreal.MaterialExpressionScalarParameter, -1300, y)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", value)
        return p

    color = node(unreal.MaterialExpressionVectorParameter, -1300, -300)
    color.set_editor_property("parameter_name", "Color")
    strength = scalar("EmissiveStrength", 1.0, -100)
    opacity = scalar("Opacity", 0.9, 0)
    erode = scalar("Erode", 0.4, 100)
    seed = scalar("Seed", 0.0, 200)
    soft_edge = scalar("SoftEdge", 40.0, 600)

    # Noise stuck to the ball and scaled with it, so the lumps grow with the puff instead of sliding over it.
    spot = node(unreal.MaterialExpressionCustom, -1000, 300)
    spot.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    spot.set_editor_property("description", "Spot on the ball")
    spot.set_editor_property("code", "return (P - C) / max(R, 1.0) * 2.6 + Seed * float3(1.0, 0.7, 1.3);")
    inputs = []
    for name in ("P", "C", "R", "Seed"):
        i = unreal.CustomInput()
        i.set_editor_property("input_name", name)
        inputs.append(i)
    spot.set_editor_property("inputs", inputs)
    for cls, pin, y in ((unreal.MaterialExpressionWorldPosition, "P", 300), (unreal.MaterialExpressionObjectPositionWS, "C", 400), (unreal.MaterialExpressionObjectRadius, "R", 500)):
        link(node(cls, -1300, y), "", spot, pin)
    link(seed, "", spot, "Seed")
    noise = node(unreal.MaterialExpressionNoise, -800, 300)
    noise.set_editor_property("scale", 1.0)
    noise.set_editor_property("levels", 3)
    noise.set_editor_property("output_min", 0.0)
    noise.set_editor_property("output_max", 1.0)
    noise.set_editor_property("noise_function", unreal.NoiseFunction.NOISEFUNCTION_GRADIENT_TEX)
    link(spot, "", noise, "")

    normal = node(unreal.MaterialExpressionVertexNormalWS, -800, 100)
    view = node(unreal.MaterialExpressionCameraVectorWS, -800, 200)

    def custom(text, code, pins, out, x, y):
        c = node(unreal.MaterialExpressionCustom, x, y)
        c.set_editor_property("output_type", out)
        c.set_editor_property("description", text)
        c.set_editor_property("code", code)
        made = []
        for name, _ in pins:
            i = unreal.CustomInput()
            i.set_editor_property("input_name", name)
            made.append(i)
        c.set_editor_property("inputs", made)
        for name, source in pins:
            link(source, "", c, name)
        return c

    density = custom("Density", "float d = saturate(dot(N, V)); return smoothstep(0.0, 0.45, d - Noise * Erode) * Opacity;",
                     [("N", normal), ("V", view), ("Noise", noise), ("Erode", erode), ("Opacity", opacity)],
                     unreal.CustomMaterialOutputType.CMOT_FLOAT1, -450, 200)
    shade = custom("Lit from above", "return Color.rgb * Strength * lerp(0.45, 1.5, Noise) * (0.8 + 0.35 * N.z);",
                   [("Color", color), ("Strength", strength), ("Noise", noise), ("N", normal)],
                   unreal.CustomMaterialOutputType.CMOT_FLOAT3, -450, -100)
    soft = node(unreal.MaterialExpressionDepthFade, -450, 450)
    link(density, "", soft, "")
    link(soft_edge, "", soft, "FadeDistance")
    mel.connect_material_property(shade, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(soft, "", unreal.MaterialProperty.MP_OPACITY)
    mel.layout_material_expressions(m)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, False)
    return m


master = build_master()
for name, color, strength, soft_edge in (("MI_Blast_Smoke", (0.2, 0.19, 0.18), 1.0, 40.0), ("MI_Blast_Fire", (1.0, 0.25, 0.03), 7.0, 20.0)):
    mi = load_or_create(name, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, master)
    mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(*color))
    mel.set_material_instance_scalar_parameter_value(mi, "EmissiveStrength", strength)
    mel.set_material_instance_scalar_parameter_value(mi, "SoftEdge", soft_edge)
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
print("blast materials done")
