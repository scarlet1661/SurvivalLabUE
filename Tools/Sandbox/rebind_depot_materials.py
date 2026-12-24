"""Run in the open DepotRange editor after repacking sample assemblies.

Restore only known Fab overrides. Does not load, rebuild or save a level.
"""
import unreal as u


def rebind():
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    if not world or world.get_path_name().split('.')[0] != '/Game/Sandbox/Maps/L_DepotRange':
        raise RuntimeError('Open /Game/Sandbox/Maps/L_DepotRange first.')
    local = '/Game/Sandbox/Range/Finishes/IndoorNanite/'
    masters = {'/Fab/Materials/VT/M_MS_Base_VT', '/Fab/Materials/VT/M_MS_Srf_VT'}
    copies = {}
    count = 0
    actors = u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
    with u.ScopedEditorTransaction('Restore DepotRange sample material overrides'):
        for actor in actors:
            for comp in actor.get_components_by_class(u.StaticMeshComponent):
                for i, mat in enumerate(comp.get_materials()):
                    if not mat or not mat.get_path_name().startswith('/Game/DerelictCorridor/'):
                        continue
                    if mat.get_base_material().get_path_name().split('.')[0] not in masters:
                        continue
                    name = mat.get_name()
                    if name not in copies:
                        path = local + name
                        copies[name] = u.load_asset(path) if u.EditorAssetLibrary.does_asset_exist(path) else None
                    if copies[name]:
                        comp.modify()
                        comp.set_material(i, copies[name])
                        count += 1
    u.log(f'DepotRange restored {count} material slots. Review before saving.')


rebind()
