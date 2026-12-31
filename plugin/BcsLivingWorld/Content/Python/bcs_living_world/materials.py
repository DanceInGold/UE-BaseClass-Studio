"""The materials of the living world. The looks are HLSL in the folder hlsl, here the inputs and outputs are wired."""
import os

import unreal

HLSL = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'hlsl')
LIB = unreal.MaterialEditingLibrary
# These only work if the node or the material hears about them
QUIET = getattr(getattr(unreal, 'PropertyAccessChangeNotifyMode', None), 'NEVER', None)
LOUD = ('additional_outputs', 'shading_model')
SIZES = {1: 'CMOT_FLOAT1', 2: 'CMOT_FLOAT2', 3: 'CMOT_FLOAT3', 4: 'CMOT_FLOAT4'}


class Pin(object):
    """Output of a node and how many numbers it carries ('t2', 't3', 't2a' for textures)."""

    def __init__(self, node, output='', size=1):
        self.node, self.output, self.size = node, output, size


class Graph(object):
    """Small helper around one material. variant 0 is the usual way, 1 avoids nodes that some versions refuse."""

    def __init__(self, name, folder, textures, variant=0):
        self.name, self.textures, self.variant = name, textures, variant
        self.problems, self.customs, self.count, self.cache = [], [], 0, {}
        path = folder + '/' + name
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            self.material = unreal.EditorAssetLibrary.load_asset(path)
            self.clear()
        else:
            self.material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())

    def clear(self):
        if QUIET is not None:
            # Water without its output would be reported as an error in between
            self.material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_DEFAULT_LIT, QUIET)
        # Unreal 5.8 skips every second node while it deletes them all. What is left would break the new graph
        for _round in range(24):
            LIB.delete_all_material_expressions(self.material)
            if not LIB.get_num_material_expressions(self.material):
                return
        unreal.log_warning('BCS Living World: {} still has {} old nodes'.format(self.name, LIB.get_num_material_expressions(self.material)))

    # ---- basics

    def setp(self, target, names, value):
        """Sets the first property name that exists."""
        names = [names] if isinstance(names, str) else names
        for name in names:
            try:
                if QUIET is not None and self.variant == 0 and name not in LOUD:
                    # Every notice would translate the half finished material once more, that takes minutes
                    target.set_editor_property(name, value, QUIET)
                else:
                    target.set_editor_property(name, value)
                return True
            except Exception:
                continue
        unreal.log_warning('{}: property {} not found'.format(self.name, names))
        return False

    def settings(self, **values):
        for name, value in values.items():
            self.setp(self.material, name, value)

    def node(self, kind, **values):
        cls = getattr(unreal, 'MaterialExpression' + kind)
        made = LIB.create_material_expression(self.material, cls, -900 - 260 * (self.count % 4), 90 * self.count - 600)
        self.count += 1
        for name, value in values.items():
            self.setp(made, name, value)
        return made

    def wire(self, pin, target, names):
        names = [names] if isinstance(names, str) else names
        for name in names:
            if LIB.connect_material_expressions(pin.node, pin.output, target, name):
                return True
        self.problems.append('{}: {} not connected'.format(self.name, names[0]))
        return False

    def out(self, pin, slot):
        if not LIB.connect_material_property(pin.node, pin.output, getattr(unreal.MaterialProperty, slot)):
            self.problems.append('{}: {} not connected'.format(self.name, slot))

    def once(self, key, make):
        if key not in self.cache:
            self.cache[key] = make()
        return self.cache[key]

    # ---- inputs

    def uv(self, channel):
        return self.once('uv%d' % channel, lambda: Pin(self.node('TextureCoordinate', coordinate_index=channel), '', 2))

    def scalar(self, name, value=0.0):
        return self.once(name, lambda: Pin(self.node('ScalarParameter', parameter_name=name, default_value=value), '', 1))

    def vector(self, name, value=(0.0, 0.0, 0.0, 0.0), size=4):
        def make():
            node = self.node('VectorParameter', parameter_name=name, default_value=unreal.LinearColor(*value))
            if size == 3:
                return Pin(node, '', 3)
            both = self.node('AppendVector')
            self.wire(Pin(node, '', 3), both, 'A')
            self.wire(Pin(node, 'A', 1), both, 'B')
            return Pin(both, '', 4)
        return self.once('%s%d' % (name, size), make)

    def simple(self, kind, size, output='', **values):
        return self.once(kind + output, lambda: Pin(self.node(kind, **values), output, size))

    def texture(self, name, volume=False):
        def make():
            node = self.node('TextureObject')
            asset = unreal.EditorAssetLibrary.load_asset('{}/{}'.format(self.textures, name))
            if not asset:
                self.problems.append('{}: texture {} is missing'.format(self.name, name))
            self.setp(node, 'texture', asset)
            self.setp(node, 'sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            return Pin(node, '', 't3' if volume else 't2')
        return self.once(name, make)

    def texture_parameter(self, name, default, size='t2', sampler=None):
        def make():
            node = self.node('TextureObjectParameter', parameter_name=name)
            self.setp(node, 'texture', unreal.EditorAssetLibrary.load_asset('{}/{}'.format(self.textures, default)))
            self.setp(node, 'sampler_type', sampler or unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            return Pin(node, '', size)
        return self.once(name, make)

    def data(self, count, pixel):
        """Custom data of the instance. In the pixel shader it comes through the vertex shader."""
        def make():
            joined = None
            for index in range(count):
                part = Pin(self.node('PerInstanceCustomData', data_index=index, const_default_value=0.4), '', 1)
                if joined is None:
                    joined = part
                else:
                    both = self.node('AppendVector')
                    self.wire(joined, both, 'A')
                    self.wire(part, both, 'B')
                    joined = Pin(both, '', joined.size + 1)
            return self.through_vertex(joined) if pixel else joined
        return self.once('data%d%s' % (count, pixel), make)

    def through_vertex(self, pin):
        if self.variant == 1:
            return pin
        node = self.node('VertexInterpolator')
        self.wire(pin, node, ['VS', 'Input', ''])
        return Pin(node, '', pin.size)

    def near_origin(self, kind='WorldPosition', **values):
        """
        A place in the world as ordinary numbers: relative to Origin, which moves along with the camera. Far away from the origin of the world
        a plain vector parameter is off by a meter, that would draw the sea in blocks. So Origin comes in tiles, the way the engine counts.
        """
        def make():
            place = Pin(self.node(kind, **values), '', 3)
            if self.variant == 0:
                return self.custom(['near'], [('Place', place), ('Tile', self.vector('OriginTile', size=3)), ('Rest', self.vector('OriginRest', size=3))], helpers=False)['']
            origin = self.node('DoubleVectorParameter', parameter_name='Origin')
            mask = self.node('ComponentMask', r=True, g=True, b=True, a=False)
            self.wire(Pin(origin, '', 4), mask, ['', 'Input'])
            minus = self.node('Subtract')
            self.wire(place, minus, 'A')
            self.wire(Pin(mask, '', 3), minus, 'B')
            small = self.node('TruncateLWC')
            self.wire(Pin(minus, '', 3), small, ['Input', ''])
            return Pin(small, '', 3)
        return self.once('near' + kind, make)

    def repeating(self, size):
        """Place in the world in a pattern that repeats after size cm, so that large numbers of the world never reach the shader code."""
        def make():
            world = self.node('WorldPosition')
            self.setp(world, 'world_position_shader_offset', unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
            divide = self.node('Divide', const_b=size)
            self.wire(Pin(world, '', 3), divide, 'A')
            part = self.node('Frac')
            self.wire(Pin(divide, '', 3), part, ['', 'Input'])
            whole = self.node('Multiply', const_b=size)
            self.wire(Pin(part, '', 3), whole, 'A')
            return Pin(whole, '', 3)
        return self.once('repeating%g' % size, make)

    def surface(self):
        """Place on the surface before the waves move it."""
        return self.near_origin(world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)

    def plus(self, a, b):
        node = self.node('Add')
        self.wire(a, node, 'A')
        self.wire(b, node, 'B')
        return Pin(node, '', a.size)

    def times(self, a, b):
        node = self.node('Multiply')
        self.wire(a, node, 'A')
        self.wire(b, node, 'B')
        return Pin(node, '', a.size)

    # ---- code

    def custom(self, files, inputs, size=3, extra=(), replace=None, title=None, helpers=True):
        """One Custom node from the files. extra: more outputs as (name, size). Returns the pins by name, '' is the result."""
        code = ''
        for name in (['noise'] if helpers else []) + list(files):
            with open(os.path.join(HLSL, name + '.hlsl'), 'r', encoding='utf-8') as file:
                code += file.read().replace('\r\n', '\n') + '\n'
        for word, text in (replace or {}).items():
            code = code.replace(word, text)
        node = self.node('Custom')
        types = unreal.CustomMaterialOutputType
        self.setp(node, 'description', title or 'BCS ' + files[-1])
        self.setp(node, 'output_type', getattr(types, SIZES[size]))
        ins = []
        for name, _pin in inputs:
            entry = unreal.CustomInput()
            entry.set_editor_property('input_name', name)
            ins.append(entry)
        self.setp(node, 'inputs', ins)
        outs = []
        for name, width in extra:
            entry = unreal.CustomOutput()
            entry.set_editor_property('output_name', name)
            entry.set_editor_property('output_type', getattr(types, SIZES[width]))
            outs.append(entry)
        if outs:
            self.setp(node, 'additional_outputs', outs)
        self.setp(node, 'code', code)
        for name, pin in inputs:
            self.wire(pin, node, name)
        self.customs.append((self.name + '_' + files[-1], code, [(n, p.size) for n, p in inputs], size, list(extra)))
        result = {'': Pin(node, '', size)}
        for name, width in extra:
            result[name] = Pin(node, name, width)
        return result


def _enum(kind, name):
    return getattr(getattr(unreal, kind), name)


def _model_inputs(g):
    return [('Uv', g.uv(0)), ('Info', g.uv(1)), ('Part', g.uv(2))]


def _house(g, files, data, more=()):
    more, replace = list(more), {}
    # The other way does without own textures, houses matter more
    if g.variant == 0:
        with open(os.path.join(HLSL, 'surface.hlsl'), 'r', encoding='utf-8') as file:
            replace['//SURFACE'] = file.read().replace('\r\n', '\n')
        color = _enum('MaterialSamplerType', 'SAMPLERTYPE_COLOR')
        more += [
            ('World', g.repeating(100000.0)), ('SurfaceColor', g.texture_parameter('SurfaceColor', 'TA_LW_SurfaceColor', 't2a', color)),
            ('SurfaceDetail', g.texture_parameter('SurfaceDetail', 'TA_LW_SurfaceDetail', 't2a')), ('SurfaceList', g.texture_parameter('SurfaceList', 'TL_LW_SurfaceList')), ('OwnTextures', g.scalar('OwnTextures', 1.0)),
        ]
    made = g.custom(files, _model_inputs(g) + [
        ('Data', data), ('VertexNormal', g.simple('VertexNormalWS', 3)), ('Depth', g.simple('PixelDepth', 1)),
        ('Wetness', g.scalar('Wetness')), ('Snow', g.scalar('SnowCover')), ('Night', g.scalar('Night')), ('Awake', g.scalar('Awake', 0.5)), ('SunLight', g.scalar('SunLight', 10.0)),
    ] + list(more), 3, [('Rough', 1), ('Metal', 1), ('Glow', 3), ('WorldNormal', 3), ('Shade', 1)], replace=replace)
    g.out(made[''], 'MP_BASE_COLOR')
    g.out(made['Rough'], 'MP_ROUGHNESS')
    g.out(made['Metal'], 'MP_METALLIC')
    g.out(made['Glow'], 'MP_EMISSIVE_COLOR')
    g.out(made['WorldNormal'], 'MP_NORMAL')
    g.out(made['Shade'], 'MP_AMBIENT_OCCLUSION')


def building(g):
    g.settings(used_with_nanite=True, used_with_instanced_static_meshes=True, tangent_space_normal=False)
    _house(g, ['building'], g.data(3, True))


def city(g):
    """Real houses: many in one mesh, so house, light and wear come as the color of the corners instead of custom data."""
    g.settings(tangent_space_normal=False)
    _house(g, ['facade', 'building'], Pin(g.node('VertexColor'), '', 3), [('Panel', g.uv(3)), ('Place', Pin(g.node('VertexColor'), 'A', 1))])


def module(g):
    """Own materials of the building kits from Blender. kits.py makes an instance for each and fills the values in."""
    g.settings(used_with_nanite=True, used_with_instanced_static_meshes=True)
    samplers = unreal.MaterialSamplerType

    def sample(name, asset, sampler):
        node = g.node('TextureSampleParameter2D', parameter_name=name)
        g.setp(node, 'texture', unreal.EditorAssetLibrary.load_asset(asset))
        g.setp(node, 'sampler_type', sampler)
        g.wire(g.uv(0), node, ['UVs', 'Coordinates', ''])
        return node

    def mixed(name, value, size, asset, sampler):
        """The number, or the texture if the instance has one."""
        node = g.node('LinearInterpolate')
        g.wire(value, node, 'A')
        g.wire(Pin(sample(name + 'Map', asset, sampler), 'RGB' if size == 3 else 'R', size), node, 'B')
        g.wire(g.scalar('Use' + name + 'Map'), node, 'Alpha')
        return Pin(node, '', size)

    colors, numbers = '/Engine/EngineResources/DefaultTexture', g.textures + '/T_LW_Foam'
    g.out(mixed('Color', g.vector('Color', (0.5, 0.5, 0.5, 1.0), 3), 3, colors, samplers.SAMPLERTYPE_COLOR), 'MP_BASE_COLOR')
    g.out(mixed('Roughness', g.scalar('Roughness', 0.7), 1, numbers, samplers.SAMPLERTYPE_LINEAR_COLOR), 'MP_ROUGHNESS')
    g.out(mixed('Metallic', g.scalar('Metallic'), 1, numbers, samplers.SAMPLERTYPE_LINEAR_COLOR), 'MP_METALLIC')
    g.out(mixed('Emission', g.vector('Emission', size=3), 3, colors, samplers.SAMPLERTYPE_COLOR), 'MP_EMISSIVE_COLOR')
    g.out(Pin(sample('NormalMap', '/Engine/EngineMaterials/DefaultNormal', samplers.SAMPLERTYPE_NORMAL), 'RGB', 3), 'MP_NORMAL')


def painted(g):
    """Materials from the app Gebäude-Studio: three pictures the way Substance Painter exports them for Unreal. paint.py makes an instance for each."""
    g.settings(used_with_nanite=True, used_with_instanced_static_meshes=True, tangent_space_normal=False)
    samplers = unreal.MaterialSamplerType
    normal = g.simple('VertexNormalWS', 3)
    made = g.custom(['painted_uv'], _model_inputs(g) + [('Data', g.data(3, True)), ('VertexNormal', normal), ('World', g.repeating(100000.0)), ('Size', g.scalar('Size', 2.0))],
                    2, [('Shade', 1), ('Across', 3), ('Down', 3), ('OnWorld', 1)], helpers=False)

    def sample(name, asset, sampler):
        node = g.node('TextureSampleParameter2D', parameter_name=name)
        g.setp(node, 'texture', unreal.EditorAssetLibrary.load_asset(asset))
        g.setp(node, 'sampler_type', sampler)
        g.wire(made[''], node, ['UVs', 'Coordinates', ''])
        return node

    def constant(value):
        return Pin(g.node('Constant', r=value), '', 1)

    def or_else(value, pin, switch):
        """The number as long as the instance has no picture."""
        node = g.node('LinearInterpolate')
        g.wire(value, node, 'A')
        g.wire(pin, node, 'B')
        g.wire(g.scalar(switch), node, 'Alpha')
        return Pin(node, '', pin.size)

    color = Pin(sample('ColorMap', '/Engine/EngineResources/DefaultTexture', samplers.SAMPLERTYPE_COLOR), 'RGB', 3)
    g.out(g.times(or_else(Pin(g.node('Constant3Vector', constant=unreal.LinearColor(1.0, 1.0, 1.0, 1.0)), '', 3), color, 'UseColorMap'), g.vector('Tint', (1.0, 1.0, 1.0, 1.0), 3)), 'MP_BASE_COLOR')
    orm = sample('OrmMap', g.textures + '/T_LW_Foam', samplers.SAMPLERTYPE_LINEAR_COLOR)
    g.out(g.times(or_else(constant(1.0), Pin(orm, 'R', 1), 'UseOrmMap'), made['Shade']), 'MP_AMBIENT_OCCLUSION')
    g.out(or_else(constant(0.8), Pin(orm, 'G', 1), 'UseOrmMap'), 'MP_ROUGHNESS')
    g.out(or_else(constant(0.0), Pin(orm, 'B', 1), 'UseOrmMap'), 'MP_METALLIC')
    lean = Pin(sample('NormalMap', '/Engine/EngineMaterials/DefaultNormal', samplers.SAMPLERTYPE_NORMAL), 'RGB', 3)
    turned = g.custom(['painted_normal'], [('Lean', lean), ('VertexNormal', normal), ('Across', made['Across']), ('Down', made['Down']), ('OnWorld', made['OnWorld'])], 3, helpers=False)
    g.out(turned[''], 'MP_NORMAL')


def foliage(g):
    g.settings(used_with_nanite=True, used_with_instanced_static_meshes=True, tangent_space_normal=False, two_sided=True,
               shading_model=_enum('MaterialShadingModel', 'MSM_TWO_SIDED_FOLIAGE'))
    g.setp(g.material, ['max_world_position_offset_displacement'], 160.0)
    tree_v = g.simple('PerInstanceRandom', 1)
    made = g.custom(['foliage'], _model_inputs(g) + [
        ('Tree', g.through_vertex(tree_v)), ('VertexNormal', g.simple('VertexNormalWS', 3)), ('Depth', g.simple('PixelDepth', 1)), ('Facing', g.simple('TwoSidedSign', 1)),
        ('Wetness', g.scalar('Wetness')), ('Snow', g.scalar('SnowCover')), ('Autumn', g.scalar('Autumn')),
    ], 3, [('Rough', 1), ('Through', 3), ('WorldNormal', 3), ('Shade', 1)])
    # Place in a pattern of 90 m that repeats, so that large numbers of the world never reach the shader code
    world = g.node('WorldPosition')
    g.setp(world, 'world_position_shader_offset', unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    mask = g.node('ComponentMask', r=True, g=True, b=False, a=False)
    g.wire(Pin(world, '', 3), mask, ['', 'Input'])
    divide = g.node('Divide', const_b=9000.0)
    g.wire(Pin(mask, '', 2), divide, 'A')
    part = g.node('Frac')
    g.wire(Pin(divide, '', 2), part, ['', 'Input'])
    wind = g.custom(['foliage_wind'], [
        ('Info', g.uv(1)), ('Part', g.uv(2)), ('Tree', tree_v), ('Place', Pin(part, '', 2)), ('Time', g.simple('Time', 1)),
        ('Wind', g.vector('WindDirection', (1.0, 0.0, 5.0, 0.0), 3)), ('VertexNormal', g.simple('VertexNormalWS', 3)),
    ])
    g.out(made[''], 'MP_BASE_COLOR')
    g.out(made['Rough'], 'MP_ROUGHNESS')
    g.out(made['Through'], 'MP_SUBSURFACE_COLOR')
    g.out(made['WorldNormal'], 'MP_NORMAL')
    g.out(made['Shade'], 'MP_AMBIENT_OCCLUSION')
    g.out(wind[''], 'MP_WORLD_POSITION_OFFSET')


def ocean(g):
    # The output comes first: a material of this kind without it does not compile, and the log would name an error that is none
    water = g.node('SingleLayerWaterMaterialOutput')
    g.settings(shading_model=_enum('MaterialShadingModel', 'MSM_SINGLE_LAYER_WATER'), tangent_space_normal=False)
    waves = [('Wave%d' % i, g.vector('Wave_%d' % i, (0.001, 0.0, 0.0, 0.0))) for i in range(32)]
    words = {'WAVES': ', '.join(name for name, _pin in waves)}
    # The grid follows the camera in small steps, the component itself stays where it is for a kilometer or two
    shift = g.vector('GridShift', size=3)
    place, camera, state = g.plus(g.surface(), shift), g.near_origin('CameraPositionWS'), g.vector('SeaState', (6.0, 1.0, 0.0, 1.0))
    sim, press = g.vector('SimPlace'), g.texture_parameter('SimPress', 'T_LW_Foam')
    track, wake_rise, wake_map = g.vector('WakePlace'), g.vector('WakeRise', (1.0, 1.0, 0.0, 0.0)), g.texture_parameter('WakeMap', 'T_LW_Foam')
    hull = [('Hull', g.vector('Hull', (0.0, 0.0, 1.0, 0.0))), ('HullShape', g.texture_parameter('HullShape', 'T_LW_Foam')), ('HullSpan', g.vector('HullSpan')), ('HullLean', g.vector('HullLean'))]
    moved = g.custom(['hull', 'ocean_wpo'], [('P', place), ('Camera', camera), ('State', state), ('SimPlace', sim), ('SimHeight', g.vector('SimHeight', (0.0, 30.0, 0.0, 0.0), 3)), ('SimPress', press),
        ('WakePlace', track), ('WakeRise', wake_rise), ('WakeMap', wake_map)] + hull + waves, replace=words)
    g.out(g.plus(moved[''], shift), 'MP_WORLD_POSITION_OFFSET')
    depth = g.simple('PixelDepth', 1)
    ground = g.simple('SceneDepthWithoutWater', 1, fallback_depth=100000.0)
    under = g.node('Subtract')
    g.wire(ground, under, 'A')
    g.wire(depth, under, 'B')
    made = g.custom(['hull', 'ocean'], [
        ('P', place), ('Camera', camera), ('Eyeward', g.simple('CameraVectorWS', 3)), ('Depth', depth), ('Under', Pin(under, '', 1)), ('State', state),
        ('WindWay', g.vector('WindDirection', (1.0, 0.0, 0.0, 0.0), 3)), ('SmallA', g.vector('SmallA')), ('SmallB', g.vector('SmallB')), ('SmallC', g.vector('SmallC')),
        ('TurnA', g.vector('TurnA', (1.0, 0.0, 0.0, 0.0))), ('TurnB', g.vector('TurnB', (1.0, 0.0, 0.0, 0.0))), ('TurnC', g.vector('TurnC', (1.0, 0.0, 0.0, 0.0))),
        ('FoamPlace', g.vector('FoamOffset')), ('FoamAmount', g.scalar('FoamAmount', 0.0)), ('SunWay', g.vector('SunWay', (0.0, 0.7, 0.7, 0.0), 3)),
        ('Ripples', g.texture('T_LW_WaterWaves', True)), ('Foam', g.texture('T_LW_Foam')),
        ('SimPlace', sim), ('SimLook', g.vector('SimLook', (0.0, 0.0, 0.0, 0.002))), ('SimFlow', g.texture_parameter('SimFlow', 'T_LW_Foam')), ('SimPress', press),
        ('SimRise', g.vector('SimRise', (2.0, 40.0, 0.0, 0.0), 3)), ('Map', g.texture('T_LW_WeatherMap')), ('MapPlace', g.vector('MapOffset')), ('CloudSky', g.vector('CloudSky', size=3)),
        ('Lace', g.texture_parameter('Lace', 'T_LW_Foam')), ('LacePlace', g.vector('LacePlace', (0.0, 0.0, 0.001, 1.0))), ('LaceLook', g.vector('LaceLook')), ('LaceShare', g.vector('LaceShare')),
        ('SideFoam', g.texture_parameter('SideFoam', 'T_LW_Foam')), ('SidePlace', g.vector('SidePlace')), ('TrailFoam', g.texture_parameter('TrailFoam', 'T_LW_Foam')), ('TrailPlace', g.vector('TrailPlace')),
        ('WakePlace', track), ('WakeRise', wake_rise), ('WakeLook', g.vector('WakeLook', (0.001, 1.7, 0.014, 0.0), 3)), ('WakeMap', wake_map),
    ] + hull + waves, 3, [('Coverage', 1), ('Rough', 1), ('WorldNormal', 3), ('Lift', 1), ('Thick', 1), ('Behind', 1), ('Phase', 1)], replace=words)
    g.out(made[''], 'MP_BASE_COLOR')
    g.out(made['Coverage'], 'MP_OPACITY')
    g.out(made['Rough'], 'MP_ROUGHNESS')
    g.out(made['WorldNormal'], 'MP_NORMAL')
    g.out(Pin(g.node('Constant', r=0.255), '', 1), 'MP_SPECULAR')
    # The numbers of the runtime are per meter, the node wants them per centimeter
    share = g.node('Multiply', const_b=0.01)
    g.wire(made['Thick'], share, 'A')
    absorb = g.times(g.vector('Absorption', (0.35, 0.07, 0.05, 0.0), 3), Pin(share, '', 1))
    spread = g.times(g.vector('Scattering', (0.003, 0.012, 0.013, 0.0), 3), made['Lift'])
    g.wire(g.times(spread, Pin(share, '', 1)), water, ['ScatteringCoefficients', 'Scattering Coefficients'])
    g.wire(absorb, water, ['AbsorptionCoefficients', 'Absorption Coefficients'])
    g.wire(made['Phase'], water, ['PhaseG', 'Phase G'])
    g.wire(made['Behind'], water, ['ColorScaleBehindWater', 'Color Scale Behind Water'])


def wake(g):
    """Not on any mesh: the runtime draws it from one picture into the next, see LivingWake.cpp."""
    g.settings(shading_model=_enum('MaterialShadingModel', 'MSM_UNLIT'), allow_negative_emissive_color=True)
    made = g.custom(['hull', 'wake'], [
        ('Uv', g.uv(0)), ('Before', g.texture_parameter('Before', 'T_LW_Foam')), ('Shift', g.vector('Shift', (0.0, 0.0, 0.001, 1.0))),
        ('Hull', g.vector('Hull', (512.0, 512.0, 1.0, 0.0))), ('HullBefore', g.vector('HullBefore', (512.0, 512.0, 1.0, 0.0))),
        ('HullShape', g.texture_parameter('HullShape', 'T_LW_Foam')), ('HullSpan', g.vector('HullSpan')), ('HullLook', g.vector('HullLook', (64.0, 0.0, -1000.0, 1000.0))),
        ('Step', g.vector('Step', (0.0166, 6.0, 0.0, 0.0), 3)), ('Bow', g.vector('Bow')),
    ], helpers=False)
    g.out(made[''], 'MP_EMISSIVE_COLOR')


def ship_foam(g):
    """Like the waves of the ship: drawn from one picture into the next, see LivingFoam.cpp. Two of them, the foam beside the hull and the trail."""
    g.settings(shading_model=_enum('MaterialShadingModel', 'MSM_UNLIT'))
    made = g.custom(['hull', 'foam'], [
        ('Uv', g.uv(0)), ('Before', g.texture_parameter('Before', 'T_LW_Foam')), ('Shift', g.vector('Shift', (0.0, 0.0, 0.001, 1.0))),
        ('Hull', g.vector('Hull', (512.0, 512.0, 1.0, 0.0))), ('HullShape', g.texture_parameter('HullShape', 'T_LW_Foam')), ('HullSpan', g.vector('HullSpan')),
        ('HullLook', g.vector('HullLook', (64.0, 0.0, -1000.0, 1000.0))), ('Wide', g.vector('Wide', (100.0, 100.0, 0.0, 1.0))), ('Under', g.scalar('Under', 100.0)),
        ('Life', g.vector('Life')), ('Eddy', g.vector('Eddy', (0.0, 0.0, 0.001, 0.0))), ('Foam', g.texture('T_LW_Foam')), ('Seed', g.scalar('Seed', 0.0)), ('Tear', g.vector('Tear', (1.0, 0.0, 1.0, 0.0))), ('Bow', g.vector('Bow', size=3)),
    ], 1, helpers=False)
    g.out(made[''], 'MP_EMISSIVE_COLOR')


def cloud(g):
    g.settings(material_domain=_enum('MaterialDomain', 'MD_VOLUME'), blend_mode=_enum('BlendMode', 'BLEND_ADDITIVE'), used_with_volumetric_cloud=True)
    high = None
    sample = g.node('CloudSampleAttribute')
    for name in ('NormAltitudeInLayer', 'Norm Altitude In Layer', 'NormalizedAltitudeInLayer'):
        # Only to find out how this version calls the output
        probe = g.once('probe', lambda: g.node('Abs'))
        if LIB.connect_material_expressions(sample, name, probe, ''):
            high = Pin(probe, '', 1)
            break
    if high is None:
        g.problems.append('M_LW_Cloud: height in the layer not found')
        high = Pin(g.node('Constant', r=0.4), '', 1)
    made = g.custom(['cloud'], [
        ('P', g.near_origin()), ('High', high), ('ShapePlace', g.vector('ShapeOffset')), ('DetailPlace', g.vector('DetailOffset')), ('MapPlace', g.vector('MapOffset')),
        ('State', g.vector('CloudState', (0.4, 0.5, 0.0, 0.0))), ('Flash', g.vector('Flash')), ('Air', _air(g)),
        ('Shape', g.texture('T_LW_CloudShape', True)), ('Detail', g.texture('T_LW_CloudDetail', True)), ('Map', g.texture('T_LW_WeatherMap')),
    ], 1, [('White', 1), ('Glow', 3), ('Dark', 1)])
    g.out(made[''], 'MP_SUBSURFACE_COLOR')
    g.out(made['White'], 'MP_BASE_COLOR')
    g.out(made['Glow'], 'MP_EMISSIVE_COLOR')
    g.out(made['Dark'], 'MP_AMBIENT_OCCLUSION')
    advanced = g.node('VolumetricAdvancedMaterialOutput')
    for names, value in ((['const_phase_g', 'phase_g'], 0.72), (['const_phase_g2', 'phase_g2'], -0.22), (['const_phase_blend', 'phase_blend'], 0.35), ('per_sample_phase_evaluation', False),
                         ('multi_scattering_approximation_octave_count', 1), ('const_multi_scattering_contribution', 0.65), ('const_multi_scattering_occlusion', 0.35),
                         ('const_multi_scattering_eccentricity', 0.5), ('ground_contribution', False)):
        g.setp(advanced, names, value)


def mist(g):
    g.settings(material_domain=_enum('MaterialDomain', 'MD_VOLUME'), blend_mode=_enum('BlendMode', 'BLEND_ADDITIVE'))
    made = g.custom(['mist'], [
        ('P', g.near_origin()), ('Eye', g.vector('MistEye', size=3)), ('Place', g.vector('MistPlace', (0.0, 0.0, 0.0, 0.00025))), ('Place2', g.vector('MistPlace2', (0.0, 0.0, 0.00015, 0.6))), ('State', g.vector('MistState', (0.0, 300.0, 0.5, 40000.0))),
        ('Detail', g.texture('T_LW_CloudDetail', True)), ('SimPlace', g.vector('SimPlace')), ('SimFlow', g.texture_parameter('SimFlow', 'T_LW_Foam')), ('SimPush', g.scalar('SimPush', 0.0)),
    ], 1, [('White', 1)])
    g.out(made[''], 'MP_SUBSURFACE_COLOR')
    g.out(made['White'], 'MP_BASE_COLOR')


def sky(g):
    g.settings(shading_model=_enum('MaterialShadingModel', 'MSM_UNLIT'), is_sky=True, two_sided=True)
    away = g.node('Multiply', const_b=-1.0)
    g.wire(g.simple('CameraVectorWS', 3), away, 'A')
    made = g.custom(['sky'], [
        ('Ray', Pin(away, '', 3)), ('Sky', g.simple('SkyAtmosphereViewLuminance', 3)), ('Disk', g.simple('SkyAtmosphereLightDiskLuminance', 3)),
        ('North', g.vector('StarNorth', (1.0, 0.0, 0.0, 0.0), 3)), ('East', g.vector('StarEast', (0.0, 1.0, 0.0, 0.0), 3)), ('Up', g.vector('StarUp', (0.0, 0.0, 1.0, 0.0), 3)),
        ('Sun', g.vector('SunDirection', (0.0, 0.7, 0.7, 0.0), 3)), ('Moon', g.vector('MoonDirection', (0.0, 0.0, -1.0, 0.5))),
        ('Night', g.scalar('Night')), ('Clear', g.scalar('Clear', 1.0)), ('SunLight', g.scalar('SunLight', 10.0)), ('Time', g.simple('Time', 1)),
        ('Stars', g.texture('T_LW_Stars')), ('Map', g.texture('T_LW_WeatherMap')),
    ])
    g.out(made[''], 'MP_EMISSIVE_COLOR')


def _air(g):
    return g.simple('SkyAtmosphereDistantLightScatteredLuminance', 3)


def rain(g):
    g.settings(shading_model=_enum('MaterialShadingModel', 'MSM_UNLIT'), blend_mode=_enum('BlendMode', 'BLEND_TRANSLUCENT'), two_sided=True)
    seed, more, state = g.uv(1), g.uv(2), g.vector('RainState', (0.5, 0.0, 1.0, 0.0))
    first = g.node('ComponentMask', r=True, g=False, b=False, a=False)
    g.wire(more, first, ['', 'Input'])
    place = g.node('AppendVector')
    g.wire(seed, place, 'A')
    g.wire(Pin(first, '', 1), place, 'B')
    second = g.node('ComponentMask', r=False, g=True, b=False, a=False)
    g.wire(more, second, ['', 'Input'])
    rand = Pin(second, '', 1)
    moved = g.custom(['rain_wpo'], [
        ('Corner', g.uv(0)), ('Seed', Pin(place, '', 3)), ('Rand', rand), ('Way', g.vector('RainWay', size=3)), ('Eye', g.vector('RainCamera', size=3)),
        ('Velocity', g.vector('RainVelocity', (100.0, 0.0, -900.0, 0.0), 3)), ('State', state), ('Grid', g.vector('CoverGrid', (0.0, 0.0, 0.0003, 0.0), 3)), ('Space', g.vector('CoverSpace', (0.0, 0.0, 1.0, 0.0))),
        ('Roof', g.scalar('CoverHeight', -1000000.0)), ('Cover', g.texture_parameter('Cover', 'T_LW_Stars')),
    ])
    made = g.custom(['rain'], [('Corner', g.uv(0)), ('Rand', rand), ('State', state), ('Depth', g.simple('PixelDepth', 1)), ('Air', _air(g))], 3, [('Cover', 1)])
    g.out(moved[''], 'MP_WORLD_POSITION_OFFSET')
    g.out(made[''], 'MP_EMISSIVE_COLOR')
    g.out(made['Cover'], 'MP_OPACITY')


def splash(g):
    g.settings(shading_model=_enum('MaterialShadingModel', 'MSM_UNLIT'), blend_mode=_enum('BlendMode', 'BLEND_TRANSLUCENT'), two_sided=True, used_with_instanced_static_meshes=True)
    made = g.custom(['splash'], [('Uv', g.uv(0)), ('Part', g.uv(2)), ('Data', g.data(2, True)), ('Air', _air(g))], 3, [('Cover', 1)])
    g.out(made[''], 'MP_EMISSIVE_COLOR')
    g.out(made['Cover'], 'MP_OPACITY')


def _along_ship(g, pin):
    """An offset in the space of the model, so the engine also knows it for the frame before and can tell how fast the water moves."""
    node = g.node('Transform')
    g.setp(node, 'transform_source_type', unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    g.setp(node, 'transform_type', _enum('MaterialVectorCoordTransform', 'TRANSFORM_WORLD'))
    g.wire(pin, node, ['', 'Input'])
    return Pin(node, '', 3)


def _part(g, pin, first):
    node = g.node('ComponentMask', r=first, g=not first, b=False, a=False)
    g.wire(pin, node, ['', 'Input'])
    return Pin(node, '', 1)


def _bow(g):
    return [('Size', g.vector('BowSize', (200.0, 600.0, 3000.0, 0.8))), ('Tall', g.vector('BowTall', (0.0, 0.0, 1.0, 1.0)))]


def _bow_hull(g):
    return [('HullShape', g.texture_parameter('HullShape', 'T_LW_Foam')), ('HullSpan', g.vector('HullSpan')), ('HullLean', g.vector('HullLean')), ('Root', g.scalar('BowRoot'))]


def bow_wave(g):
    """The sheet of water at the bow. Solid with a dithered edge, see bow_dither.hlsl."""
    g.settings(blend_mode=_enum('BlendMode', 'BLEND_MASKED'), two_sided=True, tangent_space_normal=False, opacity_mask_clip_value=0.5)
    waves = [('Wave%d' % i, g.vector('Wave_%d' % i, (0.001, 0.0, 0.0, 0.0))) for i in range(32)]
    side, flow, foam, hull = _part(g, g.uv(1), True), g.vector('BowFlow', (0.0, 0.0011, 1.0, 0.0)), g.texture('T_LW_Foam'), g.vector('Hull', (0.0, 0.0, 1.0, 0.0))
    moved = g.custom(['bow', 'bow_wpo'], [('Uv', g.uv(0)), ('Side', side), ('Hull', hull), ('State', g.vector('SeaState', (6.0, 1.0, 0.0, 1.0))), ('Flow', flow), ('Foam', foam),
        ('WakePlace', g.vector('WakePlace')), ('WakeRise', g.vector('WakeRise', (1.0, 1.0, 0.0, 0.0))), ('WakeMap', g.texture_parameter('WakeMap', 'T_LW_Foam'))] + _bow(g) + _bow_hull(g) + waves,
        replace={'WAVES': ', '.join(name for name, _pin in waves)})
    made = g.custom(['bow', 'bow_wave'], [('Uv', g.uv(0)), ('Side', side), ('Course', g.vector('BowCourse', (1.0, 0.0, 0.0, 0.0), 3)), ('Eyeward', g.simple('CameraVectorWS', 3)), ('Flow', flow), ('Foam', foam),
        ('Depth', g.simple('PixelDepth', 1)), ('Deep', g.vector('DeepColor', (0.012, 0.045, 0.075, 0.0), 3))] + _bow(g) + _bow_hull(g)[:3], 3, [('Rough', 1), ('WorldNormal', 3), ('Cover', 1)])
    mask = g.custom(['bow_dither'], [('Cover', made['Cover'])], 1, helpers=False)
    g.out(_along_ship(g, moved['']), 'MP_WORLD_POSITION_OFFSET')
    g.out(made[''], 'MP_BASE_COLOR')
    g.out(made['Rough'], 'MP_ROUGHNESS')
    g.out(made['WorldNormal'], 'MP_NORMAL')
    g.out(Pin(g.node('Constant', r=0.255), '', 1), 'MP_SPECULAR')
    g.out(mask[''], 'MP_OPACITY_MASK')


def bow_spray(g):
    """Drops at the bow, on ABcsBowSpray. The graphics card lets them fly. Lit by the scene without a direction, so they do not glow in a storm or at night."""
    g.settings(blend_mode=_enum('BlendMode', 'BLEND_TRANSLUCENT'), two_sided=True, translucency_lighting_mode=_enum('TranslucencyLightingMode', 'TLM_VOLUMETRIC_NON_DIRECTIONAL'))
    corner, seed = g.uv(0), g.uv(1)
    moved = g.custom(['bow', 'bow_spray_wpo'], [('Corner', corner), ('SeedA', seed), ('SeedB', g.uv(2)), ('Eye', g.vector('SprayEye', size=3)), ('Water', g.vector('SprayWater', size=3)),
        ('Fly', g.vector('SprayFly')), ('Air', g.vector('SprayAir'))] + _bow(g) + _bow_hull(g), 3, [('Life', 1)])
    made = g.custom(['bow_spray'], [('Corner', corner), ('SeedA', seed), ('Life', g.through_vertex(moved['Life']))], 3, [('Cover', 1)])
    g.out(_along_ship(g, moved['']), 'MP_WORLD_POSITION_OFFSET')
    g.out(made[''], 'MP_BASE_COLOR')
    g.out(Pin(g.node('Constant', r=1.0), '', 1), 'MP_ROUGHNESS')
    g.out(Pin(g.node('Constant', r=0.0), '', 1), 'MP_SPECULAR')
    g.out(made['Cover'], 'MP_OPACITY')


def animal(g):
    g.settings(used_with_instanced_static_meshes=True, two_sided=True)
    first = g.node('ComponentMask', r=True, g=False, b=False, a=False)
    g.wire(g.uv(2), first, ['', 'Input'])
    sea = Pin(first, '', 1)
    source = unreal.MaterialVectorCoordTransformSource
    axes = []
    for axis in ((0.0, 0.0, 1.0), (0.0, 1.0, 0.0)):
        fixed = g.node('Constant3Vector', constant=unreal.LinearColor(axis[0], axis[1], axis[2], 0.0))
        turn = g.node('Transform')
        g.setp(turn, 'transform_source_type', getattr(source, 'TRANSFORMSOURCE_INSTANCE' if g.variant == 0 else 'TRANSFORMSOURCE_LOCAL', source.TRANSFORMSOURCE_LOCAL))
        g.setp(turn, 'transform_type', _enum('MaterialVectorCoordTransform', 'TRANSFORM_WORLD'))
        g.wire(Pin(fixed, '', 3), turn, ['', 'Input'])
        axes.append(Pin(turn, '', 3))
    moved = g.custom(['animal_wpo'], [('Info', g.uv(1)), ('Sea', sea), ('Data', g.data(4, False)), ('Up', axes[0]), ('Side', axes[1]), ('Time', g.simple('Time', 1))])
    made = g.custom(['animal'], [('Uv', g.uv(0)), ('Info', g.uv(1)), ('Sea', sea)], 3, [('Rough', 1)])
    g.out(moved[''], 'MP_WORLD_POSITION_OFFSET')
    g.out(made[''], 'MP_BASE_COLOR')
    g.out(made['Rough'], 'MP_ROUGHNESS')


def bolt(g):
    g.settings(shading_model=_enum('MaterialShadingModel', 'MSM_UNLIT'), blend_mode=_enum('BlendMode', 'BLEND_ADDITIVE'), two_sided=True)
    made = g.custom(['bolt'], [('Info', g.uv(1)), ('Glow', g.scalar('Glow', 100.0))])
    g.out(made[''], 'MP_EMISSIVE_COLOR')


MAKERS = [
    ('M_LW_Building', building), ('M_LW_City', city), ('M_LW_Module', module), ('M_LW_Painted', painted), ('M_LW_Foliage', foliage), ('M_LW_Ocean', ocean), ('M_LW_Wake', wake), ('M_LW_ShipFoam', ship_foam), ('M_LW_Cloud', cloud), ('M_LW_Sky', sky), ('M_LW_Mist', mist),
    ('M_LW_Rain', rain), ('M_LW_Splash', splash), ('M_LW_BowWave', bow_wave), ('M_LW_BowSpray', bow_spray), ('M_LW_Animal', animal), ('M_LW_Bolt', bolt),
]


def make(name, maker, folder, textures, variants=(0, 1)):
    """Builds one material. If the usual way does not compile, it tries the other one. Returns the problems."""
    problems = []
    for variant in variants:
        try:
            graph = Graph(name, folder, textures, variant)
            maker(graph)
            # What the log said about this material before is about a half finished one, see watch.py
            unreal.log('BCS Living World: compiles {}'.format(name))
            errors = LIB.recompile_material(graph.material)
            problems = graph.problems + ['{}: {}'.format(name, error) for error in (errors or [])]
        except Exception as error:
            problems = ['{}: {}'.format(name, error)]
        if not problems:
            break
        for problem in problems:
            unreal.log_warning('BCS Living World ({}): {}'.format(variant, problem))
    return problems
