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
def jpeg_width(path):
    """Bildbreite aus dem JPEG-Kopf (SOF-Marker), ohne Zusatzbibliotheken; 0 wenn unbekannt."""
    try:
        with open(path, "rb") as f:
            data = f.read(1 << 20)
        i = 2
        while i < len(data) - 9:
            if data[i] != 0xFF:
                i += 1
                continue
            marker = data[i + 1]
            length = (data[i + 2] << 8) | data[i + 3]
            if marker in (0xC0, 0xC1, 0xC2):
                return (data[i + 7] << 8) | data[i + 8]
            i += 2 + length
    except OSError:
        pass
    return 0


def import_textures():
    """Importiert neue Texturen und solche, deren Quelle eine andere Auflösung hat (z. B. 2K -> 4K)."""
    tasks = []
    for name in sorted(os.listdir(TEX_SRC)):
        if not name.lower().endswith((".jpg", ".png")):
            continue
        base = os.path.splitext(name)[0]
        existing = unreal.load_asset(TEX_DST + "/" + base) if EAL.does_asset_exist(TEX_DST + "/" + base) else None
        if existing is not None:
            width = jpeg_width(os.path.join(TEX_SRC, name))
            if width == 0 or existing.blueprint_get_size_x() == width:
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
    # volle Pfade (/Game/...) für Texturen aus Fab-Paketen, sonst eigene Texturen unter /Game/Art/Textures
    return unreal.load_asset(name if name.startswith("/Game/") else TEX_DST + "/" + name)


# Megascans-Flächen aus dem Fab-Paket „Automotive Winter Scene“ (nicht im Git): nur Farbe und Normalen; Rauheit/AO
# bleiben von Poly Haven (die Megascans-Masken haben andere Kanäle: TRO/HRO statt AO-Rauheit-Metall)
FAB_SURF = "/Game/AutomotiveWinterScene/Megascans/Surfaces/"


def fab_tex(rel, fallback):
    path = FAB_SURF + rel
    return path if EAL.does_asset_exist(path) else fallback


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
    rough = lerp(rough, "", scalar(mat, "IceRough", 0.22, -800, 1000), "", multiply(mat, ice_amt, "", snow, "", -700, 950), -600, 900)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    metal_scale = scalar(mat, "MetallicScale", 1.0, -700, 440)
    metal = multiply(mat, arm, "B", metal_scale, "", -500, 420)
    MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    finish(mat)
    return mat


def build_surface_hq_master():
    """Wie M_Surface, aber ohne sichtbare Kachelung: zweite Textur-Abtastung in anderem Maßstab, per weltfestem
    Rauschen eingeblendet, dazu großflächige Helligkeits- und Rauheitsvariation (wirkt bei Tunneln/Hallen echter)."""
    mat = new_material("M_SurfaceHQ3")
    if mat is None:
        return unreal.load_asset(MAT_DST + "/M_SurfaceHQ3")
    uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1900, 0)
    tiling = scalar(mat, "Tiling", 0.5, -1900, 120)
    uv_a = multiply(mat, uv, "", tiling, "", -1700, 40)
    macro = scalar(mat, "MacroScale", 0.37, -1900, 240)
    uv_b0 = multiply(mat, uv_a, "", macro, "", -1500, 200)
    offs = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant2Vector, -1700, 320)
    offs.set_editor_property("r", 0.31)
    offs.set_editor_property("g", 0.17)
    uv_b = MEL.create_material_expression(mat, unreal.MaterialExpressionAdd, -1350, 240)
    MEL.connect_material_expressions(uv_b0, "", uv_b, "A")
    MEL.connect_material_expressions(offs, "", uv_b, "B")

    def sample(param, default, uvs, x, y, kind=None):
        s = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
        s.set_editor_property("parameter_name", param)
        if kind is not None:
            s.set_editor_property("sampler_type", kind)
        s.set_editor_property("texture", tex(default))
        MEL.connect_material_expressions(uvs, "", s, "UVs")
        return s

    def noise_node(scale, x, y):
        n = MEL.create_material_expression(mat, unreal.MaterialExpressionNoise, x, y)
        n.set_editor_property("scale", scale)
        n.set_editor_property("levels", 3)
        n.set_editor_property("output_min", 0.0)
        n.set_editor_property("output_max", 1.0)
        return n

    def lerp(a, a_out, b, b_out, alpha, x, y):
        e = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
        MEL.connect_material_expressions(a, a_out, e, "A")
        MEL.connect_material_expressions(b, b_out, e, "B")
        MEL.connect_material_expressions(alpha, "", e, "Alpha")
        return e

    blend_noise = noise_node(0.0016, -1350, 520)          # ~6 m große Flecken
    var_amt = scalar(mat, "MacroVariation", 0.6, -1350, 640)
    alpha = multiply(mat, blend_noise, "", var_amt, "", -1150, 560)

    base_a = sample("BaseColorTex", "T_concrete_wall_008_diff", uv_a, -1150, -500)
    base_b = sample("BaseColorTex", "T_concrete_wall_008_diff", uv_b, -1150, -250)
    base = lerp(base_a, "RGB", base_b, "RGB", alpha, -900, -380)
    bright_noise = noise_node(0.0007, -1150, -80)          # großflächige Helligkeitsschwankung
    lo = scalar(mat, "BrightMin", 0.82, -1150, 40)
    hi = scalar(mat, "BrightMax", 1.10, -1150, 120)
    bright = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -900, -60)
    MEL.connect_material_expressions(lo, "", bright, "A")
    MEL.connect_material_expressions(hi, "", bright, "B")
    MEL.connect_material_expressions(bright_noise, "", bright, "Alpha")
    tint = vector(mat, "Tint", (1, 1, 1, 1), -900, -520)
    base_t = multiply(mat, base, "", tint, "", -700, -440)
    base_v = multiply(mat, base_t, "", bright, "", -500, -400)

    # --- Nässe (M_SurfaceHQ3): senkrechte Feuchtefahnen an Wänden, Pfützen auf waagrechten Flächen ---
    def node(cls, x, y):
        return MEL.create_material_expression(mat, cls, x, y)

    def op(cls, a, a_out, b2, b_out, x, y):
        e = node(cls, x, y)
        MEL.connect_material_expressions(a, a_out, e, "A")
        MEL.connect_material_expressions(b2, b_out, e, "B")
        return e

    def sat(a, x, y):
        e = node(unreal.MaterialExpressionSaturate, x, y)
        MEL.connect_material_expressions(a, "", e, "")
        return e

    wp = node(unreal.MaterialExpressionWorldPosition, -2300, 1500)
    squash = node(unreal.MaterialExpressionConstant3Vector, -2300, 1620)
    squash.set_editor_property("constant", unreal.LinearColor(1.0, 1.0, 0.12, 1))
    wps = op(unreal.MaterialExpressionMultiply, wp, "", squash, "", -2100, 1540)
    wet_noise = node(unreal.MaterialExpressionNoise, -1900, 1540)
    wet_noise.set_editor_property("scale", 0.008)
    wet_noise.set_editor_property("levels", 4)
    wet_noise.set_editor_property("output_min", 0.0)
    wet_noise.set_editor_property("output_max", 1.0)
    MEL.connect_material_expressions(wps, "", wet_noise, "Position")
    wet_amt = scalar(mat, "WetAmount", 0.0, -1900, 1700)
    one_c = node(unreal.MaterialExpressionConstant, -1900, 1780)
    one_c.set_editor_property("r", 1.0)
    wet_thr = op(unreal.MaterialExpressionSubtract, one_c, "", wet_amt, "", -1700, 1720)
    wet0 = op(unreal.MaterialExpressionSubtract, wet_noise, "", wet_thr, "", -1550, 1600)
    wet1 = multiply(mat, wet0, "", scalar(mat, "WetSharpness", 4.0, -1700, 1820), "", -1400, 1640)
    wet = sat(wet1, -1250, 1640)
    # Pfützen: nur nach oben zeigende Flächen, fleckiges Rauschen
    vn = node(unreal.MaterialExpressionVertexNormalWS, -2100, 1950)
    vz = node(unreal.MaterialExpressionComponentMask, -1900, 1950)
    vz.set_editor_property("b", True)
    MEL.connect_material_expressions(vn, "", vz, "")
    up0 = op(unreal.MaterialExpressionSubtract, vz, "", scalar(mat, "PuddleSlope", 0.85, -2100, 2060), "", -1700, 1980)
    up = sat(multiply(mat, up0, "", scalar(mat, "PuddleSlopeSharp", 12.0, -1900, 2120), "", -1550, 2020), -1400, 2020)
    pud_noise = node(unreal.MaterialExpressionNoise, -1900, 2200)
    pud_noise.set_editor_property("scale", 0.012)
    pud_noise.set_editor_property("levels", 3)
    pud_noise.set_editor_property("output_min", 0.0)
    pud_noise.set_editor_property("output_max", 1.0)
    pud_amt = scalar(mat, "PuddleAmount", 0.0, -1900, 2340)
    pud_thr = op(unreal.MaterialExpressionSubtract, one_c, "", pud_amt, "", -1700, 2320)
    pud0 = op(unreal.MaterialExpressionSubtract, pud_noise, "", pud_thr, "", -1550, 2240)
    pud1 = sat(multiply(mat, pud0, "", scalar(mat, "PuddleSharpness", 8.0, -1700, 2420), "", -1400, 2280), -1250, 2280)
    puddle = multiply(mat, pud1, "", up, "", -1100, 2100)
    wet_all = op(unreal.MaterialExpressionMax, wet, "", puddle, "", -950, 1800)
    # Farbe: nass dunkler
    dark = node(unreal.MaterialExpressionLinearInterpolate, -800, 1700)
    MEL.connect_material_expressions(one_c, "", dark, "A")
    MEL.connect_material_expressions(scalar(mat, "WetDarken", 0.55, -950, 1950), "", dark, "B")
    MEL.connect_material_expressions(wet_all, "", dark, "Alpha")
    base_w = multiply(mat, base_v, "", dark, "", -350, -300)
    MEL.connect_material_property(base_w, "", unreal.MaterialProperty.MP_BASE_COLOR)

    nrm_a = sample("NormalTex", "T_concrete_wall_008_nor", uv_a, -1150, 200, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    nrm_b = sample("NormalTex", "T_concrete_wall_008_nor", uv_b, -1150, 420, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    nrm = lerp(nrm_a, "RGB", nrm_b, "RGB", alpha, -900, 300)
    flat = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -900, 440)
    flat.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 1))
    strength = scalar(mat, "NormalStrength", 1.0, -900, 520)
    nrm_s = lerp(flat, "", nrm, "", strength, -700, 360)
    nrm_w = node(unreal.MaterialExpressionLinearInterpolate, -500, 420)
    MEL.connect_material_expressions(nrm_s, "", nrm_w, "A")
    MEL.connect_material_expressions(flat, "", nrm_w, "B")
    MEL.connect_material_expressions(puddle, "", nrm_w, "Alpha")        # Wasserspiegel glättet die Normalen
    MEL.connect_material_property(nrm_w, "", unreal.MaterialProperty.MP_NORMAL)

    # ARM-Texturen sind als "Masks" komprimiert -> Sampler-Typ Masks (sonst schlägt die Übersetzung fehl)
    arm_a = sample("ARMTex", "T_concrete_wall_008_arm", uv_a, -1150, 760, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    arm_b = sample("ARMTex", "T_concrete_wall_008_arm", uv_b, -1150, 980, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    arm = lerp(arm_a, "RGB", arm_b, "RGB", alpha, -900, 860)
    mask_r = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -700, 760)
    mask_r.set_editor_property("r", True)
    mask_r.set_editor_property("g", False)
    mask_r.set_editor_property("b", False)
    MEL.connect_material_expressions(arm, "", mask_r, "")
    MEL.connect_material_property(mask_r, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    mask_g = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -700, 860)
    mask_g.set_editor_property("r", False)
    mask_g.set_editor_property("g", True)
    mask_g.set_editor_property("b", False)
    MEL.connect_material_expressions(arm, "", mask_g, "")
    rough_scale = scalar(mat, "RoughnessScale", 1.0, -700, 960)
    rough_noise = noise_node(0.003, -900, 1100)
    rough_var = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -700, 1080)
    c_lo = scalar(mat, "RoughVarMin", 0.85, -900, 1200)
    c_hi = scalar(mat, "RoughVarMax", 1.15, -900, 1280)
    MEL.connect_material_expressions(c_lo, "", rough_var, "A")
    MEL.connect_material_expressions(c_hi, "", rough_var, "B")
    MEL.connect_material_expressions(rough_noise, "", rough_var, "Alpha")
    rough1 = multiply(mat, mask_g, "", rough_scale, "", -500, 900)
    rough = multiply(mat, rough1, "", rough_var, "", -350, 940)
    rough_wet = node(unreal.MaterialExpressionLinearInterpolate, -200, 980)
    MEL.connect_material_expressions(rough, "", rough_wet, "A")
    MEL.connect_material_expressions(scalar(mat, "WetRoughness", 0.18, -350, 1060), "", rough_wet, "B")
    MEL.connect_material_expressions(wet, "", rough_wet, "Alpha")
    rough_p = node(unreal.MaterialExpressionLinearInterpolate, -50, 1020)
    MEL.connect_material_expressions(rough_wet, "", rough_p, "A")
    MEL.connect_material_expressions(scalar(mat, "PuddleRoughness", 0.03, -200, 1120), "", rough_p, "B")
    MEL.connect_material_expressions(puddle, "", rough_p, "Alpha")
    MEL.connect_material_property(rough_p, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mask_b = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -700, 1180)
    mask_b.set_editor_property("r", False)
    mask_b.set_editor_property("g", False)
    mask_b.set_editor_property("b", True)
    MEL.connect_material_expressions(arm, "", mask_b, "")
    metal_scale = scalar(mat, "MetallicScale", 1.0, -700, 1280)
    metal = multiply(mat, mask_b, "", metal_scale, "", -500, 1200)
    MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    finish(mat)
    return mat


def build_solid_master():
    """Einfarbig mit Metallic/Roughness, optional Sprenkel (Filz, Spachtel). Die Sprenkel (~7 mm) werden nach
    Pixelgröße ausgeblendet: prozedurales Rauschen hat keine Mipmaps und flimmert sonst, sobald ein Sprenkel
    kleiner als ein Pixel wird (alte Version M_Solid: 0,25-mm-Rauschen -> starkes Flimmern)."""
    mat = new_material("M_Solid2")
    if mat is None:
        return unreal.load_asset(MAT_DST + "/M_Solid2")
    color = vector(mat, "Color", (0.5, 0.5, 0.5, 1), -900, -200)
    sscale = scalar(mat, "SpeckleScale", 1.4, -1500, 300)
    noise = MEL.create_material_expression(mat, unreal.MaterialExpressionNoise, -1300, 0)
    noise.set_editor_property("scale", 1.4)
    noise.set_editor_property("levels", 2)
    noise.set_editor_property("output_min", 0.0)
    noise.set_editor_property("output_max", 1.0)
    # Pixelgröße in cm: |ddx(WP)| + |ddy(WP)|
    wp = MEL.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1700, 400)
    dx = MEL.create_material_expression(mat, unreal.MaterialExpressionDDX, -1500, 420)
    dy = MEL.create_material_expression(mat, unreal.MaterialExpressionDDY, -1500, 520)
    MEL.connect_material_expressions(wp, "", dx, "")
    MEL.connect_material_expressions(wp, "", dy, "")
    lx = MEL.create_material_expression(mat, unreal.MaterialExpressionLength, -1350, 420)
    ly = MEL.create_material_expression(mat, unreal.MaterialExpressionLength, -1350, 520)
    MEL.connect_material_expressions(dx, "", lx, "")
    MEL.connect_material_expressions(dy, "", ly, "")
    fp = MEL.create_material_expression(mat, unreal.MaterialExpressionAdd, -1200, 460)
    MEL.connect_material_expressions(lx, "", fp, "A")
    MEL.connect_material_expressions(ly, "", fp, "B")
    fp2 = multiply(mat, fp, "", sscale, "", -1050, 420)
    fp3 = multiply(mat, fp2, "", scalar(mat, "SpeckleFadeRate", 2.5, -1200, 600), "", -900, 460)
    fade0 = MEL.create_material_expression(mat, unreal.MaterialExpressionSubtract, -750, 460)
    MEL.connect_material_expressions(scalar(mat, "SpeckleFadeStart", 1.2, -900, 600), "", fade0, "A")
    MEL.connect_material_expressions(fp3, "", fade0, "B")
    fade = MEL.create_material_expression(mat, unreal.MaterialExpressionSaturate, -600, 460)
    MEL.connect_material_expressions(fade0, "", fade, "")
    mean = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -1100, 160)
    mean.set_editor_property("r", 0.5)
    sp = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -900, 60)
    MEL.connect_material_expressions(mean, "", sp, "A")
    MEL.connect_material_expressions(noise, "", sp, "B")
    MEL.connect_material_expressions(fade, "", sp, "Alpha")
    speckle = scalar(mat, "Speckle", 0.0, -1100, 200)
    one = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, -900, 200)
    one.set_editor_property("r", 1.0)
    lerp = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -700, 60)
    MEL.connect_material_expressions(one, "", lerp, "A")
    MEL.connect_material_expressions(sp, "", lerp, "B")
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
        mat = unreal.load_asset(MAT_DST + "/M_CarPaint")
        ensure_clear_coat(mat)
        return mat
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
    ensure_clear_coat(mat, save=False)
    finish(mat)
    return mat


def ensure_clear_coat(mat, save=True):
    """Klarlack: Shading-Modell Clear Coat. Die Eingänge ClearCoat/ClearCoatRoughness sind per Python nicht
    verdrahtbar, ihre Standardwerte (1,0 / 0,1) ergeben aber genau einen glatten Decklack über dem Metallic-Lack."""
    if mat.get_editor_property("shading_model") == unreal.MaterialShadingModel.MSM_CLEAR_COAT:
        return
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
    unreal.log("M_CarPaint: Klarlack aktiviert")
    if save:
        finish(mat)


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
    """Gekalkter Fels (Bergkaverne): der Kalkanstrich folgt dem Fels – Reliefnormalen bleiben erhalten, Kalk sitzt
    auf den Graten (AO hoch), Klüfte bleiben dunkler; großflächiges weltfestes Rauschen lässt den Fels stellenweise
    durchscheinen, senkrecht gestreckte Sinter-/Schmutzfahnen dunkeln den Anstrich ab."""
    mat = new_material("M_RockWhitewash3")
    if mat is None:
        return unreal.load_asset(MAT_DST + "/M_RockWhitewash3")
    uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1900, 0)
    uvs = multiply(mat, uv, "", scalar(mat, "Tiling", 0.25, -1900, 120), "", -1700, 60)
    masks = unreal.MaterialSamplerType.SAMPLERTYPE_MASKS

    def sampler(name, texname, y, kind=None):
        e = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -1450, y)
        e.set_editor_property("parameter_name", name)
        if kind:
            e.set_editor_property("sampler_type", kind)
        e.set_editor_property("texture", tex(texname))
        MEL.connect_material_expressions(uvs, "", e, "UVs")
        return e

    def node(cls, x, y):
        return MEL.create_material_expression(mat, cls, x, y)

    def op(cls, a, a_out, b2, b_out, x, y):
        e = node(cls, x, y)
        MEL.connect_material_expressions(a, a_out, e, "A")
        MEL.connect_material_expressions(b2, b_out, e, "B")
        return e

    def lerp3(a, a_out, b2, b_out, alpha, alpha_out, x, y):
        e = node(unreal.MaterialExpressionLinearInterpolate, x, y)
        MEL.connect_material_expressions(a, a_out, e, "A")
        MEL.connect_material_expressions(b2, b_out, e, "B")
        MEL.connect_material_expressions(alpha, alpha_out, e, "Alpha")
        return e

    def noise(scale, levels, pos, x, y):
        n = node(unreal.MaterialExpressionNoise, x, y)
        n.set_editor_property("scale", scale)
        n.set_editor_property("levels", levels)
        n.set_editor_property("output_min", 0.0)
        n.set_editor_property("output_max", 1.0)
        if pos is not None:
            MEL.connect_material_expressions(pos, "", n, "Position")
        return n

    rock_c = sampler("RockColor", "T_rock_wall_10_diff", -700)
    rock_n = sampler("RockNormal", "T_rock_wall_10_nor", -450, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    rock_a = sampler("RockARM", "T_rock_wall_10_arm", -200, masks)
    lime_c = sampler("LimeColor", "T_white_plaster_rough_01_diff", 50)
    lime_a = sampler("LimeARM", "T_white_plaster_rough_01_arm", 300, masks)

    def chan(src, ch, x, y):
        m = node(unreal.MaterialExpressionComponentMask, x, y)
        m.set_editor_property(ch, True)
        MEL.connect_material_expressions(src, "", m, "")
        return m

    rock_ao = chan(rock_a, "r", -1200, -200)
    # Deckungsmaske: großflächiges Rauschen + Grate (AO) - Schwelle, weich
    cover_n = noise(0.0022, 5, None, -1450, 600)
    ridge = multiply(mat, rock_ao, "", scalar(mat, "RidgeWeight", 0.55, -1450, 760), "", -1200, 700)
    cov = op(unreal.MaterialExpressionAdd, cover_n, "", ridge, "", -1000, 640)
    cov2 = op(unreal.MaterialExpressionSubtract, cov, "", scalar(mat, "Coverage", 0.62, -1200, 840), "", -850, 680)
    cov3 = multiply(mat, cov2, "", scalar(mat, "Softness", 2.4, -1000, 860), "", -700, 720)
    mask = node(unreal.MaterialExpressionSaturate, -550, 720)
    MEL.connect_material_expressions(cov3, "", mask, "")

    # Sinterfahnen: Weltposition senkrecht gestaucht -> lange senkrechte Streifen
    wp = node(unreal.MaterialExpressionWorldPosition, -1700, 1000)
    squash = node(unreal.MaterialExpressionConstant3Vector, -1700, 1120)
    squash.set_editor_property("constant", unreal.LinearColor(1.0, 1.0, 0.08, 1))
    wps = multiply(mat, wp, "", squash, "", -1500, 1040)
    streak_n = noise(0.012, 3, wps, -1300, 1040)
    streak0 = op(unreal.MaterialExpressionSubtract, streak_n, "", scalar(mat, "StreakThreshold", 0.55, -1300, 1180), "", -1100, 1080)
    streak1 = multiply(mat, streak0, "", scalar(mat, "StreakStrength", 1.6, -1100, 1200), "", -950, 1120)
    streak = node(unreal.MaterialExpressionSaturate, -800, 1120)
    MEL.connect_material_expressions(streak1, "", streak, "")

    # Kalkfarbe: Kalktextur x Relief (Klüfte dunkler) x Schmutzfahnen
    # Putztextur ist cremefarben -> nur ihre Helligkeitsstruktur verwenden, Farbe kommt aus LimeTint
    lime_g = node(unreal.MaterialExpressionDesaturation, -1250, 20)
    MEL.connect_material_expressions(lime_c, "RGB", lime_g, "")
    lime_t = multiply(mat, lime_g, "", vector(mat, "LimeTint", (0.86, 0.87, 0.88, 1), -1200, 80), "", -1000, 60)
    relief = lerp3(scalar(mat, "CreviceDark", 0.55, -1200, 200), "", scalar(mat, "One", 1.0, -1200, 260), "",
                   rock_ao, "", -1000, 200)
    lime_r = multiply(mat, lime_t, "", relief, "", -800, 100)
    dirt_col = vector(mat, "StreakTint", (0.70, 0.66, 0.60, 1), -1000, 300)
    lime_d = lerp3(lime_r, "", multiply(mat, lime_r, "", dirt_col, "", -800, 260), "", streak, "", -600, 160)
    rock_t = multiply(mat, rock_c, "RGB", vector(mat, "RockTint", (0.80, 0.78, 0.74, 1), -1200, -800), "", -1000, -720)
    base = lerp3(rock_t, "", lime_d, "", mask, "", -350, -300)
    MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Rauheit, AO
    rock_r = chan(rock_a, "g", -1200, -120)
    lime_r2 = chan(lime_a, "g", -1200, 400)
    lime_rough = op(unreal.MaterialExpressionMax, lime_r2, "", scalar(mat, "LimeRoughMin", 0.85, -1200, 460), "", -1000, 420)
    rough = lerp3(rock_r, "", lime_rough, "", mask, "", -350, 0)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(rock_ao, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)

    # Normalen: Felsrelief bleibt unter dem Anstrich, nur leicht geglättet
    flat = node(unreal.MaterialExpressionConstant3Vector, -1200, -380)
    flat.set_editor_property("constant", unreal.LinearColor(0, 0, 1, 1))
    soft_n = lerp3(rock_n, "RGB", flat, "", scalar(mat, "LimeNormalFlatten", 0.35, -1200, -300), "", -1000, -400)
    nrm = lerp3(rock_n, "RGB", soft_n, "", mask, "", -350, -500)
    MEL.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    finish(mat)
    return mat


def build_terrain():
    """Gelände um die Bergstation: Schnee auf flachen Flächen, Fels in steilen Hängen (nach Hangneigung der
    Vertex-Normalen, mit Rauschen ausgefranst). Texturen weltfest projiziert (UV-frei): Schnee von oben, Fels
    zweiseitig (biplanar), großflächige Variation aus der Luftbild-Schneetextur."""
    mat = new_material("M_Terrain5")
    if mat is None:
        return unreal.load_asset(MAT_DST + "/M_Terrain5")
    masks = unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
    normal_t = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL

    def node(cls, x, y):
        return MEL.create_material_expression(mat, cls, x, y)

    def op(cls, a, a_out, b2, b_out, x, y):
        e = node(cls, x, y)
        MEL.connect_material_expressions(a, a_out, e, "A")
        MEL.connect_material_expressions(b2, b_out, e, "B")
        return e

    def mask(src, chans, x, y):
        m = node(unreal.MaterialExpressionComponentMask, x, y)
        for c in "rgba":
            m.set_editor_property(c, c in chans)      # Vorgabe ist nicht "alles aus" -> jeden Kanal setzen
        MEL.connect_material_expressions(src, "", m, "")
        return m

    def tex(param, default, uvs, x, y, kind=None):
        e = node(unreal.MaterialExpressionTextureSampleParameter2D, x, y)
        e.set_editor_property("parameter_name", param)
        if kind is not None:
            e.set_editor_property("sampler_type", kind)
        e.set_editor_property("texture", unreal.load_asset(TEX_DST + "/" + default))
        MEL.connect_material_expressions(uvs, "", e, "UVs")
        return e

    def lerp(a, a_out, b2, b_out, al, x, y):
        e = node(unreal.MaterialExpressionLinearInterpolate, x, y)
        MEL.connect_material_expressions(a, a_out, e, "A")
        MEL.connect_material_expressions(b2, b_out, e, "B")
        MEL.connect_material_expressions(al, "", e, "Alpha")
        return e

    def sat(a, x, y):
        e = node(unreal.MaterialExpressionSaturate, x, y)
        MEL.connect_material_expressions(a, "", e, "")
        return e

    wp = node(unreal.MaterialExpressionWorldPosition, -2600, 0)
    wpm = multiply(mat, wp, "", scalar(mat, "Meter", 0.01, -2600, 120), "", -2400, 40)     # cm -> m
    xy = mask(wpm, "rg", -2200, -200)
    xz = mask(wpm, "rb", -2200, 0)
    yz = mask(wpm, "gb", -2200, 200)
    uv_snow = multiply(mat, xy, "", scalar(mat, "SnowTile", 0.33, -2200, -320), "", -2000, -260)
    uv_macro = multiply(mat, xy, "", scalar(mat, "MacroTile", 0.012, -2200, -420), "", -2000, -400)
    rt = scalar(mat, "RockTile", 0.2, -2200, 320)
    uv_rx = multiply(mat, xz, "", rt, "", -2000, 0)
    uv_ry = multiply(mat, yz, "", rt, "", -2000, 200)

    # Schnee in zwei inkommensurablen Kachelgrößen (3 m und ~14 m, versetzt), per Weltrauschen (~20 m) gemischt:
    # sonst wiederholen sich die Strukturen der Schneetextur sichtbar im 3-m-Raster
    uv_snow2 = op(unreal.MaterialExpressionAdd,
                  multiply(mat, xy, "", scalar(mat, "SnowTile2", 0.071, -2200, -560), "", -2000, -600), "",
                  mask(vector(mat, "SnowOffset2", (0.37, 0.61, 0, 0), -2300, -660), "rg", -2150, -660), "", -1900, -640)
    uv_snow2m = mask(uv_snow2, "rg", -1800, -640)
    sc1 = tex("SnowColor", "T_snow_02_diff", uv_snow, -1700, -700)
    sn1 = tex("SnowNormal", "T_snow_02_nor", uv_snow, -1700, -480, normal_t)
    sa1 = tex("SnowARM", "T_snow_02_arm", uv_snow, -1700, -260, masks)
    sc2 = tex("SnowColor", "T_snow_02_diff", uv_snow2m, -1550, -900)
    sn2 = tex("SnowNormal", "T_snow_02_nor", uv_snow2m, -1550, -1100, normal_t)
    sa2 = tex("SnowARM", "T_snow_02_arm", uv_snow2m, -1550, -1300, masks)
    mix_n = node(unreal.MaterialExpressionNoise, -1900, -1400)
    mix_n.set_editor_property("scale", 0.05)
    mix_n.set_editor_property("levels", 3)
    mix_n.set_editor_property("output_min", 0.0)
    mix_n.set_editor_property("output_max", 1.0)
    mixw = sat(mix_n, -1750, -1400)
    snow_c = lerp(sc1, "RGB", sc2, "RGB", mixw, -1350, -800)
    snow_n = lerp(sn1, "RGB", sn2, "RGB", mixw, -1350, -1000)
    snow_a = lerp(sa1, "", sa2, "", mixw, -1350, -1200)
    # Detailkontrast der Schneefarbe etwas abflachen (Spuren/Rillen der Fototextur nicht als Muster lesen)
    snow_c = lerp(snow_c, "", vector(mat, "SnowFlat", (0.82, 0.84, 0.86, 1), -1350, -620), "RGB",
                  scalar(mat, "SnowFlatten", 0.35, -1350, -560), -1200, -700)
    macro = tex("MacroColor", "T_snow_field_aerial_diff", uv_macro, -1700, -40)
    rx_c = tex("RockColor", "T_rock_wall_08_diff", uv_rx, -1700, 200)
    ry_c = tex("RockColor", "T_rock_wall_08_diff", uv_ry, -1700, 420)
    rx_n = tex("RockNormal", "T_rock_wall_08_nor", uv_rx, -1700, 640, normal_t)
    ry_n = tex("RockNormal", "T_rock_wall_08_nor", uv_ry, -1700, 860, normal_t)
    rx_a = tex("RockARM", "T_rock_wall_08_arm", uv_rx, -1700, 1080, masks)

    vn = node(unreal.MaterialExpressionVertexNormalWS, -2200, 700)
    nx = node(unreal.MaterialExpressionAbs, -2000, 700)
    MEL.connect_material_expressions(mask(vn, "r", -2100, 640), "", nx, "")
    ny = node(unreal.MaterialExpressionAbs, -2000, 800)
    MEL.connect_material_expressions(mask(vn, "g", -2100, 780), "", ny, "")
    nz = mask(vn, "b", -2100, 900)
    wsum = op(unreal.MaterialExpressionAdd, nx, "", ny, "", -1850, 740)
    wxb = op(unreal.MaterialExpressionDivide, ny, "", wsum, "", -1700, 1300)   # Gewicht Projektion XZ (Hang quer zu Y)
    rock_c = lerp(rx_c, "RGB", ry_c, "RGB", wxb, -1400, 300)
    rock_n = lerp(rx_n, "RGB", ry_n, "RGB", wxb, -1400, 700)
    rock_t = multiply(mat, rock_c, "", vector(mat, "RockTint", (0.55, 0.53, 0.52, 1), -1600, 1450), "", -1200, 340)

    # Schneebedeckung nach Hangneigung + Rauschen
    nse = node(unreal.MaterialExpressionNoise, -1900, 1600)
    nse.set_editor_property("scale", 0.004)
    nse.set_editor_property("levels", 4)
    nse.set_editor_property("output_min", -0.5)
    nse.set_editor_property("output_max", 0.5)
    c0 = op(unreal.MaterialExpressionSubtract, nz, "", scalar(mat, "SnowSlope", 0.78, -1900, 1750), "", -1650, 1550)
    c1 = op(unreal.MaterialExpressionAdd, c0, "", multiply(mat, nse, "", scalar(mat, "SnowNoise", 0.25, -1900, 1850), "", -1700, 1700), "", -1500, 1600)
    snow = sat(multiply(mat, c1, "", scalar(mat, "SnowSharp", 9.0, -1600, 1800), "", -1350, 1650), -1200, 1650)
    # Pisten (Vertex-Farbe R, build_terrain.py): immer Schnee, präpariert mit Spurstreifen der Pistengeräte
    # Vertex-Farbe (build_terrain.py): R Piste, G Gletscher, B Fels (Hangneigung/Grate aus dem Geländemodell)
    vcol = node(unreal.MaterialExpressionVertexColor, -1900, 2050)
    piste = mask(vcol, "r", -1750, 2050)
    glac = mask(vcol, "g", -1750, 2120)
    rockv = mask(vcol, "b", -1750, 2190)
    rn = node(unreal.MaterialExpressionNoise, -1900, 2300)
    rn.set_editor_property("scale", 0.06)
    rn.set_editor_property("levels", 4)
    rn.set_editor_property("output_min", -0.5)
    rn.set_editor_property("output_max", 0.5)
    rock_amt = sat(op(unreal.MaterialExpressionSubtract,
                      op(unreal.MaterialExpressionAdd, multiply(mat, rockv, "", scalar(mat, "RockGain", 1.5, -1750, 2400), "", -1600, 2250), "",
                         multiply(mat, rn, "", scalar(mat, "RockNoise", 0.8, -1750, 2460), "", -1600, 2330), "", -1450, 2280), "",
                      scalar(mat, "RockBias", 0.25, -1450, 2400), "", -1300, 2300), -1150, 2300)
    snow = op(unreal.MaterialExpressionMin, snow, "",
              op(unreal.MaterialExpressionSubtract, scalar(mat, "One", 1.0, -1150, 2400), "", rock_amt, "", -1050, 2350), "", -1000, 1750)
    snow = op(unreal.MaterialExpressionMax, snow, "", piste, "", -900, 1700)

    macro_l = mask(macro, "r", -1450, -40)
    mvar = lerp(scalar(mat, "MacroMin", 0.78, -1450, 60), "", scalar(mat, "MacroMax", 1.12, -1450, 120), "", macro_l, -1250, 0)
    snow_t = multiply(mat, snow_c, "", vector(mat, "SnowTint", (0.92, 0.95, 1.0, 1), -1500, -820), "", -1250, -700)
    snow_v = multiply(mat, snow_t, "", mvar, "", -1050, -600)
    # Spurstreifen quer zur Fallinie (Breite eines Pistengeräts ~5,5 m): Streifenkoordinate = Lage quer zur
    # waagrechten Komponente der Normalen
    nxy = op(unreal.MaterialExpressionAdd, mask(vn, "rg", -1900, 2200), "",
             mask(vector(mat, "FallEps", (0.0001, 0.0, 0.0, 0.0), -2050, 2300), "rg", -1900, 2300), "", -1750, 2250)
    nn = node(unreal.MaterialExpressionNormalize, -1600, 2250)
    MEL.connect_material_expressions(nxy, "", nn, "")
    across = op(unreal.MaterialExpressionSubtract,
                multiply(mat, mask(wpm, "g", -1600, 2400), "", mask(nn, "r", -1450, 2250), "", -1300, 2350), "",
                multiply(mat, mask(wpm, "r", -1600, 2500), "", mask(nn, "g", -1450, 2320), "", -1300, 2450), "", -1150, 2400)
    fr = node(unreal.MaterialExpressionFrac, -950, 2400)
    MEL.connect_material_expressions(multiply(mat, across, "", scalar(mat, "GroomFreq", 0.18, -1150, 2500), "", -1050, 2450), "", fr, "")
    tri = node(unreal.MaterialExpressionAbs, -800, 2400)
    MEL.connect_material_expressions(op(unreal.MaterialExpressionSubtract, fr, "", scalar(mat, "Half", 0.5, -950, 2500), "", -880, 2450), "", tri, "")
    groom = lerp(scalar(mat, "GroomDark", 0.93, -800, 2500), "", scalar(mat, "GroomLight", 1.04, -800, 2550), "",
                 multiply(mat, tri, "", scalar(mat, "Two", 2.0, -800, 2600), "", -700, 2450), -600, 2450)
    snow_v = lerp(snow_v, "", multiply(mat, snow_v, "", groom, "", -900, -500), "", piste, -900, -560)
    # Gletscher: Schnee leicht bläulich; in steileren Zonen (Brüche) blankes Eis mit dunkelblauen Spalten
    steep = sat(multiply(mat, op(unreal.MaterialExpressionSubtract, scalar(mat, "IceSlope", 0.975, -1300, 2600), "", nz, "", -1150, 2600), "",
                         scalar(mat, "IceSharp", 25.0, -1150, 2680), "", -1000, 2620), -880, 2620)
    ice_amt = multiply(mat, glac, "", steep, "", -760, 2600)
    cn = node(unreal.MaterialExpressionNoise, -1300, 2800)
    cn.set_editor_property("scale", 0.25)
    cn.set_editor_property("levels", 3)
    cn.set_editor_property("output_min", 0.0)
    cn.set_editor_property("output_max", 1.0)
    crev = sat(multiply(mat, op(unreal.MaterialExpressionSubtract, cn, "", scalar(mat, "CrevBias", 0.55, -1300, 2900), "", -1150, 2820), "",
                        scalar(mat, "CrevSharp", 5.0, -1150, 2900), "", -1000, 2840), -880, 2840)
    ice_c = lerp(vector(mat, "IceLight", (0.62, 0.78, 0.9, 1), -880, 2950), "", vector(mat, "IceDeep", (0.1, 0.27, 0.45, 1), -880, 3020), "",
                 crev, -740, 2900)
    snow_g = lerp(snow_v, "", multiply(mat, snow_v, "", vector(mat, "GlacierTint", (0.9, 0.95, 1.05, 1), -880, 2500), "", -760, 2480), "",
                  glac, -640, 2480)
    snow_v = lerp(snow_g, "", ice_c, "", ice_amt, -620, 2700)
    base = lerp(rock_t, "", snow_v, "", snow, -800, -200)
    MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    nrm = lerp(rock_n, "", snow_n, "", snow, -800, 400)
    MEL.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    rough = lerp(mask(rx_a, "g", -1300, 1080), "", mask(snow_a, "g", -1300, -260), "", snow, -800, 800)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(lerp(mask(rx_a, "r", -1300, 1180), "", mask(snow_a, "r", -1300, -160), "", snow, -800, 950),
                                  "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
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
    if mi.get_editor_property("parent") != parent:      # greift bei frisch angelegtem Master nicht immer
        mi.set_editor_property("parent", parent)
    for key, value in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(mi, key, value)
    for key, value in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(mi, key, unreal.LinearColor(*value))
    for key, value in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(mi, key, tex(value))
    EAL.save_loaded_asset(mi, only_if_is_dirty=False)   # Elternwechsel markiert das Paket nicht als geändert
    return mi


def surface(name, texture_id, tiling, tint=(1, 1, 1, 1), rough=1.0, metal=1.0, normal=1.0, wet=0.0, puddle=0.0):
    return instance(name, unreal.load_asset(MAT_DST + "/M_SurfaceHQ3"),
                    scalars={"Tiling": tiling, "RoughnessScale": rough, "MetallicScale": metal, "NormalStrength": normal,
                             "WetAmount": wet, "PuddleAmount": puddle, "WetDarken": 0.74, "WetSharpness": 2.2,
                             "WetRoughness": 0.38},
                    vectors={"Tint": tint},
                    textures={"BaseColorTex": "T_%s_diff" % texture_id,
                              "NormalTex": "T_%s_nor" % texture_id,
                              "ARMTex": "T_%s_arm" % texture_id})


def solid(name, color, metallic=0.0, roughness=0.5, speckle=0.0, emissive=(0, 0, 0), strength=0.0):
    return instance(name, unreal.load_asset(MAT_DST + "/M_Solid2"),
                    scalars={"Metallic": metallic, "Roughness": roughness, "Speckle": speckle, "EmissiveStrength": strength},
                    vectors={"Color": color + (1,), "EmissiveColor": emissive + (1,)})


def main():
    import_textures()
    build_surface_master()
    build_surface_hq_master()
    build_solid_master()
    build_carpaint()
    build_glass()
    build_screen()
    build_whitewash()
    build_terrain()
    # Vorversionen der Master VOR dem Anlegen der Instanzen entfernen: das Löschen setzt bei verweisenden Instanzen
    # das Elternmaterial auf None und speichert sie; instance() setzt es danach neu.
    for old in ("M_SurfaceHQ", "M_SurfaceHQ2", "M_RockWhitewash", "M_RockWhitewash2", "M_Solid", "M_Terrain", "M_Terrain2", "M_Terrain3", "M_Terrain4"):
        if EAL.does_asset_exist(MAT_DST + "/" + old):
            EAL.delete_asset(MAT_DST + "/" + old)
    
    # Fels, Beton, Metall (Kachelung: 1/Größe der Textur in m)
    # Tunnel feucht (Fotos: dunkle Nässefahnen, glänzende Stellen), Gleisbett mit Pfützen
    surface("MI_Rock", "rock_wall_10", 0.25, tint=(0.95, 0.92, 0.88, 1), wet=0.35, puddle=0.3)
    surface("MI_RockDark", "rock_wall_08", 0.3, tint=(0.8, 0.78, 0.75, 1), wet=0.35)
    surface("MI_Shotcrete", "concrete_wall_008", 0.3, tint=(0.6, 0.58, 0.55, 1), rough=1.0, normal=1.0, wet=0.25)
    surface("MI_Corrugated", "worn_corrugated_iron", 0.5, tint=(0.95, 0.93, 0.88, 1), wet=0.3)
    surface("MI_Concrete", "concrete_wall_008", 0.35)
    surface("MI_ConcreteSteps", "concrete_floor_worn_001", 0.6, tint=(0.9, 0.9, 0.85, 1))
    surface("MI_TrackBed", "dirty_concrete", 0.4, tint=(0.55, 0.5, 0.45, 1), wet=0.3, puddle=0.45)
    surface("MI_RustySteel", "rusty_metal_02", 1.0, tint=(0.7, 0.6, 0.55, 1))
    surface("MI_Grating", "metal_grate_rusty", 1.0)
    surface("MI_Plaster", "white_plaster_rough_01", 0.5, tint=(1.05, 1.05, 1.05, 1), rough=1.5)   # matt (keine hellen Spiegelflecken)
    surface("MI_Wood", "wood_planks", 0.5, tint=(1.0, 0.85, 0.7, 1))

    # Fahrzeug und Ausstattung
    instance("MI_TrainPaint", unreal.load_asset(MAT_DST + "/M_CarPaint"),
             scalars={"Metallic": 0.6}, vectors={"Color": (0.030, 0.037, 0.052, 1)})   # blaustichiges Anthrazit (Fotos)
    instance("MI_TrainGlass", unreal.load_asset(MAT_DST + "/M_Glass"),
             scalars={"Opacity": 0.45}, vectors={"Color": (0.012, 0.016, 0.022, 1)})   # getönt wie im Foto
    solid("MI_FrameBlack", (0.015, 0.015, 0.016), metallic=0.2, roughness=0.35)
    solid("MI_Interior", (0.62, 0.62, 0.6), roughness=0.85, speckle=0.35)
    solid("MI_InteriorFloor", (0.18, 0.19, 0.2), roughness=0.7, speckle=0.5)
    solid("MI_Stainless", (0.75, 0.75, 0.74), metallic=1.0, roughness=0.18)
    solid("MI_Rubber", (0.03, 0.03, 0.03), roughness=0.8)
    solid("MI_Bogie", (0.06, 0.06, 0.065), metallic=0.6, roughness=0.55)
    instance("MI_RockWhitewash", unreal.load_asset(MAT_DST + "/M_RockWhitewash3"),
             scalars={"Coverage": 0.22, "Softness": 3.0})   # etwa halb gekalkt, Fels scheint durch
    solid("MI_TrainRoof", (0.10, 0.105, 0.11), metallic=0.4, roughness=0.55, speckle=0.25)
    solid("MI_DeskSpeckle", (0.60, 0.53, 0.44), roughness=0.6, speckle=0.75)
    solid("MI_BrushedAlu", (0.66, 0.67, 0.69), metallic=0.35, roughness=0.38)
    solid("MI_GatePedestal", (0.40, 0.41, 0.43), metallic=0.5, roughness=0.4)
    solid("MI_LedRed", (1, 0.1, 0.08), emissive=(1.0, 0.06, 0.04), strength=30.0)
    solid("MI_TrainGrey", (0.15, 0.16, 0.185), metallic=0.65, roughness=0.30)
    solid("MI_WhiteLine", (0.85, 0.85, 0.85), roughness=0.35, emissive=(1, 1, 1), strength=0.15)
    solid("MI_LedWarm", (1, 0.9, 0.75), emissive=(1.0, 0.78, 0.5), strength=25.0)
    solid("MI_LedWhite", (1, 1, 1), emissive=(1.0, 0.97, 0.92), strength=60.0)
    # Bedienelemente im Kommandostand
    solid("MI_Chrome", (0.92, 0.92, 0.92), metallic=1.0, roughness=0.07)
    solid("MI_KnobBlack", (0.02, 0.02, 0.022), roughness=0.42)
    solid("MI_LegendWhite", (0.86, 0.86, 0.84), roughness=0.45)
    # Gletscher draußen
    solid("MI_Daylight", (0.9, 0.95, 1.0), roughness=1.0, emissive=(0.88, 0.94, 1.0), strength=45.0)
    solid("MI_FrostedGlass", (0.82, 0.86, 0.9), roughness=0.18, emissive=(0.8, 0.88, 1.0), strength=6.0)
    # Tunnelausstattung
    solid("MI_FirstAidGreen", (0.02, 0.30, 0.10), roughness=0.35)          # Verbandkasten (nicht selbstleuchtend)
    solid("MI_SignGreen", (0.02, 0.42, 0.14), roughness=0.4, emissive=(0.03, 0.85, 0.28), strength=3.5)
    # Fahrgäste
    solid("MI_Skin", (0.62, 0.44, 0.34), roughness=0.62)
    solid("MI_HelmetWhite", (0.82, 0.82, 0.83), roughness=0.25)
    solid("MI_GogglesLens", (0.75, 0.38, 0.05), metallic=1.0, roughness=0.12)
    solid("MI_SkiTop", (0.70, 0.08, 0.06), roughness=0.3, speckle=0.3)
    solid("MI_PantsDark", (0.03, 0.033, 0.04), roughness=0.75)
    solid("MI_PantsBlue", (0.04, 0.07, 0.18), roughness=0.75)
    for nm, col in (("Red", (0.55, 0.04, 0.03)), ("Blue", (0.03, 0.10, 0.42)), ("Yellow", (0.80, 0.55, 0.02)),
                    ("Teal", (0.0, 0.32, 0.33)), ("Black", (0.025, 0.025, 0.028)), ("White", (0.78, 0.78, 0.80)),
                    ("Green", (0.05, 0.30, 0.07)), ("Orange", (0.85, 0.22, 0.02))):
        solid("MI_Jacket" + nm, col, roughness=0.55)
    solid("MI_PanelDark", (0.05, 0.052, 0.056), metallic=0.0, roughness=0.62)
    solid("MI_LedGreen", (0.2, 1, 0.5), emissive=(0.1, 1.0, 0.45), strength=30.0)
    solid("MI_WhitePaint", (0.80, 0.80, 0.78), roughness=0.85, speckle=0.12)   # Maschinenhalle (weiß gestrichen)
    # Gletschergebiet im Winter: Schnee bis ~60° Hangneigung, nur steile Felswände frei (Nutzer: "alles verschneit")
    instance("MI_Terrain", unreal.load_asset(MAT_DST + "/M_Terrain5"),
             scalars={"SnowSlope": 0.50, "SnowNoise": 0.16, "SnowSharp": 7.0, "IceSlope": 0.86, "CrevSharp": 4.0,
                      "RockBias": 1.05, "RockNoise": 0.3, "RockGain": 2.6, "GroomDark": 0.97, "GroomLight": 1.015},
             vectors={"GlacierTint": (0.96, 0.98, 1.02, 1), "RockTint": (0.42, 0.41, 0.40, 1)},
             textures={"SnowColor": fab_tex("CleanSnow/T_CleanSnow_BC", "T_snow_02_diff"),
                       "SnowNormal": fab_tex("CleanSnow/T_CleanSnow_N", "T_snow_02_nor"),
                       "RockColor": fab_tex("RockWall/T_Rock_BC", "T_rock_wall_08_diff"),
                       "RockNormal": fab_tex("RockWall/T_Rock_N", "T_rock_wall_08_nor")})
    surface("MI_TreadPlate", "metal_plate", 1.6, tint=(0.85, 0.86, 0.88, 1))                  # Riffelblech Fahrstand
    surface("MI_SeatLeather", "fabric_leather_02", 3.0, tint=(0.16, 0.17, 0.19, 1), metal=0.0)     # Fahrersitz
    solid("MI_RedPaint", (0.55, 0.035, 0.02), roughness=0.35)
    surface("MI_Asphalt", "asphalt_snow", 0.25)                                                    # Parkplatz Tal
    solid("MI_GlacierIce", (0.55, 0.72, 0.86), roughness=0.22, speckle=0.18)      # Eisklippen (Fab-Modelle)
    if EAL.does_asset_exist(FAB_SURF + "CleanSnow/T_CleanSnow_BC"):        # Schneewälle am Parkplatz Tal
        instance("MI_SnowPile", unreal.load_asset(MAT_DST + "/M_SurfaceHQ3"),
                 scalars={"Tiling": 0.4, "RoughnessScale": 1.0, "MetallicScale": 0.0, "NormalStrength": 1.0,
                          "WetAmount": 0.0, "PuddleAmount": 0.0, "WetDarken": 0.74, "WetSharpness": 2.2, "WetRoughness": 0.38},
                 vectors={"Tint": (0.95, 0.97, 1.0, 1)},
                 textures={"BaseColorTex": FAB_SURF + "CleanSnow/T_CleanSnow_BC", "NormalTex": FAB_SURF + "CleanSnow/T_CleanSnow_N",
                           "ARMTex": "T_snow_02_arm"})
    else:
        solid("MI_SnowPile", (0.82, 0.85, 0.90), roughness=0.7, speckle=0.25)
    for hl in ("MI_HeadlampUp", "MI_HeadlampDown"):          # Zugspitzen-Leuchten, Farbe/Stärke setzt das Spiel
        solid(hl, (0.9, 0.9, 0.9), roughness=0.15, emissive=(1.0, 0.97, 0.92), strength=60.0)
    solid("MI_LedPanel", (1, 1, 1), emissive=(1.0, 0.97, 0.93), strength=5.0)   # Diffusor Bahnsteigleuchten
    solid("MI_LampTunnel", (1, 1, 1), emissive=(1.0, 0.85, 0.6), strength=40.0)
    solid("MI_Screen", (0.02, 0.03, 0.05), roughness=0.1, emissive=(0.25, 0.4, 0.7), strength=4.0)
    solid("MI_YellowMark", (0.9, 0.7, 0.02), roughness=0.6)
    solid("MI_Cable", (0.02, 0.02, 0.02), roughness=0.6)
    solid("MI_GalvSteel", (0.55, 0.56, 0.57), metallic=1.0, roughness=0.45)
    # Stationsausstattung (2026-11-30): Granitboden, Alu-Wandpaneele, Holzfassade, rutschfester Belag, Fliesen,
    # Schilder-Atlas als Leuchtkasten (Scripts/make_signs.py)
    surface("MI_GraniteFloor", "granite_tile", 0.5, tint=(0.85, 0.85, 0.85, 1), metal=0.0)
    surface("MI_LarchWood", "brown_planks_05", 0.45, tint=(1.0, 0.92, 0.82, 1), metal=0.0)
    surface("MI_AntiSkid", "anti_skid_tiles", 0.6, tint=(0.55, 0.57, 0.6, 1), metal=0.3)
    surface("MI_HallTiles", "floor_tiles_06", 0.5, metal=0.0)
    solid("MI_AluPanel", (0.66, 0.68, 0.70), metallic=1.0, roughness=0.32)
    solid("MI_SignBlue", (0.02, 0.09, 0.26), roughness=0.4)
    solid("MI_PineNeedles", (0.035, 0.075, 0.04), roughness=0.85)
    instance("MI_SignAtlas", unreal.load_asset(MAT_DST + "/M_ScreenRT"), scalars={"Brightness": 3.2},
             textures={"ScreenTex": "T_signs_diff"})
    solid("MI_RopeSteel", (0.35, 0.35, 0.34), metallic=1.0, roughness=0.35)
unreal.log("Materialbibliothek fertig")


main()
