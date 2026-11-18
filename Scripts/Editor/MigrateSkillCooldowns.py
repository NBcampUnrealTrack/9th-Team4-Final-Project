"""Unreal Python: default lists DAs only; append --apply to import and save eligible DAs.

Requires the updated native classes to be available in the editor. Does not build,
delete GEs, clear GA overrides, or save unrelated dirty assets.
"""
import sys
import unreal


def migrate_skill_cooldowns(apply=False):
    library = unreal.EditorAssetLibrary
    root = "/Game/ProjectNF/Dev/GamePlay/Combat/Skill"
    changed = []
    for path in sorted(library.list_assets(root, recursive=True, include_folder=False)):
        data = library.load_asset(path)
        if not isinstance(data, unreal.NF_SkillDataAsset):
            continue
        if data.get_editor_property("use_shared_cooldown"):
            continue
        if not data.get_editor_property("ability_class"):
            continue
        if not apply:
            unreal.log("[SkillCooldown PREVIEW] {} (eligibility is checked on import)".format(path))
            continue
        data.import_legacy_cooldown()
        if data.get_editor_property("use_shared_cooldown"):
            if not library.save_loaded_asset(data, only_if_is_dirty=True):
                raise RuntimeError("Cooldown DA save failed: " + path)
            changed.append(path)
            unreal.log("[SkillCooldown SAVED] {}".format(path))
    unreal.log("[SkillCooldown] {} DA saved. No GE assets deleted.".format(len(changed)))
    return changed


if __name__ == "__main__":
    migrate_skill_cooldowns(apply="--apply" in sys.argv)
