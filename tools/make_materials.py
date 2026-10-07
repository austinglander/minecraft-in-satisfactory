"""Creates SatisCraftory's materials in the SML editor project, headless:

    UnrealEditor-Cmd.exe C:\\SatisDev\\SML\\FactoryGame.uproject -run=pythonscript -script=<this file> -unattended

Every Minecraft surface Satisfactory draws (Steve, held items; blocks later) uses one of these with a
texture parameter "Tex" set at runtime (UMaterialInstanceDynamic):
  - M_McCutout:      masked (alpha test), two-sided; base colour = Tex.rgb * vertex colour.
  - M_McTranslucent: blended version for translucent batches.
Lit by Satisfactory's scene (default lit, matte). Re-running replaces them.
"""

import unreal

PATH = "/SatisCraftory/Materials"
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary


def make(name, blend_mode):
    full = f"{PATH}/{name}"
    # Rebuild an existing one in place: headless, the asset registry hasn't scanned the plugin yet
    # (does_asset_exist says no) but loading it from disk works; re-creating the name would fail.
    mat = unreal.load_asset(full)
    if mat is not None:
        lib.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, PATH, unreal.Material, unreal.MaterialFactoryNew())
    if mat is None:
        raise RuntimeError(f"couldn't create or load {full}")
    mat.set_editor_property("blend_mode", blend_mode)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_static_lighting", False)

    tex = lib.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0)
    tex.set_editor_property("parameter_name", "Tex")
    tex.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/DefaultTexture"))
    tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)

    vcol = lib.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -600, 300)

    rgb = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 0)
    lib.connect_material_expressions(tex, "RGB", rgb, "A")
    lib.connect_material_expressions(vcol, "", rgb, "B")

    # Flatter, Minecraft-like shading under Satisfactory's strong sun (values from SatisCraftory.ini):
    # Albedo scales the colour (less washed out), Ambient adds a share of it as light (shadowed sides
    # stay readable).
    albedo = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -450, -200)
    albedo.set_editor_property("parameter_name", "Albedo")
    albedo.set_editor_property("default_value", 0.7)
    base = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -150, -100)
    lib.connect_material_expressions(rgb, "", base, "A")
    lib.connect_material_expressions(albedo, "", base, "B")
    lib.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)

    ambient = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -450, -300)
    ambient.set_editor_property("parameter_name", "Ambient")
    ambient.set_editor_property("default_value", 0.35)
    # Light-emitting blocks (glowstone, torches, lava) glow on their own faces: UV1.x carries the
    # block's light level / 15, scaled by "Glow" (SatisCraftory.ini BlockGlow).
    uv1 = lib.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -750, -450)
    uv1.set_editor_property("coordinate_index", 1)
    emit_level = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -600, -450)
    emit_level.set_editor_property("r", True)
    emit_level.set_editor_property("g", False)
    emit_level.set_editor_property("b", False)
    emit_level.set_editor_property("a", False)
    lib.connect_material_expressions(uv1, "", emit_level, "")
    glow_param = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -600, -550)
    glow_param.set_editor_property("parameter_name", "Glow")
    glow_param.set_editor_property("default_value", 1.0)
    emit = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -450, -500)
    lib.connect_material_expressions(emit_level, "", emit, "A")
    lib.connect_material_expressions(glow_param, "", emit, "B")
    light_share = lib.create_material_expression(mat, unreal.MaterialExpressionAdd, -300, -350)
    lib.connect_material_expressions(ambient, "", light_share, "A")
    lib.connect_material_expressions(emit, "", light_share, "B")

    glow = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -150, -250)
    lib.connect_material_expressions(rgb, "", glow, "A")
    lib.connect_material_expressions(light_share, "", glow, "B")
    lib.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    alpha = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 200)
    lib.connect_material_expressions(tex, "A", alpha, "A")
    lib.connect_material_expressions(vcol, "A", alpha, "B")
    if blend_mode == unreal.BlendMode.BLEND_MASKED:
        lib.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    else:
        lib.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY)

    rough = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 400)
    rough.set_editor_property("r", 0.9)
    lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 500)
    spec.set_editor_property("r", 0.2)
    lib.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    lib.recompile_material(mat)
    assets.save_asset(full)
    unreal.log(f"SatisCraftory: created {full}")


make("M_McCutout", unreal.BlendMode.BLEND_MASKED)
make("M_McTranslucent", unreal.BlendMode.BLEND_TRANSLUCENT)
