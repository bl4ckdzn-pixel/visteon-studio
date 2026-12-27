"""Run in Blender on Colab. Create a textured sedan from the project's four views."""
import bpy, math, os, json, base64, zipfile
from pathlib import Path
from math import sin, cos, pi
root=Path('/content/jetta')
os.chdir(root)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.render.engine='CYCLES'
scene.cycles.samples=3
scene.cycles.use_denoising=False
scene.cycles.max_bounces=1
scene.render.film_transparent=True
scene.render.resolution_x=1024
scene.render.resolution_y=448
scene.render.resolution_percentage=100
scene.render.image_settings.file_format='WEBP'
scene.render.image_settings.color_mode='RGBA'
scene.render.image_settings.quality=94
scene.view_settings.view_transform='Standard'
scene.render.fps=30
atlas=bpy.data.images.load(str(root/'JettaViews.png'))
atlas.pack()
def material(name,base=None):
 m=bpy.data.materials.new(name)
 m.use_nodes=True
 nt=m.node_tree
 nt.nodes.clear()
 out=nt.nodes.new('ShaderNodeOutputMaterial')
 emit=nt.nodes.new('ShaderNodeEmission')
 if base: emit.inputs[0].default_value=(*base,1)
 else:
  image=nt.nodes.new('ShaderNodeTexImage')
  image.image=atlas
  nt.links.new(image.outputs[0],emit.inputs[0])
 nt.links.new(emit.outputs[0],out.inputs[0])
 return m
paint=material('Jetta • preto e bege')
rubber=material('Pneu',(.008,.008,.009))
glass=material('Teto solar',(.018,.018,.022))
def surface(name,faces,mat=paint,origin=(0,0,0)):
 mesh=bpy.data.meshes.new(name)
 verts=[]; polys=[]; coords=[]
 for face in faces:
  polys.append(list(range(len(verts),len(verts)+len(face))))
  for (x,y,z),(u,v) in face:
   verts.append((x-origin[0],y-origin[1],z-origin[2]))
   coords.append((u/800,1-v/450.5))
 mesh.from_pydata(verts,[],polys)
 layer=mesh.uv_layers.new()
 for i,loop in enumerate(mesh.loops):layer.data[i].uv=coords[loop.vertex_index]
 obj=bpy.data.objects.new(name,mesh)
 scene.collection.objects.link(obj)
 obj.location=origin
 obj.data.materials.append(mat)
 return obj
# Longitudinal body stations in the side view. Height is measured up from tire contact.
stations=[(416,110,61),(423,81,70),(428,77,74),(453,74,76),(474,64,77),(498,52,77),(521,44,77),(546,41,77),(584,41,77),(607,44,77),(625,48,77),(643,57,77),(666,72,77),(686,82,77),(728,87,77),(758,94,74),(777,101,69),(784,111,63),(787,128,58)]
def station(x,top,w,sign):
 h=174-top
 belt=min(89,h*.85)
 inset=max(0,h-91)*.34
 bottom=21+max(0,abs(x-601)-147)*.16
 return [(x-601,sign*y,z) for y,z in [(0,17),(w-6,bottom),(w-1,44),(w,belt),(w-inset-3,h-4),(w-inset-12,h-1),(0,h)]]
def sideUV(pt):return (pt[0]+601,174-pt[2])
def topUV(pt):return (203-pt[0],324+pt[1]*.97)
body=[];roof=[]
for sign in [-1,1]:
 sections=[station(*s,sign) for s in stations]
 for a,b in zip(sections,sections[1:]):
  for k in range(6):
   f=[a[k],b[k],b[k+1],a[k+1]]
   uv=sideUV if k<5 else topUV
   (body if k<5 else roof).append([(v,uv(v)) for v in f])
for x,top,w in (stations[0],stations[-1]):
 a,b=(station(x,top,w,s) for s in [-1,1])
 def endUV(v):
  if x>600:return (87-v[1]*1.17,163-v[2]*1.26)
  return (600+v[1]*1.42,425-v[2]*1.24)
 for i in range(1,5):
  body.append([(v,endUV(v)) for v in [a[i],b[i],b[i+1],a[i+1]]])
surface('Carroceria e cabine',body)
surface('Capô, teto solar e porta-malas',roof)
# Cylindrical tires, rims and independent wheel axles.
wheels=[]
for x in (495,718.5):
 for sign in [-1,1]:
  cx=x-601
  origin=(cx,sign*70,29)
  tread=[];rim=[]
  def pt(t,d):
   return (cx+29*cos(t),sign*d,29+29*sin(t))
  def vertex(t):
   return (pt(t,79),(x+28.7*cos(t),145-28.7*sin(t)))
  for i in range(64):
   a,b=i*pi/32,(i+1)*pi/32
   tread.append([(v,(0,0)) for v in [pt(a,60),pt(a,79),pt(b,79),pt(b,60)]])
   rim.append([((cx,79*sign,29),(x,145)),vertex(a),vertex(b)])
  wheels.extend([surface('Pneu',tread,rubber,origin),surface('Roda prata',rim,paint,origin)])
cam=bpy.data.cameras.new('Câmera')
cam.type='ORTHO'
cam.ortho_scale=414
camera=bpy.data.objects.new('Câmera',cam)
scene.collection.objects.link(camera)
scene.camera=camera
N=36
scene.frame_end=N
for i in range(N):
 t=i/(N-1)
 angle=.44*(1-t)*(1-t)
 pitch=.028+.11*(1-t)**2
 target=(0,0,78)
 from mathutils import Vector
 camera.location=Vector(target)+Vector((sin(angle)*cos(pitch),-cos(angle)*cos(pitch),sin(pitch)))*850
 camera.rotation_euler=(Vector(target)-camera.location).to_track_quat('-Z','Y').to_euler()
 camera.keyframe_insert('location',frame=i+1)
 camera.keyframe_insert('rotation_euler',frame=i+1)
 for obj in wheels:
  obj.rotation_euler.y=-1.7*(1-t)**2
  obj.keyframe_insert('rotation_euler',frame=i+1)
scene.frame_set(1)
bpy.ops.wm.save_as_mainfile(filepath=str(root/'Jetta.blend'))
for i in range(1,N+1):
 scene.frame_set(i)
 scene.render.filepath=str(root/f'{i:02}.webp')
 bpy.ops.render.render(write_still=True)
 if i in [1,18,N]: print('Quadro',i,flush=True)
print('RENDER_OK')
