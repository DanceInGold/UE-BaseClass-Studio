"""BCS Gebäude-Bausatz: build modules for houses, see whole houses at once, find mistakes and hand the kit over to Unreal."""
import struct

import bpy
from bpy.props import BoolProperty, CollectionProperty, EnumProperty, FloatProperty, IntProperty, PointerProperty, StringProperty
from mathutils import Matrix, Vector

from . import checks, example, export, houses, layout, library, preview, scene, studio

ICONS = {checks.ERROR: 'CANCEL', checks.WARNING: 'ERROR', checks.HINT: 'INFO'}
_waiting = False


def _items(entries):
    return [(entry['id'], entry['label'], entry.get('text', '')) for entry in entries]


SLOT_ITEMS = [('NONE', 'Kein Modul', 'Gehört nicht zum Bausatz')] + [(slot['id'], slot['label'], slot['text']) for slot in layout.RULES['slots']]
SURFACE_ITEMS = [('OWN', 'Eigenes Material', 'Farbe, Texturen, Rauheit, Metall und Leuchten kommen aus dem Principled BSDF')] + [
    (surface['id'], surface['label'], 'Oberfläche des Spiels: wird nass und verschneit' + (', leuchtet nachts' if 'beleuchtet' in surface['label'] else '')) for surface in layout.RULES['surfaces']]


def _rebuild():
    global _waiting
    _waiting = False
    context = bpy.context
    if context.scene.bcs_preview.live and bpy.data.collections.get(scene.PREVIEW):
        preview.build(context)
    return None


def _changed(_self, _context):
    """A setting has changed. The preview follows a moment later, because Blender does not like new objects at this point."""
    global _waiting
    if not _waiting and not bpy.app.background:
        _waiting = True
        bpy.app.timers.register(_rebuild, first_interval=0.15)


class BcsKitSettings(bpy.types.PropertyGroup):
    is_kit: BoolProperty(default=False)
    type: EnumProperty(name='Baut', items=_items(layout.RULES['types']), description='Häuser für Orte, die Mauer am Ufer oder ganze Bauwerke wie Kräne, Wahrzeichen und Boote', update=_changed)
    width: FloatProperty(name='Modul breit', description='Breite eines Wandmoduls. Das Dach ist je Modul Tiefe genauso breit', default=3.0, min=0.5, max=20.0, unit='LENGTH', update=_changed)
    height: FloatProperty(name='Stockwerk hoch', description='Höhe eines Wandmoduls. Bei einer Kaimauer: ihre Oberkante über dem Wasser', default=3.0, min=0.5, max=20.0, unit='LENGTH', update=_changed)
    flat: BoolProperty(name='Flachdach', description='Häuser bekommen Flachdach und Dachrand statt Satteldach und Giebel', default=False, update=_changed)
    share: FloatProperty(name='Anteil', description='So viele der passenden Häuser baut das Spiel aus diesem Bausatz. Den Rest aus anderen Bausätzen oder den eingebauten Teilen', default=1.0, min=0.0, max=1.0, subtype='FACTOR', update=_changed)
    wide_min: IntProperty(name='Breit von', description='Module entlang der Front', default=2, min=1, max=40, update=_changed)
    wide_max: IntProperty(name='bis', default=5, min=1, max=40, update=_changed)
    deep_min: IntProperty(name='Tief von', description='Module nach hinten. Satteldächer gibt es für 2 bis 4', default=2, min=1, max=40, update=_changed)
    deep_max: IntProperty(name='bis', default=4, min=1, max=40, update=_changed)
    floors_min: IntProperty(name='Stockwerke von', default=1, min=1, max=40, update=_changed)
    floors_max: IntProperty(name='bis', default=4, min=1, max=40, update=_changed)
    regions: EnumProperty(name='Regionen', description='Hier baut das Spiel mit diesem Bausatz. Keine gewählt: überall. Umschalt-Klick wählt mehrere', items=_items(layout.RULES['regions']), options={'ENUM_FLAG'}, update=_changed)
    kinds: EnumProperty(name='Gebäudearten', description='Keine gewählt: alle. Umschalt-Klick wählt mehrere', items=_items(layout.RULES['kinds']), options={'ENUM_FLAG'}, update=_changed)
    verge: FloatProperty(name='Dachüberstand', description='So breit wie gebaut ist 1. Gilt für „Giebel mit Überstand“, an gleich hohen Nachbarn bleibt er schmal', default=1.0, min=0.25, max=4.0, update=_changed)
    step: FloatProperty(name='Versatz', description='In einer geschlossenen Reihe steht jedes Haus so viel weiter vorn als das links daneben, mit Minus weiter hinten', default=0.0, min=-3.0, max=3.0, unit='LENGTH', update=_changed)
    step_houses: IntProperty(name='Häuser je Treppe', description='Danach fängt der Versatz wieder von vorn an', default=5, min=2, max=40, update=_changed)
    towns: StringProperty(name='Nur in', description='Namen von Orten mit Komma dazwischen, zum Beispiel Hamburg. Leer: in allen')


class BcsModuleSettings(bpy.types.PropertyGroup):
    slot: EnumProperty(name='Platz im Haus', items=SLOT_ITEMS, default='NONE', update=_changed)
    variant: StringProperty(name='Variante', description='Mehrere Module für denselben Platz wechseln sich ab', default='A', maxlen=24, update=_changed)


class BcsHouseSettings(bpy.types.PropertyGroup):
    """A collection with a real house. Empty building: an ordinary collection."""
    building: StringProperty(name='Kennung')
    title: StringProperty(name='Name')
    place: StringProperty()
    template: StringProperty()
    tall: FloatProperty()
    others: StringProperty(name='Ersetzt auch', description='Kennungen weiterer echter Häuser, die dieses Modell mit abdeckt, mit Komma dazwischen. bcs.Towns.Which nennt sie')


_template_items = []


def _templates(self, context):
    # Blender needs the texts to stay alive
    global _template_items
    _template_items = [(name, name, '') for name in houses.templates(_project(context))] or [('NONE', 'Noch keine Vorlage', 'Im Spiel ein Haus ansehen und bcs.Towns.Template eingeben')]
    return _template_items


class BcsHouseChoice(bpy.types.PropertyGroup):
    template: EnumProperty(name='Vorlage', description='Häuser, die im Spiel mit bcs.Towns.Template gemerkt wurden, das neueste zuerst', items=_templates)


_kit_items = []


def _kits(self, context):
    global _kit_items
    _kit_items = library.kits(_project(context)) or [('NONE', 'Kein Bausatz gefunden', 'Bitte pnpm blender noch einmal ausführen')]
    return _kit_items


class BcsKitChoice(bpy.types.PropertyGroup):
    kit: EnumProperty(name='Bausatz', description='Alles, woraus das Spiel zurzeit Häuser baut: deine Bausätze und die eingebauten Teile je Region', items=_kits)


def _is_kit(_self, collection):
    return collection.bcs_kit.is_kit


class BcsPreviewSettings(bpy.types.PropertyGroup):
    kit: PointerProperty(type=bpy.types.Collection, name='Bausatz', poll=_is_kit)
    mode: EnumProperty(name='Zeigen', items=[('HOUSE', 'Ein Haus', 'Aus dem gewählten Bausatz'), ('STREET', 'Straßenzug', 'Häuser für eine Region und Gebäudeart, so wie das Spiel sie auswählt')], default='HOUSE', update=_changed)
    region: EnumProperty(name='Region', items=_items(layout.RULES['regions']), update=_changed)
    kind: EnumProperty(name='Gebäudeart', items=_items(layout.RULES['kinds']), update=_changed)
    wide: IntProperty(name='Breit', description='In Modulen, 0: Zufall', default=0, min=0, max=40, update=_changed)
    deep: IntProperty(name='Tief', description='In Modulen, 0: Zufall', default=0, min=0, max=40, update=_changed)
    floors: IntProperty(name='Stockwerke', description='0: Zufall', default=0, min=0, max=40, update=_changed)
    houses: IntProperty(name='Häuser', default=8, min=1, max=60, update=_changed)
    seed: IntProperty(name='Zufall', description='Dieselbe Zahl gibt dasselbe Haus', default=1, min=0, max=100000, update=_changed)
    live: BoolProperty(name='Folgt den Einstellungen', description='Baut die Vorschau bei jeder Änderung neu', default=True)


class BcsProblem(bpy.types.PropertyGroup):
    level: StringProperty()
    text: StringProperty()
    obj: PointerProperty(type=bpy.types.Object)
    repair: StringProperty()
    faces: StringProperty()


class BcsResult(bpy.types.PropertyGroup):
    problems: CollectionProperty(type=BcsProblem)
    checked: StringProperty()
    cost: StringProperty()


class BcsPreferences(bpy.types.AddonPreferences):
    bl_idname = __package__
    project: StringProperty(name='Unreal-Projekt', description='Der Ordner mit der .uproject-Datei', subtype='DIR_PATH', default=export.default_project())

    def draw(self, _context):
        self.layout.prop(self, 'project')


def _preferences(context):
    addon = context.preferences.addons.get(__package__)
    return addon.preferences if addon else None


def _project(context, wanted=''):
    known = _preferences(context)
    return export.project_folder(wanted or (known.project if known else export.default_project()))


# What the buttons do

class BCS_OT_new_kit(bpy.types.Operator):
    bl_idname = 'bcs.new_kit'
    bl_label = 'Neuer Bausatz'
    bl_description = 'Legt eine leere Sammlung für Module an'
    bl_options = {'REGISTER', 'UNDO'}
    name: StringProperty(name='Name', default='MeinBausatz')

    def invoke(self, context, _event):
        return context.window_manager.invoke_props_dialog(self)

    def execute(self, context):
        made = bpy.data.collections.new(scene.clean_name(self.name))
        context.scene.collection.children.link(made)
        made.bcs_kit.is_kit = True
        context.scene.bcs_preview.kit = made
        return {'FINISHED'}


class BCS_OT_example(bpy.types.Operator):
    bl_idname = 'bcs.example'
    bl_label = 'Beispiel einfügen'
    bl_description = 'Ein vollständiger Speicher aus Backstein. Module davon lassen sich nach und nach durch eigene ersetzen'
    bl_options = {'REGISTER', 'UNDO'}

    def execute(self, context):
        context.scene.bcs_preview.kit = example.make(context)
        context.scene.bcs_preview.kind = 'Warehouse'
        preview.build(context)
        return {'FINISHED'}


class BCS_OT_open_kit(bpy.types.Operator):
    bl_idname = 'bcs.open_kit'
    bl_label = 'Bausatz öffnen'
    bl_description = 'Holt die Module eines Bausatzes aus dem Spiel in diese Datei. Nach dem Ändern wieder ans Spiel übergeben'
    bl_options = {'REGISTER', 'UNDO'}
    kit: StringProperty(name='Bausatz', options={'SKIP_SAVE'})
    project: StringProperty(name='Unreal-Projekt', subtype='DIR_PATH', options={'SKIP_SAVE'})

    def execute(self, context):
        wanted = self.kit or context.scene.bcs_kit_choice.kit
        if wanted in ('', 'NONE'):
            self.report({'ERROR'}, 'Kein Bausatz gewählt')
            return {'CANCELLED'}
        try:
            found, new = library.open_kit(context, _project(context, self.project) or '', wanted)
        except (OSError, ValueError, KeyError, struct.error) as error:
            self.report({'ERROR'}, 'Bausatz lässt sich nicht öffnen: {}'.format(error))
            return {'CANCELLED'}
        context.scene.bcs_preview.kit = found
        for layer in context.view_layer.layer_collection.children:
            if layer.collection == found:
                context.view_layer.active_layer_collection = layer
        for obj in context.selected_objects:
            obj.select_set(False)
        context.view_layer.objects.active = None
        if new:
            preview.build(context)
        else:
            self.report({'INFO'}, '„{}“ ist in dieser Datei schon offen'.format(found.name))
        return {'FINISHED'}


class BCS_OT_assign(bpy.types.Operator):
    bl_idname = 'bcs.assign'
    bl_label = 'Als Modul eintragen'
    bl_description = 'Gibt den ausgewählten Objekten einen Platz im Haus und legt sie in den Bausatz'
    bl_options = {'REGISTER', 'UNDO'}
    slot: EnumProperty(name='Platz im Haus', items=SLOT_ITEMS[1:])

    def execute(self, context):
        kit = scene.active_collection(context)
        chosen = [obj for obj in context.selected_objects if obj.type == 'MESH' and not obj.name.startswith('BCS ')]
        if not kit or not chosen:
            self.report({'ERROR'}, 'Erst einen Bausatz anlegen und ein Mesh auswählen')
            return {'CANCELLED'}
        for obj in chosen:
            obj.bcs_module.variant = scene.free_variant(kit, self.slot, obj)
            obj.bcs_module.slot = self.slot
            obj.name = '{}_{}'.format(self.slot, obj.bcs_module.variant)
            if obj.name not in kit.all_objects:
                kit.objects.link(obj)
        return {'FINISHED'}


class BCS_OT_preview(bpy.types.Operator):
    bl_idname = 'bcs.preview'
    bl_label = 'Haus bauen'
    bl_description = 'Setzt die Module nach den Regeln des Spiels zusammen'
    bl_options = {'REGISTER', 'UNDO'}

    def execute(self, context):
        houses, foreign, text = preview.build(context)
        if text:
            self.report({'WARNING'} if houses else {'ERROR'}, text)
        elif foreign:
            self.report({'INFO'}, '{} Häuser, an {} Lücken stünden Häuser aus den eingebauten Teilen'.format(houses, foreign))
        return {'FINISHED'} if houses else {'CANCELLED'}


class BCS_OT_dice(bpy.types.Operator):
    bl_idname = 'bcs.dice'
    bl_label = 'Anderes Haus'
    bl_description = 'Nächste Zufallszahl'
    bl_options = {'REGISTER', 'UNDO'}

    def execute(self, context):
        context.scene.bcs_preview.seed += 1
        preview.build(context)
        return {'FINISHED'}


class BCS_OT_clear(bpy.types.Operator):
    bl_idname = 'bcs.clear'
    bl_label = 'Vorschau und Hinweise weg'
    bl_description = 'Entfernt nur, was dieses Add-on dazugestellt hat'
    bl_options = {'REGISTER', 'UNDO'}

    def execute(self, context):
        preview.clear(context)
        _clear_notes()
        return {'FINISHED'}


def _clear_notes():
    notes = bpy.data.collections.get(scene.NOTES)
    if notes:
        scene.empty_collection(notes)
        bpy.data.collections.remove(notes)


def _note(collection, problem):
    """A frame with a text at the place of the problem."""
    mark = bpy.data.objects.new(('✖ ' if problem.level == checks.ERROR else '⚠ ') + problem.text[:58], None)
    mark.empty_display_type = 'CUBE'
    mark.empty_display_size = max(problem.size, 8.0) / 200.0
    mark.show_name = True
    mark.show_in_front = True
    x, y, z = problem.place
    mark.matrix_world = Matrix.Translation(problem.obj.matrix_world.translation + Vector((x / 100.0, -y / 100.0, z / 100.0)))
    mark.hide_render = True
    collection.objects.link(mark)


def run_check(context, collection):
    """Fills the list in the panel and marks the places. Returns the problems."""
    context.view_layer.update()
    house = bool(collection.bcs_house.building)
    found = houses.check(collection) if house else checks.check(collection)
    result = context.scene.bcs_result
    result.problems.clear()
    for problem in found:
        entry = result.problems.add()
        entry.level, entry.text, entry.obj, entry.repair = problem.level, problem.text, problem.obj, problem.repair
        entry.faces = ','.join(str(face) for face in problem.faces)
    result.checked = collection.name
    cost = None if house else checks.costs(collection)
    result.cost = '' if not cost else 'Hafenort mit {people} Einwohnern: {houses} Häuser, {triangles} Mio. Dreiecke, {draws} Zeichenaufrufe|Ein Haus: {parts} Teile, {each} Dreiecke'.format(
        people=checks._thousands(cost['town_people']), houses=cost['town_houses'], triangles=checks._number(cost['town_triangles'] / 1000000.0), draws=cost['draws'], parts=round(cost['house_parts']), each=checks._thousands(cost['house_triangles']))
    _clear_notes()
    placed = [problem for problem in found if problem.place and problem.obj and problem.level != checks.HINT]
    if placed:
        notes = scene.helper_collection(context.scene, scene.NOTES)
        for problem in placed:
            _note(notes, problem)
    return found


class BCS_OT_check(bpy.types.Operator):
    bl_idname = 'bcs.check'
    bl_label = 'Prüfen'
    bl_description = 'Sucht Lücken, falsch herum zeigende Flächen, fehlende Module und zu viel Aufwand'
    bl_options = {'REGISTER', 'UNDO'}

    def execute(self, context):
        kit = scene.active_collection(context)
        if not kit:
            self.report({'ERROR'}, 'In dieser Datei ist kein Bausatz')
            return {'CANCELLED'}
        found = run_check(context, kit)
        errors = sum(problem.level == checks.ERROR for problem in found)
        self.report({'WARNING'} if errors else {'INFO'}, '{} Fehler, {} Hinweise'.format(errors, len(found) - errors) if found else 'Alles in Ordnung')
        return {'FINISHED'}


class BCS_OT_show(bpy.types.Operator):
    bl_idname = 'bcs.show'
    bl_label = 'Zeigen'
    bl_description = 'Wählt das Modul aus, und die betroffenen Flächen, wenn es welche gibt'
    bl_options = {'REGISTER', 'UNDO'}
    index: IntProperty()

    def execute(self, context):
        entry = context.scene.bcs_result.problems[self.index]
        obj = entry.obj
        if not obj or obj.name not in context.view_layer.objects:
            return {'CANCELLED'}
        if context.object and context.object.mode != 'OBJECT':
            bpy.ops.object.mode_set(mode='OBJECT')
        for other in context.selected_objects:
            other.select_set(False)
        obj.select_set(True)
        context.view_layer.objects.active = obj
        # With modifiers the numbers belong to the finished mesh, not to the one that can be edited
        faces = {int(face) for face in entry.faces.split(',') if face} if not obj.modifiers else set()
        if faces and obj.type == 'MESH':
            mesh = obj.data
            for part in (mesh.vertices, mesh.edges):
                part.foreach_set('select', [False] * len(part))
            for face in mesh.polygons:
                face.select = face.index in faces
            if not bpy.app.background:
                context.tool_settings.mesh_select_mode = (False, False, True)
                bpy.ops.object.mode_set(mode='EDIT')
        for area in context.screen.areas if context.screen else []:
            region = next((region for region in area.regions if region.type == 'WINDOW'), None)
            if area.type == 'VIEW_3D' and region:
                with context.temp_override(area=area, region=region):
                    bpy.ops.view3d.view_selected()
                break
        return {'FINISHED'}


class BCS_OT_repair(bpy.types.Operator):
    bl_idname = 'bcs.repair'
    bl_label = 'Beheben'
    bl_description = 'Behebt dieses Problem und prüft noch einmal'
    bl_options = {'REGISTER', 'UNDO'}
    index: IntProperty()

    def execute(self, context):
        entry = context.scene.bcs_result.problems[self.index]
        obj, kit = entry.obj, bpy.data.collections.get(context.scene.bcs_result.checked)
        if not obj or not kit:
            return {'CANCELLED'}
        if obj.mode != 'OBJECT':
            bpy.ops.object.mode_set(mode='OBJECT')
        if entry.repair == 'VARIANT':
            obj.bcs_module.variant = scene.free_variant(kit, obj.bcs_module.slot, obj)
            obj.name = '{}_{}'.format(obj.bcs_module.slot, obj.bcs_module.variant)
        elif entry.repair == 'NORMALS':
            faces = {int(face) for face in entry.faces.split(',') if face}
            if obj.modifiers:
                self.report({'WARNING'}, 'Bitte erst die Modifier anwenden')
                return {'CANCELLED'}
            for index in faces:
                obj.data.polygons[index].flip()
            obj.data.update()
        elif entry.repair == 'ORIGIN':
            _move_origin(obj, kit)
        run_check(context, kit)
        return {'FINISHED'}


def _move_origin(obj, kit):
    """Down to the middle of the wall. The module stays where it is in the scene."""
    module = scene.read_module(obj, bpy.context.evaluated_depsgraph_get())
    shape = checks.Shape(module)
    middle = (shape.low[1] + shape.high[1]) * 0.5
    height = shape.low[2]
    # The wall itself, not what stands out of it: where most rays along the edges meet it
    half = (shape.high[1] - shape.low[1]) * 0.5
    hits = [shape.look((shape.high[0] + 100.0, middle + side * (half - 1.0), height + (shape.high[2] - height) * step / 10.0), (-1.0, 0.0, 0.0)) for side in (-1.0, 1.0) for step in range(1, 10)]
    depths = sorted(hit[0].x for hit in hits if hit)
    front = depths[len(depths) // 2] if depths else 0.0
    move = Vector((front / 100.0, -middle / 100.0, height / 100.0))
    turn = scene.shape(obj)
    obj.data.transform(Matrix.Translation(-(turn.inverted_safe() @ move)))
    obj.data.update()
    world = obj.matrix_world.copy()
    world.translation += move
    obj.matrix_world = world
    bpy.context.view_layer.update()
    return kit


class BCS_OT_hand_over(bpy.types.Operator):
    bl_idname = 'bcs.hand_over'
    bl_label = 'Direkt ans Spiel übergeben'
    bl_description = 'Ohne den Weg über die App: prüft den Bausatz und schreibt ihn in das Unreal-Projekt. Ist der Editor offen, liest er ihn von selbst ein'
    project: StringProperty(name='Unreal-Projekt', subtype='DIR_PATH', options={'SKIP_SAVE'})
    anyway: BoolProperty(name='Trotz Fehlern', options={'SKIP_SAVE'})

    def execute(self, context):
        kit = scene.active_collection(context)
        if not kit:
            self.report({'ERROR'}, 'In dieser Datei ist kein Bausatz')
            return {'CANCELLED'}
        project = _project(context, self.project)
        if not project:
            self.report({'ERROR'}, 'Bitte unten den Ordner mit der .uproject-Datei wählen')
            return {'CANCELLED'}
        return _hand_over(self, context, kit, studio.hand_over_directly, project)


class BCS_OT_to_studio(bpy.types.Operator):
    bl_idname = 'bcs.to_studio'
    bl_label = 'In die App übernehmen'
    bl_description = 'Prüft den Bausatz und legt ihn in die Bibliothek des Gebäude-Studios. Von dort geht er ins Spiel'
    project: StringProperty(name='Unreal-Projekt', subtype='DIR_PATH', options={'SKIP_SAVE'})
    anyway: BoolProperty(name='Trotz Fehlern', options={'SKIP_SAVE'})

    def execute(self, context):
        kit, project = scene.active_collection(context), _project(context, self.project)
        if not kit or not project:
            self.report({'ERROR'}, 'Bitte unten den Ordner mit der .uproject-Datei wählen' if kit else 'In dieser Datei ist kein Bausatz')
            return {'CANCELLED'}
        return _hand_over(self, context, kit, studio.hand_over, project, 'In der App: {}')


def _hand_over(operator, context, collection, write, project, done='Übergeben: {}. Läuft in Unreal gerade Play, zuerst beenden, dann kommt es an'):
    if context.object and context.object.mode != 'OBJECT':
        bpy.ops.object.mode_set(mode='OBJECT')
    errors = [problem for problem in run_check(context, collection) if problem.level == checks.ERROR]
    if errors and not operator.anyway:
        operator.report({'ERROR'}, '{} Fehler, nicht übergeben. Die Liste steht unter Prüfen'.format(len(errors)))
        return {'CANCELLED'}
    try:
        folder, notes = write(collection, project)
    except OSError as error:
        operator.report({'ERROR'}, 'Schreiben ging nicht: {}'.format(error))
        return {'CANCELLED'}
    for note in notes:
        operator.report({'WARNING'}, note)
    operator.report({'INFO'}, done.format(folder))
    return {'FINISHED'}


# One real house

class BCS_OT_load_house(bpy.types.Operator):
    bl_idname = 'bcs.load_house'
    bl_label = 'Vorlage laden'
    bl_description = 'Stellt das echte Haus als Drahtgitter in die Szene. Alles, was in seine Sammlung kommt, ersetzt es im Spiel'
    bl_options = {'REGISTER', 'UNDO'}
    building: StringProperty(name='Kennung', options={'SKIP_SAVE'})
    project: StringProperty(name='Unreal-Projekt', subtype='DIR_PATH', options={'SKIP_SAVE'})

    def execute(self, context):
        project = _project(context, self.project)
        name = self.building or context.scene.bcs_house_choice.template
        if not project or name in ('', 'NONE'):
            self.report({'ERROR'}, 'Noch keine Vorlage. Im Spiel ein Haus ansehen und bcs.Towns.Template eingeben' if project else 'Bitte unten den Ordner mit der .uproject-Datei wählen')
            return {'CANCELLED'}
        try:
            house = houses.load(context, project, name)
        except (OSError, ValueError, KeyError) as error:
            self.report({'ERROR'}, 'Vorlage lässt sich nicht lesen: {}'.format(error))
            return {'CANCELLED'}
        for layer in context.view_layer.layer_collection.children:
            if layer.collection == house:
                context.view_layer.active_layer_collection = layer
        return {'FINISHED'}


class BCS_OT_start_house(bpy.types.Operator):
    bl_idname = 'bcs.start_house'
    bl_label = 'Mit Rohbau anfangen'
    bl_description = 'Legt Mauern und Dach des echten Hauses als bearbeitbares Mesh an'
    bl_options = {'REGISTER', 'UNDO'}

    def execute(self, context):
        house = houses.active(context)
        if not house:
            return {'CANCELLED'}
        houses.start(context, house)
        return {'FINISHED'}


class BCS_OT_check_house(bpy.types.Operator):
    bl_idname = 'bcs.check_house'
    bl_label = 'Haus prüfen'
    bl_description = 'Sucht falsch herum zeigende Flächen, fehlende Texturen, falsche Größe und zu viel Aufwand'
    bl_options = {'REGISTER', 'UNDO'}

    def execute(self, context):
        house = houses.active(context)
        if not house:
            return {'CANCELLED'}
        found = run_check(context, house)
        self.report({'INFO'}, '{} Punkte in der Liste'.format(len(found)) if found else 'Alles in Ordnung')
        return {'FINISHED'}


class BCS_OT_hand_over_house(bpy.types.Operator):
    bl_idname = 'bcs.hand_over_house'
    bl_label = 'Haus ans Spiel übergeben'
    bl_description = 'Schreibt alles in der Sammlung als ein Modell in das Unreal-Projekt. Dort steht es dann statt des echten Hauses'
    project: StringProperty(name='Unreal-Projekt', subtype='DIR_PATH', options={'SKIP_SAVE'})
    anyway: BoolProperty(name='Trotz Fehlern', options={'SKIP_SAVE'})

    def execute(self, context):
        house, project = houses.active(context), _project(context, self.project)
        if not house or not project:
            self.report({'ERROR'}, 'Bitte den Ordner mit der .uproject-Datei wählen' if house else 'Erst eine Vorlage laden')
            return {'CANCELLED'}
        return _hand_over(self, context, house, houses.hand_over, project)


# The panel in the sidebar (N), tab BCS

class _Panel(object):
    bl_space_type = 'VIEW_3D'
    bl_region_type = 'UI'
    bl_category = 'BCS'


class BCS_PT_kit(_Panel, bpy.types.Panel):
    bl_label = 'Gebäude-Bausatz'

    def draw(self, context):
        column = self.layout.column()
        row = column.row(align=True)
        row.operator('bcs.new_kit', icon='ADD')
        row.operator('bcs.example', icon='HOME')
        row = column.row(align=True)
        row.prop(context.scene.bcs_kit_choice, 'kit', text='')
        row.operator('bcs.open_kit', icon='FILE_FOLDER')
        kit = scene.active_collection(context)
        if not kit:
            column.label(text='Am schnellsten: oben einen Bausatz öffnen und ändern.')
            return
        if len(scene.collections(context.scene)) > 1:
            column.prop(context.scene.bcs_preview, 'kit')
        column.label(text=kit.name, icon='OUTLINER_COLLECTION')
        settings = kit.bcs_kit
        column.row().prop(settings, 'type', expand=True)
        quay = settings.type == 'quay'
        if settings.type == 'structure':
            column.label(text='Jedes Modul ersetzt ein Bauwerk des Spiels.')
            column.label(text='Was hier fehlt, bleibt eingebaut.')
            column.label(text='„Neues am Kai“ kommt im Hafen dazu.')
            return
        row = column.row(align=True)
        row.prop(settings, 'width')
        row.prop(settings, 'height', text='Kante über Wasser' if quay else 'Stockwerk hoch')
        if quay:
            return
        column.prop(settings, 'flat')
        for name in ('wide', 'deep', 'floors'):
            row = column.row(align=True)
            row.prop(settings, name + '_min')
            row.prop(settings, name + '_max')
        if not settings.flat:
            column.prop(settings, 'verge')
        row = column.row(align=True)
        row.prop(settings, 'step')
        row.prop(settings, 'step_houses')


class BCS_PT_where(_Panel, bpy.types.Panel):
    bl_label = 'Wo es steht'
    bl_parent_id = 'BCS_PT_kit'
    bl_options = {'DEFAULT_CLOSED'}

    @classmethod
    def poll(cls, context):
        return scene.active_collection(context) is not None

    def draw(self, context):
        settings = scene.active_collection(context).bcs_kit
        column = self.layout.column()
        column.label(text='Regionen (keine: alle)')
        column.grid_flow(columns=2, align=True).prop(settings, 'regions')
        if settings.type == 'house':
            column.label(text='Gebäudearten (keine: alle)')
            column.column(align=True).prop(settings, 'kinds')
        column.prop(settings, 'towns')
        column.prop(settings, 'share')


class BCS_OT_own_surface(bpy.types.Operator):
    bl_idname = 'bcs.own_surface'
    bl_label = 'Nur dieses Modul ändern'
    bl_description = 'Gibt diesem Modul eine Kopie des Materials. Andere Module behalten ihres, und im Gebäude-Studio bekommt es eine eigene Auswahl'
    bl_options = {'REGISTER', 'UNDO'}

    @classmethod
    def poll(cls, context):
        return context.object is not None and context.object.type == 'MESH' and context.object.active_material is not None

    def execute(self, context):
        obj = context.object
        # Modules may share the mesh, and the material belongs to the mesh. The preview shares it too and should
        if any(other.data == obj.data for other in bpy.data.objects if other != obj and other.bcs_module.slot != 'NONE'):
            obj.data = obj.data.copy()
        material = obj.active_material.copy()
        material.name = '{} {}'.format(obj.active_material.name, obj.name)
        obj.active_material = material
        return {'FINISHED'}


class BCS_PT_module(_Panel, bpy.types.Panel):
    bl_label = 'Modul'

    @classmethod
    def poll(cls, context):
        return scene.active_collection(context) is not None

    def draw(self, context):
        column = self.layout.column()
        obj = context.object
        if obj and obj.type == 'MESH' and not obj.name.startswith('BCS '):
            column.label(text=obj.name, icon='MESH_DATA')
            if obj.bcs_module.slot == 'NONE':
                column.operator_menu_enum('bcs.assign', 'slot', icon='ADD')
            else:
                column.prop(obj.bcs_module, 'slot', text='')
                column.label(text=layout.SLOT[obj.bcs_module.slot]['text'])
                column.prop(obj.bcs_module, 'variant')
            if obj.active_material:
                _draw_surface(context, column, obj)
        else:
            column.label(text='Ein Mesh auswählen')
        kit = scene.read_kit(scene.active_collection(context))
        box = column.box().column(align=True)
        for slot in layout.RULES['slots']:
            roof = slot['group'] in ('roof', 'roof_end')
            if slot.get('type', 'house') != kit.type or roof and (kit.flat or not kit.deep[0] <= slot['deep'] <= kit.deep[1]) or slot['group'] in ('flat', 'edge') and not kit.flat:
                continue
            count = len(kit.modules[slot['id']])
            must = slot.get('needed') or roof and 'stand_in' not in slot or slot['id'] == 'Flat'
            box.label(text='{}: {}'.format(slot['label'], count or ('fehlt' if must else 'bleibt eingebaut' if slot['group'] == 'structure' and not slot.get('extra') else 'keins, geht auch ohne')), icon='CHECKMARK' if count else 'CANCEL' if must else 'DOT')


class BCS_PT_preview(_Panel, bpy.types.Panel):
    bl_label = 'Vorschau'

    @classmethod
    def poll(cls, context):
        return scene.active_collection(context) is not None

    def draw(self, context):
        wish = context.scene.bcs_preview
        column = self.layout.column()
        quay = scene.active_collection(context).bcs_kit.type == 'quay'
        structure = scene.active_collection(context).bcs_kit.type == 'structure'
        house = not quay and not structure
        if house:
            column.row().prop(wish, 'mode', expand=True)
        if quay:
            column.prop(wish, 'wide', text='Lang')
        elif structure:
            row = column.row(align=True)
            row.prop(wish, 'wide', text='Kai lang')
            row.prop(wish, 'floors', text='Hochhaus hoch')
        elif wish.mode == 'HOUSE':
            row = column.row(align=True)
            for name in ('wide', 'deep', 'floors'):
                row.prop(wish, name)
        else:
            column.prop(wish, 'region')
            column.prop(wish, 'houses')
        if house:
            column.prop(wish, 'kind')
        row = column.row(align=True)
        row.prop(wish, 'seed')
        row.operator('bcs.dice', text='', icon='FILE_REFRESH')
        column.prop(wish, 'live')
        column.operator('bcs.preview', text='Mauer bauen' if quay else 'Bauwerke zeigen' if structure else 'Haus bauen' if wish.mode == 'HOUSE' else 'Straße bauen', icon='HOME')
        column.operator('bcs.clear', icon='TRASH')


class BCS_PT_check(_Panel, bpy.types.Panel):
    bl_label = 'Prüfen und übergeben'

    @classmethod
    def poll(cls, context):
        return scene.active_collection(context) is not None

    def draw(self, context):
        column = self.layout.column()
        column.operator('bcs.check', icon='VIEWZOOM')
        _draw_problems(context, column, scene.active_collection(context))
        known = _preferences(context)
        if known:
            column.prop(known, 'project')
        column.operator('bcs.to_studio', icon='EXPORT')
        column.operator('bcs.hand_over')


class BCS_PT_house(_Panel, bpy.types.Panel):
    bl_label = 'Echtes Haus ersetzen'

    def draw(self, context):
        column = self.layout.column()
        column.prop(context.scene.bcs_house_choice, 'template', text='')
        column.operator('bcs.load_house', icon='IMPORT')
        house = houses.active(context)
        if house:
            settings = house.bcs_house
            column.label(text='{} {}'.format(settings.building, settings.title), icon='HOME')
            column.operator('bcs.start_house', icon='MESH_CUBE')
            column.prop(settings, 'others')
            if context.object and context.object.active_material and context.object.name in house.all_objects:
                _draw_surface(context, column, context.object)
            column.operator('bcs.check_house', icon='VIEWZOOM')
            _draw_problems(context, column, house)
        known = _preferences(context)
        if known:
            column.prop(known, 'project')
        if house:
            column.operator('bcs.hand_over_house', icon='EXPORT')


def _wearers(material):
    """Objects that wear a material and are not part of the preview."""
    return [obj for obj in bpy.data.objects if obj.type == 'MESH' and obj.bcs_module.slot != 'NONE' and any(slot.material == material for slot in obj.material_slots)]


def _draw_surface(context, column, obj):
    material = obj.active_material
    others = [other for other in _wearers(material) if other != obj]
    if others:
        box = column.box().column(align=True)
        text = '„{}“ tragen auch {} andere Module. Eine andere Oberfläche ändert sie alle'.format(material.name, len(others)) if len(others) > 1 else '„{}“ trägt auch {}. Eine andere Oberfläche ändert beide'.format(material.name, others[0].name)
        for number, line in enumerate(_lines(text, max(int(context.region.width / 8), 24))):
            box.label(text=line, icon='ERROR' if number == 0 else 'BLANK1')
        box.operator('bcs.own_surface', icon='DUPLICATE')
    column.label(text='Oberfläche von „{}“'.format(material.name))
    column.prop(material, 'bcs_surface', text='')


def _draw_problems(context, column, collection):
    result = context.scene.bcs_result
    if result.checked != collection.name:
        return
    if not result.problems:
        column.label(text='Alles in Ordnung', icon='CHECKMARK')
    for index, entry in enumerate(result.problems):
        box = column.box().column(align=True)
        name = '{}: '.format(entry.obj.name) if entry.obj else ''
        for number, line in enumerate(_lines(name + entry.text, max(int(context.region.width / 8), 24))):
            box.label(text=line, icon=ICONS.get(entry.level, 'INFO') if number == 0 else 'BLANK1')
        if entry.obj:
            row = box.row(align=True)
            row.operator('bcs.show', icon='RESTRICT_SELECT_OFF').index = index
            if entry.repair:
                row.operator('bcs.repair', icon='TOOL_SETTINGS').index = index
    for line in result.cost.split('|') if result.cost else []:
        for part in _lines(line, max(int(context.region.width / 8), 24)):
            column.label(text=part)


def _lines(text, width):
    """Blender does not wrap lines by itself."""
    lines, line = [], ''
    for word in text.split():
        if line and len(line) + len(word) + 1 > width:
            lines.append(line)
            line = word
        else:
            line = (line + ' ' + word).strip()
    return lines + [line]


PART_PROPERTIES = ('bcs_part', 'bcs_part_name', 'bcs_part_surface')
CLASSES = (
    BcsKitSettings, BcsModuleSettings, BcsHouseSettings, BcsHouseChoice, BcsKitChoice, BcsPreviewSettings, BcsProblem, BcsResult, BcsPreferences,
    BCS_OT_new_kit, BCS_OT_example, BCS_OT_open_kit, BCS_OT_assign, BCS_OT_preview, BCS_OT_dice, BCS_OT_clear, BCS_OT_check, BCS_OT_show, BCS_OT_repair, BCS_OT_own_surface, BCS_OT_to_studio, BCS_OT_hand_over,
    BCS_OT_load_house, BCS_OT_start_house, BCS_OT_check_house, BCS_OT_hand_over_house,
    BCS_PT_kit, BCS_PT_where, BCS_PT_module, BCS_PT_preview, BCS_PT_check, BCS_PT_house,
)


def register():
    for cls in CLASSES:
        bpy.utils.register_class(cls)
    bpy.types.Collection.bcs_kit = PointerProperty(type=BcsKitSettings)
    bpy.types.Collection.bcs_house = PointerProperty(type=BcsHouseSettings)
    bpy.types.Object.bcs_module = PointerProperty(type=BcsModuleSettings)
    bpy.types.Material.bcs_surface = EnumProperty(name='Oberfläche', description='Eine Oberfläche des Spiels oder das eigene Material', items=SURFACE_ITEMS, default='OWN')
    # Which part a material of the add-on stands for, and the name and surface it had then. See checks.part_of
    for name in PART_PROPERTIES:
        setattr(bpy.types.Material, name, StringProperty(options={'HIDDEN'}))
    bpy.types.Scene.bcs_preview = PointerProperty(type=BcsPreviewSettings)
    bpy.types.Scene.bcs_house_choice = PointerProperty(type=BcsHouseChoice)
    bpy.types.Scene.bcs_kit_choice = PointerProperty(type=BcsKitChoice)
    bpy.types.Scene.bcs_result = PointerProperty(type=BcsResult)


def unregister():
    studio.stop()
    if bpy.app.timers.is_registered(_rebuild):
        bpy.app.timers.unregister(_rebuild)
    for owner, name in ((bpy.types.Collection, 'bcs_kit'), (bpy.types.Collection, 'bcs_house'), (bpy.types.Scene, 'bcs_house_choice'), (bpy.types.Scene, 'bcs_kit_choice'), (bpy.types.Object, 'bcs_module'), (bpy.types.Material, 'bcs_surface'), *((bpy.types.Material, name) for name in PART_PROPERTIES), (bpy.types.Scene, 'bcs_preview'), (bpy.types.Scene, 'bcs_result')):
        delattr(owner, name)
    for cls in reversed(CLASSES):
        bpy.utils.unregister_class(cls)
