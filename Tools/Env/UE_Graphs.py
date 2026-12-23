"""PCG graphs of the city vegetation and litter: /Game/Obolon/PCG/PCG_*. Run by Tools/Env/Import.ps1 -Step Graphs.
Each graph is a short chain that can be read and tuned in the editor:
    Obolon Cell Points -> filters by territory, distance to walls and to the carriageway -> Density Filter (patches) -> Transform Points -> Static Mesh Spawner
The points come from the cell data (Source/Obolon/ObolonEnvironment.cpp), so buildings, water, roads and the underpass openings are excluded before the graph starts.
Rejected points with the reason leave the source node through its second pin, Excluded.
"""
import unreal as u
E, T = u.EditorAssetLibrary, u.ObolonEnvTools
tools = u.AssetToolsHelpers.get_asset_tools()
ROOT, LOG = '/Game/Obolon/PCG', 'Obolon env: '
bad = []
# Same numbers as ESurface and EZone in ObolonEnvironment.h, tables in Tools/Env/surfaces.py
GROUND, LAWN, WOOD, PATH, ROAD, PAVED, SAND, PLAY, FLOWER, YARD, LOW = 1, 2, 3, 4, 5, 6, 9, 10, 11, 13, 14
STREET, COURT, COMMERCIAL, INDUSTRIAL, PARK, QUAY, METRO, MARKET = range(8)


def mesh(name):
    for cat in ('Vegetation/Trees', 'Vegetation/Bushes', 'Vegetation/Grass', 'Vegetation/Weeds', 'Vegetation/DeadVegetation', 'Props/Garbage', 'Props/Debris'):
        p = f'{ROOT[:-4]}/{cat}/{name}'
        if E.does_asset_exist(p): return E.load_asset(p)
    bad.append(name); return None


class Graph:
    def __init__(self, name, note):
        p = f'{ROOT}/{name}'
        if E.does_asset_exist(p): E.delete_asset(p)
        self.name, self.g = name, tools.create_asset(name, ROOT, u.PCGGraph, None)
        self.g.set_editor_property('description', note); self.row = 0

    def node(self, cls, x, title='', **props):
        n, s = self.g.add_node_of_type(cls)
        for k, v in props.items(): s.set_editor_property(k, v)
        T.move_node(n, x * 280, self.row * 260, title or 'None'); return n, s

    def points(self, **p):
        n, s = self.node(u.PCGObolonPointsSettings, 0, **p); return n

    def chain(self, src, filters, density, scale, meshes, tilt=0., far=0., shadow=False, solid=False, material=None, category='', src_pin='Out', turn=True):
        """One row of the graph: filters, patches, size, meshes. filters: (attribute, min, max, integer)."""
        x, last, pin = 1, src, src_pin
        for attr, lo, hi, integer in filters:
            n, s = self.node(u.PCGAttributeFilteringRangeSettings, x, f'{attr} {lo:g}..{hi:g}')
            if not T.set_range(s, attr, lo, hi, integer): bad.append(self.name + ' ' + attr)
            self.g.add_edge(last, pin, n, 'In'); last, pin = n, 'InsideFilter'; x += 1
        if density:
            n, s = self.node(u.PCGDensityFilterSettings, x, lower_bound=density[0], upper_bound=density[1]); self.g.add_edge(last, pin, n, 'In'); last, pin = n, 'Out'; x += 1
        if scale or tilt:
            n, s = self.node(u.PCGTransformPointsSettings, x, scale_min=u.Vector(*[scale[0]] * 3), scale_max=u.Vector(*[scale[1]] * 3), uniform_scale=True,
                             rotation_min=u.Rotator(-tilt, -tilt, -180 if turn else 0), rotation_max=u.Rotator(tilt, tilt, 180 if turn else 0)); self.g.add_edge(last, pin, n, 'In'); last, pin = n, 'Out'; x += 1
        n, s = self.node(u.PCGStaticMeshSpawnerSettings, x); mat = E.load_asset(f'/Game/Obolon/Materials/{material}') if material else None
        for row in meshes:
            cat, name, w = row if len(row) == 3 else ('', *row); m = mesh(name)
            if m and not T.add_mesh(s, category or 'None', cat, m, w, far, shadow, solid, mat): bad.append(self.name + ' ' + name)
        self.g.add_edge(last, pin, n, 'In'); self.g.add_edge(n, 'Out', self.g.get_output_node(), 'Out'); self.row += 1
        return n

    def save(self):
        if not E.save_asset(f'{ROOT}/{self.name}', False): bad.append(self.name + ' save')
        u.log(f'{LOG}{self.name}: rows {self.row}')


Zone = lambda a, b: ('Zone', a, b, True)
Surf = lambda a, b: ('Surface', a, b, True)
Wall = lambda a, b: ('WallDist', a, b, False)
Road = lambda a, b: ('RoadDist', a, b, False)
Pick = lambda a, b: ('Pick', a, b, False)
VEG, SURFACE = u.ObolonPointSource.VEGETATION, u.ObolonPointSource.SURFACE
KINDS = ('birch', 'chestnut', 'lime', 'maple', 'poplar')
both = [(k, f'SM_Tree_{k.capitalize()}_{v}', 1) for k in KINDS for v in 'AB']

g = Graph('PCG_Trees', 'Trees of Geo/Vegetation.csv: position, species and height are taken as they are. 82 % healthy, 11 % dry crowns, 7 % dead trunks (street trees keep their place and height).')
p = g.points(source=VEG, salt=1, nominal_height=10.)
g.chain(p, [], (.18, 1.), None, both, shadow=True, solid=True, category='Species')
g.chain(p, [], (.07, .18), None, both, shadow=True, solid=True, material='MI_EnvFoliageDry', category='Species')
g.chain(p, [], (0., .07), None, [(k, n, w) for k in KINDS for n, w in (('SM_Dead_Tree_A', 2), ('SM_Dead_Tree_B', 1))], shadow=True, solid=True, category='Species')
g.save()

g = Graph('PCG_Shrubs', 'Shrubs of Geo/Vegetation.csv plus sparse added bushes along house walls and in overgrown green areas.')
p = g.points(source=VEG, salt=2, nominal_height=1.5)
g.chain(p, [], None, None, [('shrub', f'SM_Shrub_{v}', w) for v, w in (('A', 3), ('B', 3), ('C', 3), ('Dry', 1))], far=420, shadow=True, category='Species')
p = g.points(source=SURFACE, salt=3, spacing=4.5, surfaces=[LAWN, WOOD, YARD, GROUND])
g.chain(p, [Wall(.9, 2.2), Road(1.5, 99)], (.60, 1.), (.55, .95), [('SM_Shrub_A', 3), ('SM_Shrub_C', 3), ('SM_Shrub_Dry', 2)], far=260, shadow=True)
g.chain(p, [Surf(LAWN, WOOD), Wall(3, 99), Road(2.5, 99)], (.70, 1.), (.6, 1.1), [('SM_Shrub_B', 3), ('SM_Shrub_C', 3), ('SM_Shrub_Thicket', 1), ('SM_Shrub_Dry', 2)], far=320, shadow=True)
g.save()

g = Graph('PCG_Grass', 'Grass in patches: dense on lawns and in the woods, islands on bare yard ground.')
p = g.points(source=SURFACE, salt=11, spacing=1.15, surfaces=[LAWN, WOOD])
g.chain(p, [], (.40, .66), (.65, 1.1), [('SM_Grass_A', 4), ('SM_Grass_B', 4)], tilt=3, far=62)
g.chain(p, [], (.66, 1.), (.7, 1.15), [('SM_Grass_Tall_A', 3), ('SM_Grass_Tall_B', 3), ('SM_Weed_Flowers', 1)], tilt=3, far=85)
p = g.points(source=SURFACE, salt=12, spacing=1.6, surfaces=[YARD, GROUND, SAND])
g.chain(p, [Road(.5, 99)], (.62, 1.), (.5, .95), [('SM_Grass_A', 4), ('SM_Grass_B', 3), ('SM_Grass_Tall_B', 1), ('SM_Weed_FlowersLow', 1)], tilt=3, far=62)
p = g.points(source=SURFACE, salt=13, spacing=.95, surfaces=[LOW])   # sight lines: nothing higher than the knee
g.chain(p, [], (.50, 1.), (.4, .65), [('SM_Grass_A', 3), ('SM_Grass_B', 4), ('SM_Weed_FlowersLow', 2), ('SM_Weed_Crack', 1)], tilt=3, far=62)
g.save()

g = Graph('PCG_Roadside', 'Weeds that grow out of kerbs and cracks along the carriageway and paved edges.')
p = g.points(source=SURFACE, salt=21, spacing=1.0, surfaces=[PATH, YARD, GROUND, LAWN, PAVED])
g.chain(p, [Road(0, .5)], (.55, 1.), (.55, 1.), [('SM_Weed_Crack', 5), ('SM_Grass_A', 1), ('SM_Weed_FlowersLow', 1)], far=70)
g.chain(p, [Surf(PATH, PAVED), Road(1, 99), Pick(0, .25)], (.66, 1.), (.5, .9), [('SM_Weed_Crack', 1)], far=60)
g.save()

g = Graph('PCG_Yards', 'Tall weeds along house walls and in neglected corners of the yards and works.')
p = g.points(source=SURFACE, salt=31, spacing=1.3, surfaces=[YARD, GROUND, LAWN, PAVED])
g.chain(p, [Wall(.2, 1.1)], (.50, 1.), (.55, 1.05), [('SM_Weed_Nettle', 4), ('SM_Weed_Burdock', 2), ('SM_Weed_Goldenrod', 2), ('SM_Grass_Tall_A', 2)], tilt=3, far=75)
g.chain(p, [Zone(INDUSTRIAL, INDUSTRIAL), Wall(1.1, 999), Pick(0, .35)], (.62, 1.), (.6, 1.1), [('SM_Weed_Goldenrod', 3), ('SM_Weed_Burdock', 2), ('SM_Grass_Tall_B', 2)], tilt=3, far=75)
g.save()

g = Graph('PCG_Flowerbeds', 'Overgrown flower beds and abandoned play grounds.')
p = g.points(source=SURFACE, salt=41, spacing=.8, surfaces=[FLOWER])
g.chain(p, [], (.34, 1.), (.7, 1.15), [('SM_Weed_Flowers', 4), ('SM_Weed_FlowersLow', 4), ('SM_Weed_Goldenrod', 1), ('SM_Grass_Tall_B', 1)], tilt=4, far=90)
p = g.points(source=SURFACE, salt=42, spacing=1.7, surfaces=[PLAY])
g.chain(p, [], (.60, 1.), (.5, .9), [('SM_Grass_A', 3), ('SM_Grass_Tall_B', 1), ('SM_Weed_Crack', 3), ('SM_Weed_Burdock', 1)], tilt=3, far=80)
g.save()

g = Graph('PCG_Litter', 'Small decor without collision: paper, leaves, broken plaster. More of it at shops, markets and the metro.')
p = g.points(source=SURFACE, salt=51, spacing=3.4, surfaces=[PATH, PAVED, YARD, GROUND, PLAY])
small = [('SM_Trash_Litter_S', 4), ('SM_Trash_Paper', 3), ('SM_Trash_Newspapers', 2), ('SM_Trash_Cans', 2), ('SM_Leaves_A', 3)]
g.chain(p, [Zone(STREET, COURT)], (.64, 1.), (.7, 1.1), small + [('SM_Leaves_B', 3)], far=75)
g.chain(p, [Zone(COMMERCIAL, INDUSTRIAL)], (.52, 1.), (.7, 1.15), small + [('SM_Trash_Plastic', 1), ('SM_Debris_Plaster_A', 1)], far=80)
g.chain(p, [Zone(METRO, MARKET)], (.46, 1.), (.7, 1.15), small + [('SM_Trash_Plastic', 1)], far=80)
g.chain(p, [Zone(PARK, QUAY)], (.72, 1.), (.7, 1.1), [('SM_Leaves_A', 3), ('SM_Leaves_B', 3), ('SM_Trash_Litter_S', 1)], far=75)
p = g.points(source=SURFACE, salt=52, spacing=2.4, surfaces=[PATH, PAVED, YARD])
g.chain(p, [Road(0, .5), Pick(0, .5)], (.55, 1.), (.7, 1.1), [('SM_Leaves_A', 3), ('SM_Trash_Litter_S', 2), ('SM_Trash_Paper', 1)], far=70)
g.chain(p, [Wall(.3, 1.1), Road(.5, 999), Pick(0, .35)], (.55, 1.), (.7, 1.1), [('SM_Debris_Tiles_A', 2), ('SM_Debris_Plaster_A', 2), ('SM_Debris_Bricks_A', 1), ('SM_Trash_Bottles', 1)], far=70)
g.save()

if bad: u.log_error(LOG + 'FAILED ' + ', '.join(sorted(set(bad))))
else: u.log(LOG + 'graphs 7, failed 0')
