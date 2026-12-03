"""Creates /Game/ArtBenchmark/M_Card, the unlit translucent card material (RENDERING_ARCHITECTURE.md 5a).

Parameters:
  Card  (texture)  the card art; runtime textures are sRGB colour textures.
  Tint  (vector)   multiplies the art; alpha multiplies opacity.
  Frame (vector)   UV = TexCoord * Frame.rg + Frame.ba. (1,1,0,0) shows the whole texture,
                   (1/3,1,k/3,0) shows frame k of a three-frame strip, (-1,1,1,0) mirrors it.

Run headless from the repo root (the editor target must be built first):
  & "D:\\Epic Games\\UE_5.8\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe" "$PWD\\unreal\\Gearbound.uproject" -run=pythonscript "-script=$PWD\\unreal\\Tools\\ArtBenchmark\\create_card_material.py" -unattended -nosplash -nullrhi
"""

import unreal

FOLDER = "/Game/ArtBenchmark"
NAME = "M_Card"
PATH = f"{FOLDER}/{NAME}"

mel = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary

if assets.does_asset_exist(PATH):
    assets.delete_asset(PATH)

material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property("two_sided", True)


def expression(cls, x, y):
    return mel.create_material_expression(material, cls, x, y)


def append(source, a_output, b_output, x, y):
    """Two channels of a vector parameter as a float2 (its default output is RGB only)."""
    node = expression(unreal.MaterialExpressionAppendVector, x, y)
    mel.connect_material_expressions(source, a_output, node, "A")
    mel.connect_material_expressions(source, b_output, node, "B")
    return node


coords = expression(unreal.MaterialExpressionTextureCoordinate, -1400, 0)
frame = expression(unreal.MaterialExpressionVectorParameter, -1400, 200)
frame.set_editor_property("parameter_name", "Frame")
frame.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 0.0, 0.0))
frame_scale = append(frame, "R", "G", -1150, 150)
frame_offset = append(frame, "B", "A", -1150, 300)
scaled = expression(unreal.MaterialExpressionMultiply, -950, 50)
mel.connect_material_expressions(coords, "", scaled, "A")
mel.connect_material_expressions(frame_scale, "", scaled, "B")
uv = expression(unreal.MaterialExpressionAdd, -800, 100)
mel.connect_material_expressions(scaled, "", uv, "A")
mel.connect_material_expressions(frame_offset, "", uv, "B")

card = expression(unreal.MaterialExpressionTextureSampleParameter2D, -600, 0)
card.set_editor_property("parameter_name", "Card")
card.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"))
card.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
mel.connect_material_expressions(uv, "", card, "UVs")

tint = expression(unreal.MaterialExpressionVectorParameter, -600, 300)
tint.set_editor_property("parameter_name", "Tint")
tint.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))

color = expression(unreal.MaterialExpressionMultiply, -150, 0)
mel.connect_material_expressions(card, "RGB", color, "A")
mel.connect_material_expressions(tint, "", color, "B")
opacity = expression(unreal.MaterialExpressionMultiply, -150, 200)
mel.connect_material_expressions(card, "A", opacity, "A")
mel.connect_material_expressions(tint, "A", opacity, "B")

mel.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)

mel.recompile_material(material)
if not assets.save_asset(PATH, only_if_is_dirty=False):
    raise RuntimeError(f"Could not save {PATH}")
unreal.log(f"Gearbound: created {PATH}")
