"""Run in Unreal's Python console. Reads GE assets/referencers; never deletes or saves assets."""
import json
import os
import unreal


def audit_skill_gameplay_effects():
    library = unreal.EditorAssetLibrary
    root = "/Game/ProjectNF/Dev/GAS/Effects/GE/Skills"
    rows = []
    for path in sorted(library.list_assets(root, recursive=True, include_folder=False)):
        asset = library.load_asset(path)
        if isinstance(asset, unreal.ObjectRedirector):
            rows.append({"asset": path, "status": "redirector_keep_until_references_are_fixed"})
            continue
        effect_class = library.load_blueprint_class(path)
        if not effect_class:
            rows.append({"asset": path, "status": "class_not_loaded_manual_check_required"})
            continue
        defaults = unreal.get_default_object(effect_class)
        if not isinstance(defaults, unreal.GameplayEffect):
            continue
        referencers = sorted(library.find_package_referencers_for_asset(path, load_assets_to_confirm=True))
        rows.append({
            "asset": path,
            "class": effect_class.get_path_name(),
            "duration_policy": str(defaults.get_editor_property("duration_policy")),
            "referencers": referencers,
            "status": "referenced" if referencers else "candidate_only_check_native_soft_and_runtime_references",
        })
    output_dir = os.path.join(unreal.Paths.project_saved_dir(), "Reports")
    os.makedirs(output_dir, exist_ok=True)
    output_path = os.path.abspath(os.path.join(output_dir, "SkillGameplayEffectsAudit.json"))
    with open(output_path, "w", encoding="utf-8") as report:
        json.dump(rows, report, ensure_ascii=False, indent=2)
    unreal.log("[SkillGE Audit] {} assets checked. Report: {}. No assets changed.".format(len(rows), output_path))


audit_skill_gameplay_effects()
