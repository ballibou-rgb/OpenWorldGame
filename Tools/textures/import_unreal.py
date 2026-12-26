"""Laeuft im Unreal-Editor ohne Fenster, gestartet von Scripts/import-textures.sh.

Legt in /Game/OWG/World je Bodentextur Farbe, Normal und Rauheit an, dazu das Material M_Ground und je Boden eine Instanz MI_<Name>, und M_Water.
Fuer Bauteile M_Wall und je Oberflaeche MW_<Name>. Bilder aus Tools/textures/eigene gehen vor.
"""
import os
import sys

import unreal

SOURCE = os.environ["OWG_TEXTURES"]
NAMES = os.environ["OWG_TEXTURE_NAMES"].split()
WALLS = os.environ["OWG_WALL_NAMES"].split()
OWN = os.environ["OWG_OWN_TEXTURES"]
FOLDER = "/Game/OWG/World"
TILE_SIZE = 300.0  # Kantenlaenge einer Kachel in cm
WALL_SIZE = 200.0  # dasselbe an Bauteilen

tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary


def find_file(name, suffix):
    own = os.path.join(OWN, f"{name}{suffix}.png")
    if os.path.exists(own):
        return own
    path = os.path.join(SOURCE, f"{name}{suffix}.jpg")
    # Manche Vorlagen haben keine Rauheit, dann gilt die von Granit.
    return path if os.path.exists(path) or suffix != "_R" else os.path.join(SOURCE, "Rock_Granite_R.jpg")


def import_texture(name, suffix):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", find_file(name, suffix))
    task.set_editor_property("destination_path", FOLDER)
    task.set_editor_property("destination_name", f"T_{name}{suffix}")
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    tools.import_asset_tasks([task])
    texture = assets.load_asset(f"{FOLDER}/T_{name}{suffix}")
    if not texture:
        raise RuntimeError(f"Import fehlgeschlagen: {name}{suffix}")
    if suffix:
        compression = "TC_NORMALMAP" if suffix == "_N" else "TC_MASKS"
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("compression_settings", getattr(unreal.TextureCompressionSettings, compression))
    assets.save_loaded_asset(texture, False)
    return texture


def make_material(defaults):
    """Boden, der von oben nach Weltposition gekachelt wird. Zweimal verschieden gross, damit sich das Muster nicht aufdraengt."""
    path = f"{FOLDER}/M_Ground"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    material = tools.create_asset("M_Ground", FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    # Die Normal-Map gilt entlang der Oberflaeche, sonst saehen Haenge wie flacher Boden aus.
    material.set_editor_property("tangent_space_normal", True)

    def add(kind, x, y, **values):
        node = materials.create_material_expression(material, kind, x, y)
        for key, value in values.items():
            node.set_editor_property(key, value)
        return node

    def connect(start, end, pin, output=""):
        if not materials.connect_material_expressions(start, output, end, pin):
            raise RuntimeError(f"Material: Verbindung zu {pin} fehlgeschlagen")

    position = add(unreal.MaterialExpressionWorldPosition, -1500, 0)
    flat = add(unreal.MaterialExpressionComponentMask, -1300, 0, r=True, g=True, b=False, a=False)
    connect(position, flat, "")
    size = add(unreal.MaterialExpressionScalarParameter, -1300, 200, parameter_name="TileSize", default_value=TILE_SIZE)
    near = add(unreal.MaterialExpressionDivide, -1100, 0)
    connect(flat, near, "A")
    connect(size, near, "B")
    # Krumme Zahl, damit sich beide Muster nie decken
    far = add(unreal.MaterialExpressionMultiply, -900, 200, const_b=0.237)
    connect(near, far, "A")

    def sample(parameter, suffix, coordinates, y):
        kind = {"": "SAMPLERTYPE_COLOR", "_N": "SAMPLERTYPE_NORMAL", "_R": "SAMPLERTYPE_MASKS"}[suffix]
        node = add(unreal.MaterialExpressionTextureSampleParameter2D, -650, y, parameter_name=parameter, texture=defaults[suffix],
                   sampler_type=getattr(unreal.MaterialSamplerType, kind))
        connect(coordinates, node, "")  # leer = erster Eingang, die Koordinaten
        return node

    def blend(first, second, y, amount):
        node = add(unreal.MaterialExpressionLinearInterpolate, -300, y, const_alpha=amount)
        connect(first, node, "A", "RGB")
        connect(second, node, "B", "RGB")
        return node

    color = blend(sample("Color", "", near, -400), sample("Color", "", far, -150), -300, 0.4)
    normal = sample("Normal", "_N", near, 150)
    roughness = sample("Roughness", "_R", near, 400)
    for node, output, target in ((color, "", "MP_BASE_COLOR"), (normal, "RGB", "MP_NORMAL"), (roughness, "R", "MP_ROUGHNESS")):
        if not materials.connect_material_property(node, output, getattr(unreal.MaterialProperty, target)):
            raise RuntimeError(f"Material: {target} fehlgeschlagen")
    materials.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def make_water(ripples):
    """Durchscheinendes Wasser. Zwei Wellenmuster wandern gegeneinander, als Vorlage dient die Normal-Map von Sand."""
    path = f"{FOLDER}/M_Water"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    material = tools.create_asset("M_Water", FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    material.set_editor_property("two_sided", True)

    def add(kind, x, y, **values):
        node = materials.create_material_expression(material, kind, x, y)
        for key, value in values.items():
            node.set_editor_property(key, value)
        return node

    def connect(start, end, pin, output=""):
        if not materials.connect_material_expressions(start, output, end, pin):
            raise RuntimeError(f"Wasser: Verbindung zu {pin} fehlgeschlagen")

    def output(node, name, target):
        if not materials.connect_material_property(node, name, getattr(unreal.MaterialProperty, target)):
            raise RuntimeError(f"Wasser: {target} fehlgeschlagen")

    output(add(unreal.MaterialExpressionConstant3Vector, -300, -300, constant=unreal.LinearColor(0.012, 0.06, 0.08, 1.0)), "", "MP_BASE_COLOR")
    output(add(unreal.MaterialExpressionConstant, -300, -150, r=0.12), "", "MP_ROUGHNESS")
    output(add(unreal.MaterialExpressionConstant, -300, -50, r=0.8), "", "MP_OPACITY")
    position = add(unreal.MaterialExpressionWorldPosition, -1500, 200)
    flat = add(unreal.MaterialExpressionComponentMask, -1300, 200, r=True, g=True, b=False, a=False)
    connect(position, flat, "")
    waves = []
    for index, (size, speed_x, speed_y) in enumerate(((900.0, 0.010, 0.014), (520.0, -0.018, 0.006))):
        scaled = add(unreal.MaterialExpressionDivide, -1100, 200 + index * 250, const_b=size)
        connect(flat, scaled, "A")
        moving = add(unreal.MaterialExpressionPanner, -900, 200 + index * 250, speed_x=speed_x, speed_y=speed_y)
        connect(scaled, moving, "Coordinate")
        wave = add(unreal.MaterialExpressionTextureSample, -650, 200 + index * 250, texture=ripples, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        connect(moving, wave, "")
        waves.append(wave)
    mixed = add(unreal.MaterialExpressionLinearInterpolate, -300, 250, const_alpha=0.5)
    connect(waves[0], mixed, "A", "RGB")
    connect(waves[1], mixed, "B", "RGB")
    output(mixed, "", "MP_NORMAL")
    materials.recompile_material(material)
    assets.save_loaded_asset(material, False)


def make_wall(defaults):
    """Fuer Bauteile: gekachelt nach ihrer echten Groesse, von jeder Seite gerade. Das Muster dreht sich mit der Wand."""
    path = f"{FOLDER}/M_Wall"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    material = tools.create_asset("M_Wall", FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    def add(kind, x, y, **values):
        node = materials.create_material_expression(material, kind, x, y)
        for key, value in values.items():
            node.set_editor_property(key, value)
        return node

    def connect(start, end, pin):
        if not materials.connect_material_expressions(start, "", end, pin):
            raise RuntimeError(f"Wand: Verbindung zu {pin} fehlgeschlagen")

    place = add(unreal.MaterialExpressionTransformPosition, -1300, 0, transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    connect(add(unreal.MaterialExpressionWorldPosition, -1500, 0), place, "")
    side = add(unreal.MaterialExpressionTransform, -1300, 200, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
               transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    connect(add(unreal.MaterialExpressionVertexNormalWS, -1500, 200), side, "")
    size = add(unreal.MaterialExpressionVectorParameter, -1300, 400, parameter_name="Size", default_value=unreal.LinearColor(1, 1, 1, 1))
    pins = []
    for pin in ("P", "N", "S"):
        entry = unreal.CustomInput()
        entry.set_editor_property("input_name", pin)
        pins.append(entry)
    # Der Kasten ist im Modell 1 m gross, erst S macht daraus Zentimeter in der Welt.
    flat = add(unreal.MaterialExpressionCustom, -1000, 100, description="Seite", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT2, inputs=pins,
               code=f"float3 Q = P * S; float3 A = abs(N); float2 U = A.z > A.x && A.z > A.y ? Q.xy : (A.x > A.y ? float2(Q.y, -Q.z) : float2(Q.x, -Q.z)); return U / {WALL_SIZE};")
    for node, pin in ((place, "P"), (side, "N"), (size, "S")):
        connect(node, flat, pin)
    for parameter, suffix, y, kind, output, target in (("Color", "", -400, "SAMPLERTYPE_COLOR", "RGB", "MP_BASE_COLOR"), ("Normal", "_N", 0, "SAMPLERTYPE_NORMAL", "RGB", "MP_NORMAL"),
                                                       ("Roughness", "_R", 400, "SAMPLERTYPE_MASKS", "R", "MP_ROUGHNESS")):
        node = add(unreal.MaterialExpressionTextureSampleParameter2D, -650, y, parameter_name=parameter, texture=defaults[suffix], sampler_type=getattr(unreal.MaterialSamplerType, kind))
        connect(flat, node, "")
        if not materials.connect_material_property(node, output, getattr(unreal.MaterialProperty, target)):
            raise RuntimeError(f"Wand: {target} fehlgeschlagen")
    materials.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def make_instance(name, material, textures, prefix="MI"):
    path = f"{FOLDER}/{prefix}_{name}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    instance = tools.create_asset(f"{prefix}_{name}", FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(instance, material)
    for parameter, suffix in (("Color", ""), ("Normal", "_N"), ("Roughness", "_R")):
        materials.set_material_instance_texture_parameter_value(instance, parameter, textures[suffix])
    assets.save_loaded_asset(instance, False)


def main():
    imported = {name: {suffix: import_texture(name, suffix) for suffix in ("", "_N", "_R")} for name in sorted({*NAMES, *WALLS})}
    # Instanzen zuerst weg, sonst haelt eine alte das Material fest.
    for name, prefix in [(name, "MI") for name in NAMES] + [(name, "MW") for name in WALLS]:
        if assets.does_asset_exist(f"{FOLDER}/{prefix}_{name}"):
            assets.delete_asset(f"{FOLDER}/{prefix}_{name}")
    material = make_material(imported[NAMES[0]])
    for name in NAMES:
        make_instance(name, material, imported[name])
    try:
        make_water(imported.get("Ground_Sand", imported[NAMES[0]])["_N"])
    except Exception as error:  # Ohne M_Water nimmt das Spiel einfarbiges Wasser, daran soll der Import nicht scheitern.
        unreal.log_warning(f"OWG: Wasser fehlt: {error}")
        if assets.does_asset_exist(f"{FOLDER}/M_Water"):
            assets.delete_asset(f"{FOLDER}/M_Water")
    try:
        wall = make_wall(imported[WALLS[0]])
        for name in WALLS:
            make_instance(name, wall, imported[name], "MW")
    except Exception as error:  # Dann bleiben die Bauteile einfarbig.
        unreal.log_warning(f"OWG: Waende fehlen: {error}")
        for name in WALLS:
            if assets.does_asset_exist(f"{FOLDER}/MW_{name}"):
                assets.delete_asset(f"{FOLDER}/MW_{name}")
    with open(os.environ["OWG_RESULT"], "w", encoding="utf-8") as result:
        result.write("ok\n")
    unreal.log(f"OWG: {len(NAMES)} Boeden und {len(WALLS)} Oberflaechen angelegt")


try:
    main()
except Exception as error:  # Der Editor soll den Grund ins Protokoll schreiben und nicht haengen bleiben.
    unreal.log_error(f"OWG: {error}")
    sys.exit(1)
