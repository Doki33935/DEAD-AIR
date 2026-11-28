"""Import the supplied deck maps onto the UVs of the existing meshes in UE 5.0.3."""
from pathlib import Path

import unreal as u


def texture(tools, source, destination, name, is_color):
    asset = u.EditorAssetLibrary
    path = f'{destination}/{name}'
    if not asset.does_asset_exist(path):
        task = u.AssetImportTask()
        task.filename = str(source)
        task.destination_path = destination
        task.destination_name = name
        task.automated = True
        tools.import_asset_tasks([task])
    result = asset.load_asset(path)
    assert result, path
    result.set_editor_property('srgb', is_color)
    result.set_editor_property('compression_settings', u.TextureCompressionSettings.TC_DEFAULT
                               if is_color else u.TextureCompressionSettings.TC_MASKS)
    result.set_editor_property('compression_no_alpha', True)
    assert asset.save_loaded_asset(result)
    return result


def deck_material(tools, destination, name, base, roughness, metallic):
    asset = u.EditorAssetLibrary
    graph = u.MaterialEditingLibrary
    path = f'{destination}/{name}'
    material = (asset.load_asset(path) if asset.does_asset_exist(path) else
                tools.create_asset(name, destination, u.Material, u.MaterialFactoryNew()))
    assert material, path
    graph.delete_all_material_expressions(material)

    color = graph.create_material_expression(material, u.MaterialExpressionTextureSample, -360, 0)
    color.texture = base
    color.sampler_type = u.MaterialSamplerType.SAMPLERTYPE_COLOR
    assert graph.connect_material_property(color, 'RGB', u.MaterialProperty.MP_BASE_COLOR)

    metal = graph.create_material_expression(material, u.MaterialExpressionConstant, -360, 290)
    metal.r = metallic
    assert graph.connect_material_property(metal, '', u.MaterialProperty.MP_METALLIC)

    if isinstance(roughness, u.Texture2D):
        sample = graph.create_material_expression(material, u.MaterialExpressionTextureSample, -620, 340)
        sample.texture = roughness
        sample.sampler_type = u.MaterialSamplerType.SAMPLERTYPE_MASKS
        assert graph.connect_material_property(sample, 'R', u.MaterialProperty.MP_ROUGHNESS)
    else:
        constant = graph.create_material_expression(material, u.MaterialExpressionConstant, -360, 400)
        constant.r = roughness
        assert graph.connect_material_property(constant, '', u.MaterialProperty.MP_ROUGHNESS)

    graph.recompile_material(material)
    assert asset.save_loaded_asset(material)


def build():
    source = Path(u.Paths.project_dir()).parent / 'Tools/StationIntegration/SourceArt/TapeDeckFinish'
    destination = '/Game/StationIntegration/Art/TapeDeck/Finish'
    tools = u.AssetToolsHelpers.get_asset_tools()
    body = texture(tools, source / 'Body_BaseColor.png', destination, 'T_DeckBody_BaseColor', True)
    keys = texture(tools, source / 'Keys_BaseColor.png', destination, 'T_DeckKeys_BaseColor', True)
    grille = texture(tools, source / 'Grille_BaseColor.png', destination, 'T_DeckGrille_BaseColor', True)
    grille_rough = texture(tools, source / 'Grille_Roughness.png', destination, 'T_DeckGrille_Roughness', False)

    deck_material(tools, destination, 'M_DeckBodyTextured', body, 0.68, 0.0)
    deck_material(tools, destination, 'M_DeckKeysTextured', keys, 0.63, 0.0)
    deck_material(tools, destination, 'M_DeckGrilleTextured', grille, grille_rough, 0.3)
    u.log('DECK TEXTURES COMPLETE')


build()
