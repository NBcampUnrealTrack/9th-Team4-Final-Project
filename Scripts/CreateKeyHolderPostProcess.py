"""언리얼 에디터에서 실행. 열쇠 전용 머티리얼을 만들고 큐 기본값에 연결한다."""
import unreal


FOLDER = "/Game/ProjectNF/Dev/GAS/Cue"
MATERIAL = FOLDER + "/M_NF_KeyHolderPostProcess"
INSTANCE = FOLDER + "/MI_NF_KeyHolderPostProcess"
CUE = FOLDER + "/BP_NFGC_KeyHolder"
PROPERTY = "key_holder_post_process_material"
LIB = unreal.MaterialEditingLibrary
ASSETS = unreal.EditorAssetLibrary

# 중심 픽셀에서만 가림을 판정한다. 이웃에서는 몸의 실루엣만 검사한다.
MASK = """
if (EffectEnabled < 0.5 || abs(Stencil.r - KeyHolderStencil) >= 0.5 ||
    CustomDepth.r <= SceneDepth.r + max(0.0, DepthBias))
    return 0.0;
float2 uv = GetDefaultSceneTextureUV(Parameters, PPI_CustomStencil);
float2 stepUV = GetSceneTextureViewSize(PPI_CustomStencil).zw * clamp(round(OutlineWidth), 1.0, 4.0);
const float2 offsets[4] = {float2(1,0), float2(-1,0), float2(0,1), float2(0,-1)};
[unroll] for (int i = 0; i < 4; ++i)
{
    float2 p = ClampSceneTextureUV(uv + offsets[i] * stepUV, PPI_CustomStencil);
    if (abs(SceneTextureLookup(p, PPI_CustomStencil, false).r - KeyHolderStencil) >= 0.5)
        return 1.0;
}
return 0.0;
"""


def create(path, cls, factory):
    folder, name = path.rsplit("/", 1)
    result = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, cls, factory)
    if not result:
        raise RuntimeError("에셋 생성 실패 " + path)
    return result


def save(asset):
    if not ASSETS.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("저장 실패 " + asset.get_path_name())


def connect(source, output, target, pin):
    if not LIB.connect_material_expressions(source, output, target, pin):
        raise RuntimeError("머티리얼 핀 연결 실패 " + str(pin))


def get_material():
    if ASSETS.does_asset_exist(MATERIAL):
        mat = unreal.load_asset(MATERIAL)
        if isinstance(mat, unreal.Material) and mat.get_editor_property("material_domain") == unreal.MaterialDomain.MD_POST_PROCESS:
            output = LIB.get_material_property_input_node(mat, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
            if isinstance(output, unreal.MaterialExpressionLinearInterpolate):
                inputs = LIB.get_inputs_for_material_expression(mat, output)
                if any(isinstance(item, unreal.MaterialExpressionCustom) and
                       item.get_editor_property("code").strip() == MASK.strip() for item in inputs):
                    return mat
        raise RuntimeError("같은 경로의 기존 머티리얼을 확인하세요 " + MATERIAL)

    mat = create(MATERIAL, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    mat.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
    mat.set_editor_property("blendable_priority", 101)

    def node(cls, x, y):
        return LIB.create_material_expression(mat, cls, x, y)

    mask = node(unreal.MaterialExpressionCustom, 0, 200)
    mask.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    mask.set_editor_property("code", MASK)
    sources = []
    for name, texture in [
        ("Stencil", unreal.SceneTextureId.PPI_CUSTOM_STENCIL),
        ("CustomDepth", unreal.SceneTextureId.PPI_CUSTOM_DEPTH),
        ("SceneDepth", unreal.SceneTextureId.PPI_SCENE_DEPTH),
    ]:
        expr = node(unreal.MaterialExpressionSceneTexture, -600, len(sources) * 130)
        expr.set_editor_property("scene_texture_id", texture)
        sources.append((name, expr, "Color"))
    for name, default in [("KeyHolderStencil", 207.0), ("EffectEnabled", 0.0),
                          ("DepthBias", 1.0), ("OutlineWidth", 2.0)]:
        expr = node(unreal.MaterialExpressionScalarParameter, -600, len(sources) * 130)
        expr.set_editor_property("parameter_name", name)
        expr.set_editor_property("default_value", default)
        sources.append((name, expr, ""))
    pins = []
    for name, _, _ in sources:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    mask.set_editor_property("inputs", pins)
    for name, expr, output in sources:
        connect(expr, output, mask, name)

    scene = node(unreal.MaterialExpressionSceneTexture, -600, -350)
    scene.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    rgb = node(unreal.MaterialExpressionComponentMask, -300, -350)
    for channel in ("r", "g", "b", "a"):
        rgb.set_editor_property(channel, channel != "a")
    connect(scene, "Color", rgb, "")
    color = node(unreal.MaterialExpressionVectorParameter, 0, -150)
    color.set_editor_property("parameter_name", "OutlineColor")
    color.set_editor_property("default_value", unreal.LinearColor(0.0, 0.85, 0.85, 1.0))
    result = node(unreal.MaterialExpressionLinearInterpolate, 300, 0)
    connect(rgb, "", result, "A")
    connect(color, "RGB", result, "B")
    connect(mask, "", result, "Alpha")
    front = node(unreal.MaterialExpressionSubstratePostProcess, 550, 0)
    connect(result, "", front, LIB.get_material_expression_input_names(front)[0])
    for expr, prop in [(result, unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                       (front, unreal.MaterialProperty.MP_FRONT_MATERIAL)]:
        if not LIB.connect_material_property(expr, "", prop):
            raise RuntimeError("머티리얼 출력 연결 실패 " + str(prop))
    LIB.recompile_material(mat)
    save(mat)
    return mat


def main():
    bp = unreal.load_asset(CUE)
    cls = ASSETS.load_blueprint_class(CUE)
    if not bp or not cls:
        raise RuntimeError("열쇠 큐를 불러오지 못했습니다 " + CUE)
    defaults = unreal.get_default_object(cls)
    previous = defaults.get_editor_property(PROPERTY)
    if previous and previous.get_path_name().split(".")[0] != INSTANCE:
        raise RuntimeError("큐에 다른 후처리 머티리얼이 지정되어 있습니다 " + previous.get_path_name())
    mat = get_material()
    if ASSETS.does_asset_exist(INSTANCE):
        mi = unreal.load_asset(INSTANCE)
        if not isinstance(mi, unreal.MaterialInstanceConstant) or mi.get_editor_property("parent") != mat:
            raise RuntimeError("기존 인스턴스의 부모를 확인하세요 " + INSTANCE)
    else:
        mi = create(INSTANCE, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        LIB.set_material_instance_parent(mi, mat)
        LIB.update_material_instance(mi)
        save(mi)
    if previous != mi:
        bp.modify()
        defaults.modify()
        defaults.set_editor_property(PROPERTY, mi)
        if defaults.get_editor_property(PROPERTY) != mi:
            raise RuntimeError("큐 기본값 연결 실패")
        save(bp)
    unreal.log("열쇠 후처리 머티리얼 연결 완료 " + INSTANCE)


if __name__ == "__main__":
    main()
