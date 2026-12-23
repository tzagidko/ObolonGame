"""Creates the movement and shooting test map /Game/Maps/Obolon_Move.
An existing map is kept: the script only adds the weapon pickups if they are missing. Run Tools/UE_Weapons.py first.

Editor: Tools > Execute Python Script. Labels are centimetres.
Green = comfortable, yellow = close to the limit, red = must be impossible.
Limits come from Saved/MovementProbe.txt (Tools/MeasureJump.bat), see Docs/Movement.md.
"""
import unreal as u

MAP = '/Game/Maps/Obolon_Move'
GREEN, YELLOW, RED = (60, 230, 90), (255, 210, 60), (255, 70, 50)

levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)

CUBE = u.load_asset('/Engine/BasicShapes/Cube')
GRID = u.load_asset('/Engine/EngineMaterials/WorldGridMaterial')


def spawn(cls, x, y, z, pitch=0, yaw=0, name=None, folder='Obolon/Move'):
    a = actors.spawn_actor_from_class(cls, u.Vector(x, y, z), u.Rotator(roll=0, pitch=pitch, yaw=yaw))
    if name:
        a.set_actor_label(name)
    a.set_folder_path(folder)
    return a


def box(x0, x1, y0, y1, z0, z1, name, folder):
    """Axis-aligned block by its limits."""
    a = spawn(u.StaticMeshActor, (x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2, name=name, folder='Obolon/' + folder)
    a.static_mesh_component.set_static_mesh(CUBE)
    a.static_mesh_component.set_material(0, GRID)
    a.set_actor_scale3d(u.Vector((x1 - x0) / 100, (y1 - y0) / 100, (z1 - z0) / 100))
    return a


def text(x, y, z, value, rgb=(255, 255, 255), size=60):
    # Player walks along +X, so the text faces -X.
    a = spawn(u.TextRenderActor, x, y, z, yaw=180, name='Text_' + str(value), folder='Obolon/Labels')
    t = a.text_render
    t.set_text(str(value))
    t.set_world_size(size)
    t.set_text_render_color(u.Color(r=rgb[0], g=rgb[1], b=rgb[2], a=255))
    t.set_horizontal_alignment(u.HorizTextAligment.EHTA_CENTER)


def pickups():
    for i, name in enumerate(('DA_Shotgun', 'DA_Rifle')):
        a = spawn(u.load_class(None, '/Script/Obolon.ObolonPickup'), -500, 300 + i * 250, 75, name='Pickup_' + name[3:], folder='Obolon/Weapons')
        a.set_editor_property('weapon', u.load_asset('/Game/Weapons/' + name))


def save():
    if not levels.save_current_level():
        raise RuntimeError('save failed')
    u.log('Obolon: test map saved to ' + MAP)


def create():
    if not levels.new_level(MAP):
        raise RuntimeError('new_level failed')
    build()
    pickups()
    save()


def update():
    if not levels.load_level(MAP):
        raise RuntimeError('load_level failed')
    if any(a.get_class().get_name() == 'ObolonPickup' for a in actors.get_all_level_actors()):
        u.log('Obolon: ' + MAP + ' already has weapons, nothing to do')
        return
    pickups()
    save()


def build():
    # Light
    sun = spawn(u.DirectionalLight, 0, 0, 1500, pitch=-48, yaw=35, folder='Obolon/Light')
    sun.light_component.set_mobility(u.ComponentMobility.MOVABLE)
    sun.light_component.set_intensity(8)
    spawn(u.SkyAtmosphere, 0, 0, 0, folder='Obolon/Light')
    sky = spawn(u.SkyLight, 0, 0, 1500, folder='Obolon/Light')
    sky.light_component.set_mobility(u.ComponentMobility.MOVABLE)
    sky.light_component.set_editor_property('real_time_capture', True)
    spawn(u.ExponentialHeightFog, 0, 0, 0, folder='Obolon/Light')

    # Floor and start
    box(-1500, 9500, -4500, 4500, -100, 0, 'Floor', 'Move')
    spawn(u.PlayerStart, -900, 0, 95, name='Start')

    # 1. Gaps. Pads are 200 high, a ramp leads up, a miss means a walk back.
    def gaps(y, title, run, values):
        top, x = 200, 700
        ramp = box(0, 1, 0, 1, 0, 1, 'Ramp_' + title, 'Gaps')
        ramp.set_actor_scale3d(u.Vector(7.4, 3, 0.2))
        ramp.set_actor_location_and_rotation(u.Vector(x - 345, y, 90), u.Rotator(roll=0, pitch=16.2, yaw=0), False, False)
        text(x - 750, y, 260, title, size=70)
        for gap, rgb in values:
            box(x, x + run, y - 150, y + 150, 0, top, 'Pad_%s_%d' % (title, gap), 'Gaps')
            text(x + run + gap, y, top + 170, gap, rgb)
            x += run + gap
        box(x, x + 500, y - 150, y + 150, 0, top, 'Pad_%s_end' % title, 'Gaps')

    gaps(-900, 'WALK', 450, [(250, GREEN), (300, GREEN), (350, YELLOW), (400, YELLOW), (500, RED)])
    gaps(-1700, 'RUN', 700, [(400, GREEN), (500, GREEN), (550, YELLOW), (600, YELLOW), (750, RED)])

    # 2. Ledges: up to 45 is a step, above that a jump, above 125 a crouch-jump.
    for i, (h, rgb) in enumerate([(20, GREEN), (45, GREEN), (60, GREEN), (90, GREEN), (100, GREEN), (120, YELLOW), (150, YELLOW), (180, RED)]):
        y = 700 + i * 320
        box(600, 1000, y - 130, y + 130, 0, h, 'Ledge_%d' % h, 'Ledges')
        text(1000, y, h + 60, h, rgb)

    # 3. Passages: clear height under the slab. Standing 180, crouched 110.
    for i, (h, rgb) in enumerate([(100, RED), (120, YELLOW), (140, GREEN), (200, GREEN)]):
        y = 800 + i * 420
        box(1800, 2400, y - 190, y - 100, 0, 260, 'Tunnel_%d_L' % h, 'Tunnels')
        box(1800, 2400, y + 100, y + 190, 0, 260, 'Tunnel_%d_R' % h, 'Tunnels')
        box(1800, 2400, y - 100, y + 100, h, 260, 'Tunnel_%d_Roof' % h, 'Tunnels')
        text(1790, y, 290, h, rgb)

    # 4. Slopes: the engine walks up to about 45 degrees.
    for i, (deg, rgb) in enumerate([(20, GREEN), (35, GREEN), (50, RED)]):
        y = 900 + i * 500
        a = box(0, 1, 0, 1, 0, 1, 'Slope_%d' % deg, 'Slopes')
        a.set_actor_scale3d(u.Vector(8, 3, 1))
        a.set_actor_location_and_rotation(u.Vector(3500, y, 60), u.Rotator(roll=0, pitch=deg, yaw=0), False, False)
        text(3050, y, 230, '%d deg' % deg, rgb)

    # 5. Targets at 10, 20 and 40 m from the start, straight ahead
    for i, (x, y) in enumerate([(100, -150), (1100, 0), (3100, 150)]):
        spawn(u.load_class(None, '/Script/Obolon.ObolonDummy'), x, y, 0, yaw=180, name='Target_%d' % (i + 1), folder='Obolon/Targets')

    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property('default_game_mode', u.load_class(None, '/Script/Obolon.ObolonMoveMode'))


(update if u.EditorAssetLibrary.does_asset_exist(MAP) else create)()
