import bpy, sys, os, math, re, shutil, mathutils
SRC='/tmp/claude-0/gt3track/GT3_Track_1to1'
PARTS=SRC+'/parts_obj'
OUT='/tmp/claude-0/out/tracks/gt3_circuit01'
os.makedirs(OUT, exist_ok=True)
sys.path.insert(0,'/tmp/claude-0/stkblender/stk-blender')
import io_scene_spm; io_scene_spm.register()

names=[f[:-4] for f in sorted(os.listdir(PARTS)) if f.endswith('.obj') and f!='Driveline_Quads.obj']
def group(n):
    if re.match(r'(Road_Surface|Kerb_|Verge_|Gravel_|Terrain_|Paddock_Apron|PitLane_|StartLine|GridBox_|Paddock_CarPark_Lines)',n): return 'main'
    if re.match(r'(Barrier_Wall|TyreWall|PitWall$|Paddock_Fence)',n): return 'walls'
    if n.startswith('Forest_'): return 'forest'
    if re.match(r'(Mountains|Sky_Clouds|Lake_Water)',n): return 'far'
    if re.match(r'(PitBuilding|Pit_Garage|PitWall_Stand|PitExit|Sign_)',n): return 'pits'
    if re.match(r'(Grandstand|RaceControl|StartGantry|Footbridge|FloodlightMast|MarshalPost|Billboard)',n): return 'stands'
    if n.startswith('Paddock_'): return 'paddock'
    return 'attractions'
groups={}
bpy.ops.wm.read_factory_settings(use_empty=True)
for n in names:
    before=set(bpy.data.objects)
    bpy.ops.wm.obj_import(filepath=f'{PARTS}/{n}.obj', forward_axis='NEGATIVE_Z', up_axis='Y')
    for o in set(bpy.data.objects)-before:
        if o.type=='MESH':
            o['grp']=group(n); groups.setdefault(group(n),[]).append(o)
        else: bpy.data.objects.remove(o)
print({g:len(v) for g,v in groups.items()})

def export_group(g):
    objs=groups[g]
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
        if not o.data.uv_layers:
            o.data.uv_layers.new(name='UVMap')
    bpy.context.view_layer.objects.active=objs[0]
    bpy.ops.screen.spm_export(filepath=f'{OUT}/{g}.spm', selection_type='selected')
for g in groups: export_group(g)

# textures
for f in os.listdir(PARTS+'/textures'): shutil.copy(f'{PARTS}/textures/{f}', OUT)

# ---- driveline -> quads/graph (STK coords: x, y, -z)
V=[];F=[]
for l in open(PARTS+'/Driveline_Quads.obj'):
    p=l.split()
    if not p: continue
    if p[0]=='v': V.append((float(p[1]),float(p[2]),-float(p[3])))
    elif p[0]=='f': F.append([int(i)-1 for i in p[1:5]])
def s(v): return '%.3f %.3f %.3f'%v
q=['<?xml version="1.0"?>','<quads>','  <height-testing min="-2.000000" max="8.000000"/>']
for i,f in enumerate(F):
    c=[V[k] for k in f]
    if i==0: q.append('  <quad p0="%s" p1="%s" p2="%s" p3="%s"/>'%tuple(s(x) for x in c))
    else: q.append('  <quad p0="%d:3" p1="%d:2" p2="%s" p3="%s"/>'%(i-1,i-1,s(c[2]),s(c[3])))
q.append('</quads>')
open(OUT+'/quads.xml','w').write('\n'.join(q)+'\n')
n=len(F)
open(OUT+'/graph.xml','w').write(f'<?xml version="1.0"?>\n<graph>\n  <node-list from-quad="0" to-quad="{n-1}"/>\n  <edge-loop from="0" to="{n-1}"/>\n</graph>\n')
print('quads',n)

# ---- checkpoints
cps={'Checkpoint_%d'%i:None for i in range(1,8)}
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=SRC+'/GT3_Track01_1to1.glb')
for o in bpy.data.objects:
    if o.name in cps:
        t=o.matrix_world.translation; cps[o.name]=(t.x,t.z,t.y)  # STK = (x, z_b, y_b)
lines=[]
for k in sorted(cps):
    cx,cy,cz=cps[k]
    best=min(range(n),key=lambda i:((V[F[i][0]][0]+V[F[i][2]][0])/2-cx)**2+((V[F[i][0]][2]+V[F[i][2]][2])/2-cz)**2)
    a=V[F[best][0]]; b=V[F[best][1]]   # left, right edge of quad start
    # extend 4 m beyond each edge
    d=mathutils.Vector((b[0]-a[0],b[1]-a[1],b[2]-a[2])); L=d.length; d.normalize()
    p1=mathutils.Vector(a)-d*4; p2=mathutils.Vector(b)+d*4
    lines.append((best,p1,p2)); print(k,'-> quad',best)

# ---- scene.xml
sx=['<?xml version="1.0"?>','<scene>',f'  <track model="main.spm" x="0" y="0" z="0">']
# Solid scenery goes inside <track> as static-object: that is what makes it part of the
# collision mesh. (A top-level <object> without shape="exact" has NO collision.)
for g in ('walls','pits'):
    sx.append(f'    <static-object model="{g}.spm" xyz="0 0 0" hpr="0 0 0" scale="1 1 1"/>')
sx.append('  </track>')
for g in groups:
    if g in('main','walls','pits'): continue
    sx.append(f'  <object type="mesh" model="{g}.spm" xyz="0 0 0" hpr="0 0 0" scale="1 1 1" interaction="ghost"/>')
sx+=['  <sun fog="true" fog-color="170 195 225" fog-max="0.6" fog-start="400.0" fog-end="3500.0" xyz="-300 600 -200" sun-diffuse="255 244 225" ambient="120 125 135"/>',
 '  <sky-color rgb="140 185 235"/>','  <camera far="4500.0"/>',
 '  <default-start karts-per-row="2" forwards-distance="8.0" sidewards-distance="5.7" upwards-distance="0.6"/>',
 '  <checks>','    <check-lap kind="lap" same-group="0" other-ids="1"/>']
for i,(qi,p1,p2) in enumerate(lines):
    nxt=i+2 if i<len(lines)-1 else 0
    sx.append(f'    <check-line kind="activate" other-ids="{nxt}" p1="{p1.x:.2f} {p1.y:.2f} {p1.z:.2f}" p2="{p2.x:.2f} {p2.y:.2f} {p2.z:.2f}" same-group="{i+1}"/>')
sx+=['  </checks>','</scene>']
open(OUT+'/scene.xml','w').write('\n'.join(sx)+'\n')

open(OUT+'/track.xml','w').write('''<?xml version="1.0"?>
<track  name           = "GT3 Circuit 01"
        version        = "7"
        groups         = "standard"
        designer       = "GT3 Project"
        music          = "farm.music"
        screenshot     = "screenshot.jpg"
        smooth-normals = "false"
        default-number-of-laps = "3"
        reverse        = "N"
        clouds         = "N"
        is-during-day  = "Y"
        shadows        = "N"
>
</track>
''')
open(OUT+'/materials.xml','w').write('''<?xml version="1.0"?>
<materials>
  <material name="Glass.png" compositing="blend"/>
  <material name="Water.png" compositing="blend"/>
  <material name="Cloud.png" compositing="blend"/>
  <material name="Terrain_Grass.png" max-speed="0.70" slowdown-time="0.50"/>
  <material name="Verge_Grass.png" max-speed="0.75" slowdown-time="0.50"/>
  <material name="Terrain_Sand.png" max-speed="0.50" slowdown-time="0.50"/>
  <material name="Gravel.png" max-speed="0.45" slowdown-time="0.50"/>
</materials>
''')
