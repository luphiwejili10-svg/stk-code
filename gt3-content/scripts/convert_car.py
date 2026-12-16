import bpy, sys, os, math, mathutils, struct, zlib
OUT = '/tmp/claude-0/out/karts/gt3_car'
sys.path.insert(0, '/tmp/claude-0/stkblender/stk-blender')
import io_scene_spm
io_scene_spm.register()

def write_png(path, w, h, rgba):
    raw = b''.join(b'\x00' + bytes(rgba) * w for _ in range(h))
    def chunk(t, d):
        c = struct.pack('>I', len(d)) + t + d
        return c + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath='/tmp/claude-0/gt3car/GT3_Car_1to1/GT3_LowPoly.glb')
root = bpy.data.objects['GT3_Car']
root.rotation_euler[2] += math.pi   # nose to +Y (README)
bpy.context.view_layer.update()

def lin2srgb(c):
    return 12.92*c if c <= 0.0031308 else 1.055*(c ** (1/2.4)) - 0.055

# solid colour textures
tex_dir = OUT
for m in bpy.data.materials:
    n = m.node_tree.nodes['Principled BSDF']
    col = n.inputs['Base Color'].default_value
    rgba = [int(round(lin2srgb(col[i]) * 255)) for i in range(3)] + [255]
    name = 'gt3_%s.png' % m.name.lower()
    write_png(os.path.join(tex_dir, name), 4, 4, rgba)
    img = bpy.data.images.load(os.path.join(tex_dir, name))
    t = m.node_tree.nodes.new('ShaderNodeTexImage'); t.image = img
    m.node_tree.links.new(t.outputs['Color'], n.inputs['Base Color'])

# detach everything from parents keeping world transform
meshes = [o for o in bpy.data.objects if o.type == 'MESH']
for o in meshes:
    mw = o.matrix_world.copy(); o.parent = None; o.matrix_world = mw
for o in list(bpy.data.objects):
    if o.type == 'EMPTY': bpy.data.objects.remove(o)

def join(objs, name, offset=None):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    j = bpy.context.view_layer.objects.active
    j.name = name
    # bake world matrix into the mesh, add UV
    j.data.transform(j.matrix_world); j.matrix_world = mathutils.Matrix()
    if offset is not None:
        j.data.transform(mathutils.Matrix.Translation(-offset))
    if not j.data.uv_layers: j.data.uv_layers.new(name='UVMap')
    for l in j.data.uv_layers[0].data: l.uv = (0.5, 0.5)
    return j

body_names = ['Body_White','Livery_Red','Trim_Black','Glass','Headlights','Taillights','Metal_Detail']
body = join([bpy.data.objects[n] for n in body_names], 'body')
wheels = {}
for w in ['FL','FR','RL','RR']:
    parts = [o for o in bpy.data.objects if o.type=='MESH' and o.name.endswith('_'+w)]
    # hub position in blender world after 180° rotation
    x = -0.84 if w[1]=='L' else 0.84
    y = 1.35 if w[0]=='F' else -1.35
    wheels[w] = (join(parts, 'wheel_'+w, mathutils.Vector((x, y, 0.36))), (x, y, 0.36))

def export(objs, fname):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs: o.select_set(True)
    bpy.ops.screen.spm_export(filepath=os.path.join(OUT, fname), selection_type='selected')

export([body], 'gt3_car.spm')
names = {'FL':'wheel-front-left','FR':'wheel-front-right','RL':'wheel-rear-left','RR':'wheel-rear-right'}
for w,(o,_) in wheels.items(): export([o], names[w]+'.spm')

bb = [v.co for v in body.data.vertices]
print('body bounds x', min(v.x for v in bb), max(v.x for v in bb), 'y', min(v.y for v in bb), max(v.y for v in bb), 'z', min(v.z for v in bb), max(v.z for v in bb))
