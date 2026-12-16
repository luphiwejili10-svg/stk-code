import bpy, bmesh, math, sys, os, struct, zlib
OUT='/home/claude/stk-code/gt3-content/karts/gt3_car'
sys.path.insert(0,'/tmp/claude-0/stkblender/stk-blender')
import io_scene_spm; io_scene_spm.register()
def png(path,rgb):
    raw=b''.join(b'\x00'+bytes(rgb+[255])*4 for _ in range(4))
    ch=lambda t,d: struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d)&0xffffffff)
    open(path,'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',4,4,8,6,0,0,0))+ch(b'IDAT',zlib.compress(raw))+ch(b'IEND',b''))
bpy.ops.wm.read_factory_settings(use_empty=True)
def mat(name,rgb):
    png(f'{OUT}/{name}.png',rgb)
    m=bpy.data.materials.new(name); m.use_nodes=True
    n=m.node_tree.nodes['Principled BSDF']; t=m.node_tree.nodes.new('ShaderNodeTexImage')
    t.image=bpy.data.images.load(f'{OUT}/{name}.png'); m.node_tree.links.new(t.outputs['Color'],n.inputs['Base Color']); return m
black=mat('gt3_sw_black',[20,20,22]); red=mat('gt3_sw_red',[210,20,20]); grey=mat('gt3_sw_grey',[120,120,125])
# Blender axes: ring in the X-Z plane, wheel axis along Y (exports as STK z).
def add(obj_fn, m, **k):
    obj_fn(**k); o=bpy.context.active_object; o.data.materials.append(m); return o
parts=[]
R=0.145
parts.append(add(bpy.ops.mesh.primitive_torus_add,black,major_radius=R,minor_radius=0.017,major_segments=32,minor_segments=10,rotation=(math.pi/2,0,0)))
parts.append(add(bpy.ops.mesh.primitive_cylinder_add,grey,radius=0.035,depth=0.04,vertices=16,rotation=(math.pi/2,0,0)))
for a in (0,math.pi/2*1,math.pi*1.5):
    pass
# spokes: left, right, bottom
for ang in (0, math.pi, -math.pi/2):
    x=math.cos(ang)*R/2; z=math.sin(ang)*R/2
    parts.append(add(bpy.ops.mesh.primitive_cube_add,grey,size=1,location=(x,0,z),scale=(R if ang in(0,math.pi) else 0.02, 0.012, 0.02 if ang in(0,math.pi) else R)))
    parts[-1].scale=(R/2 if ang in(0,math.pi) else 0.011,0.006,0.011 if ang in(0,math.pi) else R/2)
# red 12 o'clock centre marker
parts.append(add(bpy.ops.mesh.primitive_cube_add,red,size=1,location=(0,0,R)))
parts[-1].scale=(0.012,0.02,0.018)
# paddle-style top bar (flat)
parts.append(add(bpy.ops.mesh.primitive_cube_add,black,size=1,location=(0,0,0.0)))
parts[-1].scale=(0.001,0.001,0.001)
for o in parts:
    bpy.context.view_layer.objects.active=o
    o.select_set(True)
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    if not o.data.uv_layers: o.data.uv_layers.new()
    for l in o.data.uv_layers[0].data: l.uv=(.5,.5)
bpy.ops.object.select_all(action='DESELECT')
for o in parts: o.select_set(True)
bpy.context.view_layer.objects.active=parts[0]
bpy.ops.screen.spm_export(filepath=f'{OUT}/steering_wheel.spm',selection_type='selected')
