"""Puts the actor of the living world into the open level, so its values can be set in the details and are saved with the level."""
import unreal

_CLASS = '/Script/BcsLivingWorld.BcsLivingWorldActor'


def find_or_place():
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    kind = unreal.load_class(None, _CLASS)
    known = [actor for actor in actors.get_all_level_actors() if actor and actor.get_class() == kind]
    if known:
        actor = known[0]
    else:
        with unreal.ScopedEditorTransaction('Lebendige Welt ins Level setzen'):
            actor = actors.spawn_actor_from_class(kind, unreal.Vector(0.0, 0.0, 0.0))
        if not actor:
            unreal.log_error('BCS Living World: the actor could not be placed in this level.')
            return None
        actor.set_actor_label('Lebendige Welt')
        unreal.log('BCS Living World: placed in the level. Save the level to keep its values.')
    actors.set_selected_level_actors([actor])
    return actor
