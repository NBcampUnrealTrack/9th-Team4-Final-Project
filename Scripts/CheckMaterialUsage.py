# -*- coding: utf-8 -*-
"""
패키징하면 머티리얼이 기본 머티리얼(회색 격자)로 바뀌는 문제를 미리 찾는다.

에디터는 머티리얼이 새로운 용도(Nanite 메시, 인스턴스 메시 등)에 쓰이면 Usage 플래그를 메모리에서만 켜고
셰이더를 즉석에서 만든다. 저장하지 않으면 파일에는 플래그가 꺼진 채 남고, 쿠킹은 파일 기준으로 셰이더를 만들기
때문에 패키징 빌드에서는 그 용도의 셰이더가 없어 기본 머티리얼로 대체된다.

이 스크립트는 레벨에 배치된 모든 메시 컴포넌트를 돌며 "이 컴포넌트가 요구하는 플래그"와
"베이스 머티리얼 파일에 저장된 플래그"를 비교한다. (에디터 자동 설정의 영향을 받지 않도록 파일 값을 읽은 직후 검사한다.)

실행: Scripts/CheckMaterialUsage.ps1  (수정까지: -Fix)
환경 변수:
  NF_MATUSAGE_MAPS   검사할 맵 경로(세미콜론 구분)
  NF_MATUSAGE_OUT    결과 파일 경로
  NF_MATUSAGE_FIX    1이면 빠진 플래그를 켜고 저장
"""
import os
import unreal

MAPS = [m for m in os.environ.get(
    "NF_MATUSAGE_MAPS",
    "/Game/ProjectNF/Dev/Level/MainLevel/MainLevel;/Game/ProjectNF/Dev/Level/LevelInstance/MainLevel/MainLevel_Instance",
).split(";") if m]
OUT = os.environ.get("NF_MATUSAGE_OUT", os.path.join(unreal.Paths.project_saved_dir(), "MaterialUsageReport.txt"))
FIX = os.environ.get("NF_MATUSAGE_FIX", "0") == "1"

U = unreal.MaterialUsage
FLAG = {
    "Nanite": ("used_with_nanite", U.MATUSAGE_NANITE),
    "InstancedStaticMeshes": ("used_with_instanced_static_meshes", U.MATUSAGE_INSTANCED_STATIC_MESHES),
    "SplineMesh": ("used_with_spline_meshes", U.MATUSAGE_SPLINE_MESH),
    "SkeletalMesh": ("used_with_skeletal_mesh", U.MATUSAGE_SKELETAL_MESH),
}

# 베이스 머티리얼 경로 -> {"mat": Material, "need": set, "saved": {flag: bool}, "users": set}
report = {}
null_slots = []
checked_components = 0


def saved_flags(mat):
    # 머티리얼을 처음 볼 때(에디터가 플래그를 자동으로 켜기 전) 파일에 저장된 값을 기록한다.
    return {k: bool(mat.get_editor_property(prop)) for k, (prop, _) in FLAG.items()}


def record(mat_iface, needs, user):
    if mat_iface is None:
        return
    base = mat_iface.get_base_material()
    if base is None:
        return
    path = base.get_path_name().split(".")[0]
    entry = report.get(path)
    if entry is None:
        entry = {"mat": base, "need": set(), "saved": saved_flags(base), "users": set(), "domain": str(base.get_editor_property("material_domain"))}
        report[path] = entry
    entry["need"].update(needs)
    if len(entry["users"]) < 5:
        entry["users"].add(user)


def mesh_is_nanite(mesh):
    try:
        return bool(mesh.get_editor_property("nanite_settings").get_editor_property("enabled"))
    except Exception:
        return False


def scan_component(comp, owner_label):
    global checked_components
    needs = set()
    if isinstance(comp, unreal.StaticMeshComponent):
        mesh = comp.get_editor_property("static_mesh")
        if mesh is None:
            return
        if mesh_is_nanite(mesh):
            needs.add("Nanite")
        if isinstance(comp, unreal.InstancedStaticMeshComponent):
            if isinstance(comp, unreal.InstancedStaticMeshComponent) and comp.get_instance_count() == 0:
                return
            needs.add("InstancedStaticMeshes")
        if isinstance(comp, unreal.SplineMeshComponent):
            needs.add("SplineMesh")
    elif isinstance(comp, unreal.SkeletalMeshComponent):
        needs.add("SkeletalMesh")
    else:
        return

    checked_components += 1
    user = "%s / %s" % (owner_label, comp.get_name())
    for i in range(comp.get_num_materials()):
        m = comp.get_material(i)
        if m is None:
            if len(null_slots) < 50:
                null_slots.append("%s  slot %d" % (user, i))
            continue
        record(m, needs, user)


def scan_actor(actor):
    label = actor.get_actor_label() if hasattr(actor, "get_actor_label") else actor.get_name()
    for comp in actor.get_components_by_class(unreal.PrimitiveComponent):
        scan_component(comp, label)


def scan_blueprint_components(bp_class_path, label):
    # 패킹된 레벨 BP 등 BP 기본 컴포넌트를 검사한다.
    cls = unreal.load_class(None, bp_class_path)
    if cls is None:
        return
    cdo = unreal.get_default_object(cls)
    for comp in cdo.get_components_by_class(unreal.PrimitiveComponent):
        scan_component(comp, label)


subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
loaded_maps = []
for map_path in MAPS:
    if not subsystem.load_level(map_path):
        loaded_maps.append("FAIL " + map_path)
        continue
    actors = actor_subsystem.get_all_level_actors()
    loaded_maps.append("%s (actors %d)" % (map_path, len(actors)))
    for a in actors:
        scan_actor(a)

# 맵을 불러오는 동안 컴포넌트가 등록되면 에디터가 빠진 플래그를 메모리에서 자동으로 켜고 머티리얼을 "수정됨"으로 표시한다.
# 그래서 지금 읽은 플래그 값보다 "수정됨(dirty) 상태인지"가 파일에 플래그가 없었다는 확실한 증거다.
dirty = set(p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages())

problems = []
for path, e in sorted(report.items()):
    if "SURFACE" not in e["domain"].upper():
        continue
    missing = sorted(n for n in e["need"] if not e["saved"].get(n, False))
    auto_set = path in dirty
    if missing or auto_set:
        problems.append((path, missing, auto_set, e))

fixed = []
if FIX:
    for path, missing, auto_set, e in problems:
        mat = e["mat"]
        for n in missing:
            unreal.MaterialEditingLibrary.set_material_usage(mat, FLAG[n][1])
        # 에디터가 자동으로 켠 플래그(dirty)는 저장만 하면 파일에 남는다.
        for n in e["need"]:
            unreal.MaterialEditingLibrary.set_material_usage(mat, FLAG[n][1])
        ok = unreal.EditorAssetLibrary.save_loaded_asset(mat, False)
        fixed.append("%s  -> %s  saved=%s" % (path, ", ".join(sorted(e["need"])), ok))

lines = []
lines.append("=== 머티리얼 Usage 플래그 점검 ===")
lines.extend("맵: " + m for m in loaded_maps)
lines.append("검사한 메시 컴포넌트: %d / 베이스 머티리얼: %d" % (checked_components, len(report)))
lines.append("플래그가 빠진 베이스 머티리얼: %d" % len(problems))
lines.append("")
for path, missing, auto_set, e in problems:
    where = "엔진/플러그인" if not path.startswith("/Game/") else ("Resource(git 제외)" if "/Resource/" in path else "git 관리")
    lines.append("[누락] %s  (%s)" % (path, where))
    lines.append("       이 레벨에서 필요한 플래그: %s" % ", ".join(sorted(e["need"])))
    if missing:
        lines.append("       꺼져 있는 플래그: %s" % ", ".join(missing))
    if auto_set:
        lines.append("       에디터가 불러오면서 자동으로 켬 -> 파일에는 없음(쿠킹 시 빠짐)")
    for u in sorted(e["users"]):
        lines.append("       사용처: %s" % u)
if null_slots:
    lines.append("")
    lines.append("머티리얼이 비어 있는 슬롯(%d+):" % len(null_slots))
    lines.extend("  " + s for s in null_slots)
if FIX:
    lines.append("")
    lines.append("=== 수정 결과 ===")
    lines.extend(fixed if fixed else ["(수정할 항목 없음)"])

with open(OUT, "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
unreal.log("MaterialUsage report: " + OUT)
