# Importiert die PBR-Texturen (SourceArt/Textures) und baut die Materialbibliothek unter /Game/Art/Materials.
# Aufruf über Scripts\import_art.ps1 (UnrealEditor-Cmd -run=pythonscript).
import os
import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
TEX_SRC = os.path.join(PROJECT_DIR, "SourceArt", "Textures")
TEX_DST = "/Game/Art/Textures"
MAT_DST = "/Game/Art/Materials"

AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary


# ---------------------------------------------------------------------------
# Texturen
# ---------------------------------------------------------------------------
def import_textures():
    tasks = []
    if EAL.does_directory_exist(TEX_DST) and len(EAL.list_assets(TEX_DST)) >= 30:
        return  # schon importiert
    for name in sorted(os.listdir(TEX_SRC)):
        if not name.lower().endswith((".jpg", ".png")):
            continue
        task = unreal.AssetImportTask()
        task.filename = os.path.join(TEX_SRC, name)
        task.destination_path = TEX_DST
        task.automated = True
        task.replace_existing = True
        task.save = False
        tasks.append(task)
    AT.import_asset_tasks(tasks)

    for task in tasks:
        base = os.path.splitext(os.path.basename(task.filename))[0]
        tex = unreal.load_asset(TEX_DST + "/" + base)
        if tex is None:
            unreal.log_warning("Textur fehlt nach Import: " + base)
            continue
        if base.endswith("_nor"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
        elif base.endswith("_arm"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property("srgb", False)
        EAL.save_loaded_asset(tex)


def tex(name):
    return unreal.load_asset(TEX_DST + "/" + name)


# ---------------------------------------------------------------------------
# Hilfen
# ---------------------------------------------------------------------------
def new_material(name):
    """Legt ein Master-Material an. Existiert es schon, wird None geliefert (Masters werden nicht neu gebaut,
    damit Referenzen in Meshes erhalten bleiben)."""
    path = MAT_DST + "/" + name
    if EAL.does_asset_exist(path):
        return None
    return AT.create_asset(name, MAT_DST, unreal.Material, unreal.MaterialFactoryNew())


def scalar(mat, name, value, x, y):
    e = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", value)
    return e


def vector(mat, name, color, x, y):
    e = MEL.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("default_value", unreal.LinearColor(*color))
    return e


def multiply(mat, a, a_out, b, b_out, x, y):
    e = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, x, y)
    MEL.connect_material_expressions(a, a_out, e, "A")
    MEL.connect_material_expressions(b, b_out, e, "B")
    return e


def usages(mat):
    for usage in (unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES,
                  unreal.MaterialUsage.MATUSAGE_NANITE,
                  unreal.MaterialUsage.MATUSAGE_STATIC_LIGHTING):
        try:
            MEL.set_material_usage(mat, usage)
        except Exception:
            pass


def finish(mat):
    usages(mat)
    MEL.recompile_material(mat)
    EAL.save_loaded_asset(mat)


# ---------------------------------------------------------------------------
# Master-Materialien
# ---------------------------------------------------------------------------
def build_surface_master():
    """PBR mit Farb-, Normal- und ARM-Textur (AO/Roughness/Metallic), Kachelung in Metern."""
    mat = new_material("M_Surface")
    if mat is None:
        return unreal.load_asset(MAT_DST + "/M_Surface")
    uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1400, 0)
    tiling = scalar(mat, "Tiling", 0.5, -1400, 120)
    uv_scaled = multiply(mat, uv, "", tiling, "", -1200, 60)

    base = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -950, -300)
    base.set_editor_property("parameter_name", "BaseColorTex")
    base.set_editor_property("texture", tex("T_concrete_wall_008_diff"))
    MEL.connect_material_expressions(uv_scaled, "", base, "UVs")

    normal = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -950, 0)
    normal.set_editor_property("parameter_name", "NormalTex")
    normal.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    normal.set_editor_property("texture", tex("T_concrete_wall_008_nor"))
    MEL.connect_material_expressions(uv_scaled, "", normal, "UVs")

    arm = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -950, 300)
    arm.set_editor_property("parameter_name", "ARMTex")
    arm.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    arm.set_editor_property("texture", tex("T_concrete_wall_008_arm"))
    MEL.connect_material_expressions(uv_scaled, "", arm, "UVs")

    tint = vector(mat, "Tint", (1, 1, 1, 1), -700, -420)
    base_tinted = multiply(mat, base, "RGB", tint, "", -500, -320)
    MEL.connect_material_property(base_tinted, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Normalstärke: lerp zwischen flach und Textur
    flat = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -700, 100)
    flat.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 1))
    strength = scalar(mat, "NormalStrength", 1.0, -700, 180)
    lerp_n = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -500, 40)
    MEL.connect_material_expressions(flat, "", lerp_n, "A")
    MEL.connect_material_expressions(normal, "RGB", lerp_n, "B")
    MEL.connect_material_expressions(strength, "", lerp_n, "Alpha")
    MEL.connect_material_property(lerp_n, "", unreal.MaterialProperty.MP_NORMAL)

    MEL.connect_material_property(arm, "R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    rough_scale = scalar(mat, "RoughnessScale", 1.0, -700, 320)
    rough = multiply(mat, arm, "G", rough_scale, "", -500, 300)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    metal_scale = scalar(mat, "MetallicScale", 1.0, -700, 440)
    metal = multiply(mat, arm, "B", metal_scale, "", -500, 420)
    MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    finish(mat)
    return mat


def build_solid_master():
    """Einfarbig mit Metallic/Roughness, optional leichtes Rauschen (Sprenkel)."""
    mat = new_material("M_Solid")
    if mat is None:
        return unreal.load_asset(MAT_DST + "/M_Solid")
    color = vector(mat, "Color", (0.5, 0.5, 0.5, 1), -900, -200)
    noise = MEL.create_material_expression(mat, unreal.MaterialExpressionNoise, -1100, 0)
    noise.set_editor_property("scale", 40.0)
    noise.set_editor_property("levels", 2)
    noise.set_editor_property("output_min", 0.0)
    noise.set_editor_property("output_max", 1.0)
    speckle = scalar(mat, "Speckle", 0.0, -1100, 200)
    one = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -900, 200)
    one.set_editor_property("r", 1.0)
    lerp = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -700, 60)
    MEL.connect_material_expressions(one, "", lerp, "A")
    MEL.connect_material_expressions(noise, "", lerp, "B")
    MEL.connect_material_expressions(speckle, "", lerp, "Alpha")
    col = multiply(mat, color, "", lerp, "", -500, -100)
    MEL.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Metallic", 0.0, -500, 100), "", unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.5, -500, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
    emissive_color = vector(mat, "EmissiveColor", (0, 0, 0, 1), -700, 320)
    emissive_strength = scalar(mat, "EmissiveStrength", 0.0, -700, 420)
    emissive = multiply(mat, emissive_color, "", emissive_strength, "", -500, 360)
    MEL.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(mat)
    return mat


def build_carpaint():
    """Anthrazit-Metalliclack mit Klarlack (Clear Coat)."""
    mat = new_material("M_CarPaint")
    if mat is None:
        return unreal.load_asset(MAT_DST + "/M_CarPaint")
    # Clear Coat: Python-API kennt MP_CUSTOM_DATA0 nicht -> vorerst Default Lit mit glatter Rauheit (TODO)
    MEL.connect_material_property(vector(mat, "Color", (0.035, 0.038, 0.045, 1), -600, -200), "",
                                  unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Metallic", 0.7, -600, -60), "", unreal.MaterialProperty.MP_METALLIC)
    # feine Metallic-Flakes über Rauschen in der Rauheit
    noise = MEL.create_material_expression(mat, unreal.MaterialExpressionNoise, -900, 60)
    noise.set_editor_property("scale", 600.0)
    noise.set_editor_property("output_min", 0.25)
    noise.set_editor_property("output_max", 0.45)
    MEL.connect_material_property(noise, "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mat)
    return mat


def build_glass():
    """Getöntes Glas, transluzent mit Oberflächenbeleuchtung (Lumen-Spiegelungen)."""
    mat = new_material("M_Glass")
    if mat is None:
        return unreal.load_asset(MAT_DST + "/M_Glass")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    try:
        mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    except Exception as err:  # Enum-Namen unterscheiden sich je nach Engine-Version
        unreal.log_warning("Glas: Beleuchtungsmodus nicht gesetzt: %s" % err)
    MEL.connect_material_property(vector(mat, "Color", (0.02, 0.025, 0.03, 1), -600, -200), "",
                                  unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Metallic", 0.0, -600, -80), "", unreal.MaterialProperty.MP_METALLIC)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.03, -600, 20), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(scalar(mat, "Specular", 1.0, -600, 120), "", unreal.MaterialProperty.MP_SPECULAR)
    # Fresnel: an flachen Winkeln stärker spiegelnd/undurchsichtig
    fresnel = MEL.create_material_expression(mat, unreal.MaterialExpressionFresnel, -900, 260)
    fresnel.set_editor_property("exponent", 4.0)
    base_opacity = scalar(mat, "Opacity", 0.22, -900, 380)
    add = MEL.create_material_expression(mat, unreal.MaterialExpressionAdd, -650, 300)
    MEL.connect_material_expressions(fresnel, "", add, "A")
    MEL.connect_material_expressions(base_opacity, "", add, "B")
    sat = MEL.create_material_expression(mat, unreal.MaterialExpressionSaturate, -480, 300)
    MEL.connect_material_expressions(add, "", sat, "")
    MEL.connect_material_property(sat, "", unreal.MaterialProperty.MP_OPACITY)
    finish(mat)
    return mat


def build_whitewash():
    """Fels mit weichen Kalk-/Spritzbetonflecken: weltfestes Rauschen mischt Fels- und Putztextur."""
    mat = new_material("M_RockWhitewash")
    if mat is None:
        return unreal.load_asset(MAT_DST + "/M_RockWhitewash")
    uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1600, 0)
    uvs = multiply(mat, uv, "", scalar(mat, "Tiling", 0.25, -1600, 120), "", -1400, 60)

    def sampler(name, texname, y, kind=None):
        e = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -1150, y)
        e.set_editor_property("parameter_name", name)
        if kind:
            e.set_editor_property("sampler_type", kind)
        e.set_editor_property("texture", tex(texname))
        MEL.connect_material_expressions(uvs, "", e, "UVs")
        return e

    lin = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
    rock_c = sampler("RockColor", "T_rock_wall_10_diff", -500)
    rock_n = sampler("RockNormal", "T_rock_wall_10_nor", -250, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    rock_a = sampler("RockARM", "T_rock_wall_10_arm", 0, lin)
    lime_c = sampler("LimeColor", "T_white_plaster_rough_01_diff", 250)
    lime_a = sampler("LimeARM", "T_white_plaster_rough_01_arm", 500, lin)

    noise = MEL.create_material_expression(mat, unreal.MaterialExpressionNoise, -1150, 760)
    noise.set_editor_property("scale", 0.0045)
    noise.set_editor_property("levels", 5)
    noise.set_editor_property("output_min", 0.0)
    noise.set_editor_property("output_max", 1.0)
    sub = MEL.create_material_expression(mat, unreal.MaterialExpressionSubtract, -900, 760)
    MEL.connect_material_expressions(noise, "", sub, "A")
    MEL.connect_material_expressions(scalar(mat, "Threshold", 0.62, -1150, 900), "", sub, "B")
    sharp = multiply(mat, sub, "", scalar(mat, "Sharpness", 5.0, -900, 900), "", -700, 800)
    mask = MEL.create_material_expression(mat, unreal.MaterialExpressionSaturate, -520, 800)
    MEL.connect_material_expressions(sharp, "", mask, "")

    def lerp(a, a_out, b2, b_out, y):
        e = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -300, y)
        MEL.connect_material_expressions(a, a_out, e, "A")
        MEL.connect_material_expressions(b2, b_out, e, "B")
        MEL.connect_material_expressions(mask, "", e, "Alpha")
        return e

    rock_tinted = multiply(mat, rock_c, "RGB", vector(mat, "RockTint", (0.95, 0.92, 0.88, 1), -900, -600), "", -700, -520)
    lime_tinted = multiply(mat, lime_c, "RGB", vector(mat, "LimeTint", (1.0, 1.0, 0.97, 1), -900, 200), "", -700, 260)
    base = lerp(rock_tinted, "", lime_tinted, "", -400)
    MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    arm = lerp(rock_a, "RGB", lime_a, "RGB", 0)
    rough = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -100, 0)
    rough.set_editor_property("g", True)
    MEL.connect_material_expressions(arm, "", rough, "")
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    ao = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -100, 120)
    ao.set_editor_property("r", True)
    MEL.connect_material_expressions(arm, "", ao, "")
    MEL.connect_material_property(ao, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    flat = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -700, -200)
    flat.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 1))
    nrm = lerp(rock_n, "RGB", flat, "", -250)
    MEL.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    finish(mat)
    return mat


def build_screen():
    """Bildschirm: Render-Target als Selbstleuchten, schwarze glatte Oberfläche (spiegelt etwas)."""
    mat = new_material("M_ScreenRT")
    if mat is None:
        mat = unreal.load_asset(MAT_DST + "/M_ScreenRT")
        ensure_screen_specular(mat)
        return mat
    t = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -800, 0)
    t.set_editor_property("parameter_name", "ScreenTex")
    t.set_editor_property("texture", tex("T_concrete_wall_008_diff"))
    brightness = scalar(mat, "Brightness", 2.2, -800, 260)
    em = multiply(mat, t, "RGB", brightness, "", -500, 80)
    MEL.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(vector(mat, "Color", (0.01, 0.01, 0.012, 1), -500, -200), "",
                                  unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(scalar(mat, "Roughness", 0.12, -500, 300), "", unreal.MaterialProperty.MP_ROUGHNESS)
    ensure_screen_specular(mat, save=False)
    finish(mat)
    return mat


def ensure_screen_specular(mat, save=True):
    """Entspiegelter Bildschirm: Specular fast 0 (sonst grauer Schleier durch Spiegelung bei flachem Blickwinkel).
    Wird auch an ein vorhandenes M_ScreenRT nachgerüstet (idempotent)."""
    try:
        node = MEL.get_material_property_input_node(mat, unreal.MaterialProperty.MP_SPECULAR)
    except Exception:
        node = None
    if node is not None:
        return
    MEL.connect_material_property(scalar(mat, "Specular", 0.05, -500, 400), "", unreal.MaterialProperty.MP_SPECULAR)
    unreal.log("M_ScreenRT: Specular nachgerüstet")
    if save:
        finish(mat)


# ---------------------------------------------------------------------------
# Instanzen
# ---------------------------------------------------------------------------
def instance(name, parent, scalars=None, vectors=None, textures=None):
    path = MAT_DST + "/" + name
    if EAL.does_asset_exist(path):
        mi = unreal.load_asset(path)
    else:
        mi = AT.create_asset(name, MAT_DST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, parent)
    for key, value in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(mi, key, value)
    for key, value in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(mi, key, unreal.LinearColor(*value))
    for key, value in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(mi, key, tex(value))
    EAL.save_loaded_asset(mi)
    return mi


def surface(name, texture_id, tiling, tint=(1, 1, 1, 1), rough=1.0, metal=1.0, normal=1.0):
    return instance(name, unreal.load_asset(MAT_DST + "/M_Surface"),
                    scalars={"Tiling": tiling, "RoughnessScale": rough, "MetallicScale": metal, "NormalStrength": normal},
                    vectors={"Tint": tint},
                    textures={"BaseColorTex": "T_%s_diff" % texture_id,
                              "NormalTex": "T_%s_nor" % texture_id,
                              "ARMTex": "T_%s_arm" % texture_id})


def solid(name, color, metallic=0.0, roughness=0.5, speckle=0.0, emissive=(0, 0, 0), strength=0.0):
    return instance(name, unreal.load_asset(MAT_DST + "/M_Solid"),
                    scalars={"Metallic": metallic, "Roughness": roughness, "Speckle": speckle, "EmissiveStrength": strength},
                    vectors={"Color": color + (1,), "EmissiveColor": emissive + (1,)})


def main():
    import_textures()
    build_surface_master()
    build_solid_master()
    build_carpaint()
    build_glass()
    build_screen()
    build_whitewash()

    # Fels, Beton, Metall (Kachelung: 1/Größe der Textur in m)
    surface("MI_Rock", "rock_wall_10", 0.25, tint=(0.95, 0.92, 0.88, 1))
    surface("MI_RockDark", "rock_wall_08", 0.3, tint=(0.8, 0.78, 0.75, 1))
    surface("MI_Shotcrete", "concrete_wall_008", 0.3, tint=(0.6, 0.58, 0.55, 1), rough=1.0, normal=1.0)
    surface("MI_Corrugated", "worn_corrugated_iron", 0.5, tint=(0.95, 0.93, 0.88, 1))
    surface("MI_Concrete", "concrete_wall_008", 0.35)
    surface("MI_ConcreteSteps", "concrete_floor_worn_001", 0.6, tint=(0.9, 0.9, 0.85, 1))
    surface("MI_TrackBed", "dirty_concrete", 0.4, tint=(0.55, 0.5, 0.45, 1))
    surface("MI_RustySteel", "rusty_metal_02", 1.0, tint=(0.7, 0.6, 0.55, 1))
    surface("MI_Grating", "metal_grate_rusty", 1.0)
    surface("MI_Plaster", "white_plaster_rough_01", 0.5, tint=(1.05, 1.05, 1.05, 1))
    surface("MI_Wood", "wood_planks", 0.5, tint=(1.0, 0.85, 0.7, 1))

    # Fahrzeug und Ausstattung
    instance("MI_TrainPaint", unreal.load_asset(MAT_DST + "/M_CarPaint"))
    instance("MI_TrainGlass", unreal.load_asset(MAT_DST + "/M_Glass"))
    solid("MI_FrameBlack", (0.015, 0.015, 0.016), metallic=0.2, roughness=0.35)
    solid("MI_Interior", (0.62, 0.62, 0.6), roughness=0.85, speckle=0.35)
    solid("MI_InteriorFloor", (0.18, 0.19, 0.2), roughness=0.7, speckle=0.5)
    solid("MI_Stainless", (0.75, 0.75, 0.74), metallic=1.0, roughness=0.18)
    solid("MI_Rubber", (0.03, 0.03, 0.03), roughness=0.8)
    solid("MI_Bogie", (0.06, 0.06, 0.065), metallic=0.6, roughness=0.55)
    instance("MI_RockWhitewash", unreal.load_asset(MAT_DST + "/M_RockWhitewash"))
    solid("MI_TrainRoof", (0.10, 0.105, 0.11), metallic=0.4, roughness=0.55, speckle=0.25)
    solid("MI_DeskSpeckle", (0.60, 0.53, 0.44), roughness=0.6, speckle=0.75)
    solid("MI_BrushedAlu", (0.66, 0.67, 0.69), metallic=0.35, roughness=0.38)
    solid("MI_GatePedestal", (0.40, 0.41, 0.43), metallic=0.5, roughness=0.4)
    solid("MI_LedRed", (1, 0.1, 0.08), emissive=(1.0, 0.06, 0.04), strength=30.0)
    solid("MI_TrainGrey", (0.16, 0.165, 0.175), metallic=0.65, roughness=0.32)
    solid("MI_WhiteLine", (0.85, 0.85, 0.85), roughness=0.35, emissive=(1, 1, 1), strength=0.15)
    solid("MI_LedWarm", (1, 0.9, 0.75), emissive=(1.0, 0.78, 0.5), strength=25.0)
    solid("MI_LedWhite", (1, 1, 1), emissive=(1.0, 0.97, 0.92), strength=60.0)
    # Bedienelemente im Kommandostand
    solid("MI_Chrome", (0.92, 0.92, 0.92), metallic=1.0, roughness=0.07)
    solid("MI_KnobBlack", (0.02, 0.02, 0.022), roughness=0.42)
    solid("MI_LegendWhite", (0.86, 0.86, 0.84), roughness=0.45)
    solid("MI_PanelDark", (0.05, 0.052, 0.056), metallic=0.0, roughness=0.62)
    solid("MI_LedGreen", (0.2, 1, 0.5), emissive=(0.1, 1.0, 0.45), strength=30.0)
    solid("MI_LampTunnel", (1, 1, 1), emissive=(1.0, 0.85, 0.6), strength=40.0)
    solid("MI_Screen", (0.02, 0.03, 0.05), roughness=0.1, emissive=(0.25, 0.4, 0.7), strength=4.0)
    solid("MI_YellowMark", (0.9, 0.7, 0.02), roughness=0.6)
    solid("MI_Cable", (0.02, 0.02, 0.02), roughness=0.6)
    solid("MI_GalvSteel", (0.55, 0.56, 0.57), metallic=1.0, roughness=0.45)
    solid("MI_RopeSteel", (0.35, 0.35, 0.34), metallic=1.0, roughness=0.35)
    unreal.log("Materialbibliothek fertig")


main()
