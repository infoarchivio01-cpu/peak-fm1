"""The instrument for the page, modelled from the drawing the page had, and the camera that goes around it.
   blender -b --factory-startup -P site/3d/fm1.py -- OUT WIDTH HEIGHT SAMPLES PASS[,PASS] FRAMES     FRAMES: 0-119:1 or 0,30,60
   Three lights, one picture each, added up again in the browser: night (the room), screen (what the screen gives off), house (the lights on).
   OUT/path.json: for every frame, where the display's corners, the keys' lines and the controls fall in the picture."""
import bpy, json, math, os, sys
from bpy_extras.object_utils import world_to_camera_view as wcv
from mathutils import Vector
A = sys.argv[sys.argv.index("--") + 1:]; OUT, W, H, SPP, PASSES, FR = A[0], int(A[1]), int(A[2]), int(A[3]), A[4].split(","), A[5]
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); os.makedirs(OUT, exist_ok=True)
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
S = bpy.context.scene; C = S.collection
X = lambda x: (x - 378) / 100; Y = lambda y: -(y - 226) / 100
def mat(name, col, rough, metal=0., coat=0., emit=None, noise=0.):
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; b = next(n for n in t.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*col, 1); b.inputs["Roughness"].default_value = rough; b.inputs["Metallic"].default_value = metal; b.inputs["Coat Weight"].default_value = coat; b.inputs["Coat Roughness"].default_value = .08
    if emit: b.inputs["Emission Color"].default_value = (*emit[0], 1); b.inputs["Emission Strength"].default_value = emit[1]
    if noise:                                                       # the fine grain of a painted or moulded surface
        n = t.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = 260; n.inputs["Detail"].default_value = 3; u = t.nodes.new("ShaderNodeBump"); u.inputs["Strength"].default_value = noise; u.inputs["Distance"].default_value = .004
        c = t.nodes.new("ShaderNodeTexCoord"); t.links.new(c.outputs["Object"], n.inputs["Vector"]); t.links.new(n.outputs[0], u.inputs["Height"]); t.links.new(u.outputs[0], b.inputs["Normal"])
    return m
BODY = mat("body", (.047, .053, .060), .42, .55, noise=.35); WELL = mat("well", (.006, .0065, .007), .62, noise=.3); CAP = mat("cap", (.012, .013, .014), .5, noise=.5); KEY = mat("key", (.014, .015, .016), .38, coat=.25, noise=.2)
KNOB = mat("knob", (.010, .0105, .011), .55, noise=.7); TOP = mat("top", (.030, .033, .036), .34, .5); GLASS = mat("glass", (.0015, .0016, .0018), .16, coat=.35); INK = mat("ink", (.80, .84, .86), .6, emit=((.6, .75, .9), .035)); LINE = mat("line", (.86, .9, .92), .5, emit=((.62, .78, .92), .10))
def slab(x, y, w, h, r, z0, z1, bev, m, seg=10):
    """a plate with round corners, its edge softened"""
    c = bpy.data.curves.new("slab", "CURVE"); c.dimensions = "2D"; c.fill_mode = "BOTH"; w, h, r = w / 100 - 2 * bev, h / 100 - 2 * bev, max(r / 100 - bev, .001); P = []
    for sx, sy, a in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
        for i in range(seg + 1): t = math.radians(a + 90 * i / seg); P.append((sx * (w / 2 - r) + r * math.cos(t), sy * (h / 2 - r) + r * math.sin(t)))
    s = c.splines.new("POLY"); s.points.add(len(P) - 1); [setattr(q, "co", (*p, 0, 1)) for q, p in zip(s.points, P)]; s.use_cyclic_u = True
    c.extrude = max((z1 - z0) / 2 - bev, .0001); c.bevel_depth = bev; c.bevel_resolution = 4; o = bpy.data.objects.new("slab", c); o.location = (X(x), Y(y), (z0 + z1) / 2); c.materials.append(m); C.objects.link(o); return o
FONT = bpy.data.fonts.load(ROOT + "/fm1-base/assets/fonts/BarlowSemiCondensed-SemiBold.ttf")
def label(x, y, s, px, z, m=INK):
    c = bpy.data.curves.new("label", "FONT"); c.body = s; c.font = FONT; c.size = px / 100 * 1.12; c.align_x = "CENTER"; c.align_y = "CENTER"; c.extrude = .0004; o = bpy.data.objects.new("label", c); o.location = (X(x), Y(y), z); c.materials.append(m); C.objects.link(o)
slab(378, 226, 756, 452, 44, -.50, 0, .055, BODY, 24)
slab(378, 226, 742, 438, 40, -.53, -.49, .01, WELL, 16)
slab(284, 122, 184, 184, 22, -.02, .022, .012, WELL, 14); slab(284, 122, 176, 176, 19, .0, .030, .006, GLASS, 14)
slab(554, 177.5, 304, 107, 11, -.02, .010, .006, WELL); slab(102, 211.5, 124, 39, 9, -.02, .010, .006, WELL); slab(377.5, 341, 705, 166, 17, -.02, .010, .006, WELL)
K = dict(MASTER=(59, 71, -130), SELECT=(142, 71, 0), PRESETS=(59, 149, 30), ALGORITHM=(142, 149, 65), KNOB1=(427, 71, 0), KNOB2=(512, 71, 20), KNOB3=(597, 71, 95), KNOB4=(683, 71, -30)); at = {}
for n, (x, y, a) in K.items():
    slab(x, y, 40, 40, 20, -.01, .016, .006, WELL, 16); slab(x, y, 33, 33, 16.5, .012, .25, .022, KNOB, 24); slab(x, y, 26, 26, 13, .24, .262, .008, TOP, 20)
    p = slab(x, y, 2.6, 10, 1.3, .2615, .2655, .0008, LINE, 6); t = math.radians(-a); p.rotation_euler[2] = t; p.location.x += -math.sin(t) * .085; p.location.y += math.cos(t) * .085
    label(x, y - 32, n.capitalize().replace("Knob", "Knob "), 10.5, .003); at[n] = (X(x), Y(y), .26)
B = "FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC".split()
for i, n in enumerate(B): x, y = (436, 484, 531, 579, 626, 674)[i % 6], 154 if i < 6 else 201; slab(x, y, 41, 39, 7, .005, .085, .014, CAP); label(x, y, n, 10.5, .0855); at[n] = (X(x), Y(y), .086)
for x, n in ((74, "OCT-"), (132, "OCT+")): slab(x, 211, 47, 26, 6, .005, .075, .012, CAP); label(x, 211, n.replace("-", "\u2212"), 10, .0755); at[n] = (X(x), Y(211), .076)
CAPS = {n: [(X((436, 484, 531, 579, 626, 674)[i % 6] + sx * 19), Y((154 if i < 6 else 201) + sy * 18), .086) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for i, n in enumerate(B)}; KEYS = []
for i, x in enumerate((77, 121, 164, 250, 293, 378, 421, 465, 550, 593, 679)): slab(x, 303, 37, 68, 18.4, .005, .115, .032, KEY, 14); slab(x, 303, 3.6, 39, 1.8, .1145, .1175, .0008, LINE, 6)
for i in range(16): x = 56 + i * 42.9; slab(x, 377, 37, 71, 18.4, .005, .115, .032, KEY, 14); slab(x, 377, 3.6, 39, 1.8, .1145, .1175, .0008, LINE, 6); KEYS.append(((X(x), Y(357.5), .118), (X(x), Y(396.5), .118)))
# the display: 130 across, a hair above the glass
D = [(X(219 + 130 * u), Y(57 + 130 * v), .0305) for u, v in ((0, 0), (1, 0), (1, 1), (0, 1))]; me = bpy.data.meshes.new("lcd"); me.from_pydata([D[3], D[2], D[1], D[0]], [], [(0, 1, 2, 3)]); uv = me.uv_layers.new()
for l, q in zip(uv.data, ((0, 0), (1, 0), (1, 1), (0, 1))): l.uv = q
lcd = bpy.data.objects.new("lcd", me); C.objects.link(lcd); lm = bpy.data.materials.new("lcd"); lm.use_nodes = True; t = lm.node_tree; t.nodes.clear(); e = t.nodes.new("ShaderNodeEmission"); o = t.nodes.new("ShaderNodeOutputMaterial"); im = t.nodes.new("ShaderNodeTexImage"); im.image = bpy.data.images.load(ROOT + "/site/3d/screen.png"); im.interpolation = "Closest"
t.links.new(im.outputs[0], e.inputs[0]); t.links.new(e.outputs[0], o.inputs[0]); me.materials.append(lm)
def area(name, loc, look, size, power, col, spread=180):
    l = bpy.data.lights.new(name, "AREA"); l.shape = "RECTANGLE"; l.size, l.size_y = size; l.energy = power; l.color = col; l.spread = math.radians(spread); o = bpy.data.objects.new(name, l); o.location = loc; o.rotation_euler = (Vector(look) - Vector(loc)).to_track_quat("-Z", "Y").to_euler(); C.objects.link(o); return o
LIGHT = {"night": [area("rim", (-2.5, 7.5, 3.6), (0, .6, 0), (9, 1.6), 620, (.55, .72, .90)), area("side", (8.5, 1.5, 2.2), (1.5, 0, 0), (1.0, 5), 210, (.42, .58, .75)), area("low", (-7.5, -4, 2.4), (-1, -.8, 0), (4, 1.5), 120, (.55, .68, .82))],
         "house": [area("top", (-1.5, 1.5, 9), (0, 0, 0), (7, 5), 760, (1, .985, .96)), area("fill", (6, -7, 5), (0, 0, 0), (5, 3), 90, (.92, .96, 1))]}
w = bpy.data.worlds.new("w"); S.world = w; w.use_nodes = True; bg = next(n for n in w.node_tree.nodes if n.type == "BACKGROUND")
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); C.objects.link(cam); S.camera = cam; cam.data.sensor_width = 36
#  the camera's stops: where it looks, how far, around, above, its lens, and how far aside the instrument stands to leave room for the words
WIDE = W / H > 1.2
STOPS = [((0, .0, 0), 15.6, -26, 33, 50, -.135, .0), ((-.94, 1.04, 0), 6.4, 14, 52, 50, .215, .0), ((.75, 1.05, 0), 10.4, -13, 43, 50, -.21, .0), ((.35, .82, 0), 9.0, 13, 50, 50, .185, .0), ((.0, -1.0, 0), 13.2, -12, 34, 50, .0, .115), ((0, .0, 0), 19.6, 0, 84, 50, -.195, .0)]
if not WIDE: STOPS = [((0, .0, 0), 14.6, -20, 40, 50, 0, 0), ((-.94, 1.04, 0), 5.2, 12, 54, 50, 0, 0), ((.55, 1.05, 0), 10.2, -11, 48, 50, 0, 0), ((.42, .80, 0), 10.0, 9, 54, 50, 0, 0), ((-.1, -1.35, 0), 12.0, -12, 36, 50, 0, 0), ((0, 0, 0), 15.0, 0, 82, 50, 0, 0)]
PER = 24; N = PER * (len(STOPS) - 1) + 1
def pose(f):
    k = min(f // PER, len(STOPS) - 2); u = (f - k * PER) / PER; s = u * u * (3 - 2 * u); a, b = STOPS[k], STOPS[k + 1]; mix = lambda p, q: p + (q - p) * s
    look = Vector([mix(p, q) for p, q in zip(a[0], b[0])]); d = mix(a[1], b[1]) * (1 + .10 * math.sin(math.pi * u)); az, el = math.radians(mix(a[2], b[2])), math.radians(mix(a[3], b[3]))
    cam.location = look + d * Vector((math.sin(az) * math.cos(el), -math.cos(az) * math.cos(el), math.sin(el))); cam.rotation_euler = (look - cam.location).to_track_quat("-Z", "Y").to_euler(); cam.data.lens = mix(a[4], b[4]); cam.data.shift_x = mix(a[5], b[5]); cam.data.shift_y = mix(a[6], b[6]); bpy.context.view_layer.update()
def spot(p): v = wcv(S, cam, Vector(p)); return [round(v.x, 5), round(1 - v.y, 5)]
R = S.render; R.engine = "CYCLES"; R.resolution_x, R.resolution_y, R.resolution_percentage = W, H, 100; R.film_transparent = True; R.image_settings.file_format = "PNG"; R.image_settings.color_mode = "RGBA"; R.image_settings.color_depth = "8"; S.view_settings.view_transform = "Standard"
P = bpy.context.preferences.addons["cycles"].preferences; P.compute_device_type = "METAL"; P.get_devices()
for d in P.devices: d.use = d.type == "METAL"
Y_ = S.cycles; Y_.device = "GPU"; Y_.samples = SPP; Y_.use_denoising = True; Y_.denoiser = "OPENIMAGEDENOISE"; Y_.denoising_use_gpu = True; Y_.use_adaptive_sampling = True; Y_.adaptive_threshold = .03; Y_.max_bounces = 5; Y_.sample_clamp_indirect = 4; R.use_persistent_data = True; Y_.caustics_reflective = Y_.caustics_refractive = False; Y_.seed = 3
FRAMES = [] if FR == "none" else [int(x) for x in FR.split(",")] if "-" not in FR else list(range(int(FR.split("-")[0]), int(FR.split("-")[1].split(":")[0]) + 1, int(FR.split(":")[1]) if ":" in FR else 1))
path = []
for f in range(N): pose(f); path.append(dict(d=[spot(p) for p in D], k=[[*spot(a), *spot(b)] for a, b in KEYS], c={n: spot(p) for n, p in at.items() if n not in CAPS}, b={n: [spot(p) for p in q] for n, q in CAPS.items()}))
json.dump(dict(per=PER, n=N, w=W, h=H, f=path), open(OUT + "/path.json", "w"), separators=(",", ":"))
for ps in PASSES:
    for n, L in LIGHT.items():
        for o in L: o.hide_render = n != ps
    e.inputs[1].default_value = 13.0 if ps == "screen" else 0.; bg.inputs[0].default_value = (.75, .85, 1, 1) if ps == "house" else (.35, .5, .7, 1); bg.inputs[1].default_value = {"night": .012, "screen": 0., "house": .32}[ps]
    LINE_E, INK_E = (.10, .035) if ps == "night" else (0., 0.)
    for m_, v_ in ((LINE, LINE_E), (INK, INK_E)): next(n for n in m_.node_tree.nodes if n.type == "BSDF_PRINCIPLED").inputs["Emission Strength"].default_value = v_
    for f in FRAMES: pose(f); R.filepath = f"{OUT}/{ps}-{f:03d}.png"; bpy.ops.render.render(write_still=True)
print("FATTO", N, "fotogrammi in tutto")
