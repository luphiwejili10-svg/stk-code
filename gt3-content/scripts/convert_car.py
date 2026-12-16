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
# glb import leaves the nose at -Y (headlights at y=-1.94); STK needs +Y. The root uses
# quaternion rotation mode, so switch mode before setting the Euler rotation.
root.rotation_mode='XYZ'
root.rotation_euler=(0,0,math.pi)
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
    rub = [o for o in parts if 'Rubber' in o.name][0]
    vs = [rub.matrix_world @ v.co for v in rub.data.vertices]
    ctr = mathutils.Vector(tuple((min(v[i] for v in vs)+max(v[i] for v in vs))/2 for i in range(3)))
    # side/end from real geometry, not from the (inconsistent) names
    key = ('front' if ctr.y > 0 else 'rear') + '-' + ('left' if ctr.x < 0 else 'right')
    wheels[key] = (join(parts, 'wheel_'+key, ctr), ctr)
print('WHEELS', {k:tuple(round(c,3) for c in v[1]) for k,v in wheels.items()})

def export(objs, fname):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs: o.select_set(True)
    bpy.ops.screen.spm_export(filepath=os.path.join(OUT, fname), selection_type='selected')

export([body], 'gt3_car.spm')
for k,(o,_) in wheels.items(): export([o], 'wheel-'+k+'.spm')
# write kart.xml from the real hub centres (STK coords = x, z, y)
def P(k):
    c=wheels[k][1]; return '%.3f %.3f %.3f'%(c.x,c.z,c.y)
xml=open(OUT+'/kart.xml').read() if os.path.exists(OUT+'/kart.xml') else ''
import re
for k in wheels:
    xml=re.sub(r'(<%s\s+position\s*=\s*")[^"]*(")'%k, lambda m:m.group(1)+P(k)+m.group(2), xml)
open(OUT+'/kart.xml','w').write(xml)

bb = [v.co for v in body.data.vertices]
print('body bounds x', min(v.x for v in bb), max(v.x for v in bb), 'y', min(v.y for v in bb), max(v.y for v in bb), 'z', min(v.z for v in bb), max(v.z for v in bb))
