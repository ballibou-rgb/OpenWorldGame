"""Laeuft im Unreal-Editor ohne Fenster, gestartet von Scripts/import-nature.sh. Legt aus Tools/models/natur in /Game/OWG/Nature
und, falls vorhanden, aus Tools/models/bauteile in /Game/OWG/Props an:
je Modell SM_<Name> mit drei Stufen, je Material eine Instanz MI_<Name>, dazu M_Solid und M_Leaf.
"""
import json
import os
import sys

import unreal

MODELS = os.environ["OWG_MODELS"]
SOURCE = FOLDER = TEMP = ""  # setzt import_set

tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary


def import_file(path, folder, name):
    task = unreal.AssetImportTask()
    for key, value in {"filename": path, "destination_path": folder, "destination_name": name, "automated": True, "replace_existing": True, "save": False}.items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])


def import_texture(name, suffix):
    import_file(os.path.join(SOURCE, f"{name}_{suffix}.jpg"), FOLDER, f"T_{name}_{suffix}")
    texture = assets.load_asset(f"{FOLDER}/T_{name}_{suffix}")
    if not texture:
        raise RuntimeError(f"Bild fehlt: {name}_{suffix}")
    if suffix != "C":
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if suffix == "N" else unreal.TextureCompressionSettings.TC_MASKS)
    assets.save_loaded_asset(texture, False)
    return texture


def make_material(name, leaf, defaults):
    path = f"{FOLDER}/{name}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    material = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    def add(kind, x, y, **values):
        node = materials.create_material_expression(material, kind, x, y)
        for key, value in values.items():
            node.set_editor_property(key, value)
        return node

    def connect(start, end, pin, output=""):
        if not materials.connect_material_expressions(start, output, end, pin):
            raise RuntimeError(f"{name}: Verbindung zu {pin} fehlgeschlagen")

    def output(node, pin, target):
        if not materials.connect_material_property(node, pin, getattr(unreal.MaterialProperty, target)):
            raise RuntimeError(f"{name}: {target} fehlgeschlagen")

    def sample(parameter, suffix, y):
        kind = {"C": "SAMPLERTYPE_COLOR", "N": "SAMPLERTYPE_NORMAL", "R": "SAMPLERTYPE_MASKS", "A": "SAMPLERTYPE_MASKS"}[suffix]
        return add(unreal.MaterialExpressionTextureSampleParameter2D, -900, y, parameter_name=parameter, texture=defaults[suffix], sampler_type=getattr(unreal.MaterialSamplerType, kind))

    # Tint faerbt Erze und gleicht dunkle Scans aus.
    tint = add(unreal.MaterialExpressionVectorParameter, -900, -500, parameter_name="Tint", default_value=unreal.LinearColor(1.4, 1.4, 1.4, 1.0) if leaf else unreal.LinearColor(1, 1, 1, 1))
    color = add(unreal.MaterialExpressionMultiply, -500, -300)
    connect(sample("Color", "C", -300), color, "A", "RGB")
    connect(tint, color, "B")
    output(color, "", "MP_BASE_COLOR")
    output(sample("Normal", "N", 0), "RGB", "MP_NORMAL")
    surface = sample("Roughness", "R", 300)
    output(surface, "R", "MP_ROUGHNESS")
    if not leaf:
        # Nur bei den Bauteilen steht im gruenen Kanal, was Metall ist.
        amount = add(unreal.MaterialExpressionScalarParameter, -900, 600, parameter_name="MetalAmount", default_value=0.0)
        metal = add(unreal.MaterialExpressionMultiply, -500, 500)
        connect(surface, metal, "A", "G")
        connect(amount, metal, "B")
        output(metal, "", "MP_METALLIC")
    if leaf:
        material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        material.set_editor_property("two_sided", True)
        material.set_editor_property("opacity_mask_clip_value", 0.35)
        output(sample("Opacity", "A", 600), "R", "MP_OPACITY_MASK")
        try:
            # Licht scheint durch die Blaetter.
            material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
            glow = add(unreal.MaterialExpressionMultiply, -300, 700, const_b=0.6)
            connect(color, glow, "A")
            output(glow, "", "MP_SUBSURFACE_COLOR")
            # Leichter Wind: Zweige schwingen um wenige Zentimeter.
            place = add(unreal.MaterialExpressionWorldPosition, -1300, 950)
            time = add(unreal.MaterialExpressionTime, -1300, 1100)
            wind = add(unreal.MaterialExpressionCustom, -900, 1000, code="return float3(sin(T * 1.6 + P.x * 0.006 + P.z * 0.01), cos(T * 1.2 + P.y * 0.007 + P.z * 0.01), 0.35 * sin(T * 2.1 + P.x * 0.01)) * 2.2;",
                       output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="Wind")
            pins = []
            for pin in ("T", "P"):
                entry = unreal.CustomInput()
                entry.set_editor_property("input_name", pin)
                pins.append(entry)
            wind.set_editor_property("inputs", pins)
            connect(time, wind, "T")
            connect(place, wind, "P")
            output(wind, "", "MP_WORLD_POSITION_OFFSET")
        except Exception as error:  # Schoen, aber nicht noetig
            unreal.log_warning(f"OWG: {name} ohne Wind oder Durchlicht: {error}")
    materials.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def make_instance(name, parent, textures, metal):
    path = f"{FOLDER}/MI_{name}"
    instance = tools.create_asset(f"MI_{name}", FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(instance, parent)
    for parameter, suffix in (("Color", "C"), ("Normal", "N"), ("Roughness", "R"), ("Opacity", "A")):
        if suffix in textures:
            materials.set_material_instance_texture_parameter_value(instance, parameter, textures[suffix])
    if metal:
        materials.set_material_instance_scalar_parameter_value(instance, "MetalAmount", 1.0)
    assets.save_loaded_asset(instance, False)
    return assets.load_asset(path)


def import_mesh(model, level):
    """Der Import legt neben dem Netz auch leere Materialien an, deshalb kommt alles erst in einen Hilfsordner."""
    folder = f"{TEMP}/{model}_{level}"
    import_file(os.path.join(SOURCE, f"{model}_LOD{level}.glb"), folder, f"{model}_LOD{level}")
    for path in assets.list_assets(folder, recursive=True):
        asset = assets.load_asset(path)
        if isinstance(asset, unreal.StaticMesh):
            return asset
    raise RuntimeError(f"{model}_LOD{level}.glb ergab kein Netz")


def make_model(entry, instances):
    model = entry["name"]
    path = f"{FOLDER}/SM_{model}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    levels = [import_mesh(model, level) for level in range(3)]
    mesh = assets.duplicate_asset(levels[0].get_path_name().split(".")[0], path)
    try:
        editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        for level in (1, 2):
            if editor.set_lod_from_static_mesh(mesh, level, levels[level], 0, True) < 0:
                raise RuntimeError(f"Stufe {level} abgelehnt")
        editor.set_lod_screen_sizes(mesh, [1.0, 0.35, 0.12])
        editor.remove_collisions(mesh)
    except Exception as error:  # Ohne Stufen laeuft es auch, nur langsamer.
        unreal.log_warning(f"OWG: {model} ohne Entfernungsstufen: {error}")
    order = [m["name"] for m in entry["materials"]]
    for index, slot in enumerate(mesh.get_editor_property("static_materials")):
        name = order[min(index, len(order) - 1)]
        for field in ("material_slot_name", "imported_material_slot_name"):
            try:
                found = str(slot.get_editor_property(field))
                name = found if found in instances else name
            except Exception:
                pass  # Dann zaehlt die Reihenfolge, sie ist beim Import dieselbe.
        mesh.set_material(index, instances[name])
    assets.save_loaded_asset(mesh, False)


def import_set(name, folder):
    """Liefert, wie viele Modelle es gibt und welche nicht gelungen sind."""
    global SOURCE, FOLDER, TEMP
    SOURCE, FOLDER, TEMP = os.path.join(MODELS, name), folder, folder + "/Import"
    path = os.path.join(SOURCE, f"{name}.json")
    if not os.path.exists(path):
        return 0, []
    with open(path, encoding="utf-8") as file:
        models = json.load(file)
    metal = {m["name"] for entry in models for m in entry["materials"] if m.get("metal")}
    leaf = {m["name"]: m["leaf"] for entry in models for m in entry["materials"]}
    if assets.does_directory_exist(FOLDER):
        assets.delete_directory(FOLDER)
    textures = {name: {suffix: import_texture(name, suffix) for suffix in ("CNRA" if leaf[name] else "CNR")} for name in leaf}
    parents = {kind: make_material("M_Leaf" if kind else "M_Solid", kind, textures[next(n for n in leaf if leaf[n] == kind)]) for kind in set(leaf.values())}
    instances = {name: make_instance(name, parents[leaf[name]], textures[name], name in metal) for name in leaf}
    failed = []
    for entry in models:
        try:
            make_model(entry, instances)
            unreal.log(f"OWG: {entry['name']}")
        except Exception as error:
            failed.append(entry["name"])
            unreal.log_error(f"OWG: {entry['name']}: {error}")
    if assets.does_directory_exist(TEMP):
        assets.delete_directory(TEMP)
    return len(models), failed


def main():
    counts = [import_set("natur", "/Game/OWG/Nature"), import_set("bauteile", "/Game/OWG/Props")]
    total, failed = sum(count for count, _ in counts), [name for _, names in counts for name in names]
    if len(failed) == total:
        raise RuntimeError("Kein einziges Modell liess sich importieren")
    with open(os.environ["OWG_RESULT"], "w", encoding="utf-8") as result:
        result.write(f"{total - len(failed)} von {total} Modellen" + (f", es fehlen: {', '.join(failed)}" if failed else "") + "\n")


try:
    main()
except Exception as error:  # Der Editor soll den Grund ins Protokoll schreiben und nicht haengen bleiben.
    unreal.log_error(f"OWG: {error}")
    sys.exit(1)
