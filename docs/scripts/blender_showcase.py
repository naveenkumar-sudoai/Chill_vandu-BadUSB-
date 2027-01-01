"""Blender 5.2.6 LTS headless studio render script for Chill Vandu Rev 2.0.

Imports the real KiCad-exported GLB (`docs/assets/renders/chill_vandu.glb`),
sets up a sleek dark matte studio backdrop with key/fill/rim area lights, and
renders high-resolution hero promo visuals (front hero, back hero, dual floating).
"""
import math
import sys
from pathlib import Path
import bpy
from mathutils import Vector, Euler

ROOT = Path(__file__).resolve().parents[2]
GLB_PATH = ROOT / "docs" / "assets" / "renders" / "chill_vandu.glb"
OUT_DIR = ROOT / "docs" / "assets" / "renders"
OUT_DIR.mkdir(parents=True, exist_ok=True)

def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)

def setup_cycles(samples=64, res_x=1600, res_y=1000):
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'
    scene.cycles.device = 'CPU'
    scene.cycles.samples = samples
    scene.cycles.use_denoising = False  # safe across minimal CPU builds
    scene.cycles.max_bounces = 6
    scene.cycles.diffuse_bounces = 3
    scene.cycles.glossy_bounces = 3
    scene.cycles.transmission_bounces = 2
    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = 'PNG'
    scene.render.image_settings.color_mode = 'RGBA'
    scene.view_settings.view_transform = 'AgX' if 'AgX' in bpy.types.ColorManagedViewSettings.bl_rna.properties['view_transform'].enum_items.keys() else 'Standard'
    scene.view_settings.exposure = 0.2

    # Dark studio world gradient
    world = bpy.data.worlds.new("StudioWorld")
    scene.world = world
    world.use_nodes = True
    nt = world.node_tree
    nt.nodes.clear()
    bg = nt.nodes.new("ShaderNodeBackground")
    bg.inputs["Color"].default_value = (0.018, 0.028, 0.042, 1.0)
    bg.inputs["Strength"].default_value = 0.55
    out = nt.nodes.new("ShaderNodeOutputWorld")
    nt.links.new(bg.outputs["Background"], out.inputs["Surface"])

def import_board(name_prefix="Board"):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(GLB_PATH))
    new_objs = [o for o in bpy.data.objects if o not in before]
    parent = bpy.data.objects.new(name_prefix, None)
    bpy.context.collection.objects.link(parent)
    for o in new_objs:
        if o.parent is None:
            o.parent = parent
    bpy.context.view_layer.update()

    # Compute world bounds of all meshes
    pts = []
    for o in new_objs:
        if o.type == 'MESH':
            for corner in o.bound_box:
                pts.append(o.matrix_world @ Vector(corner))
    mn = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    mx = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    center = (mn + mx) * 0.5
    size = mx - mn
    max_dim = max(size.x, size.y, size.z)

    # Center child roots around parent origin & normalize scale so max_dim == 1.0
    scale = 1.0 / max_dim if max_dim > 0 else 1.0
    parent.scale = (scale, scale, scale)
    for o in new_objs:
        if o.parent == parent:
            o.location = o.location - center
    bpy.context.view_layer.update()
    print(f"Imported {name_prefix}: {len(new_objs)} objects, raw size={size}, scale={scale:.3f}")
    return parent, size * scale

def add_area_light(name, loc, target, energy, size, color=(1,1,1)):
    ld = bpy.data.lights.new(name=name, type='AREA')
    ld.energy = energy
    ld.size = size
    ld.color = color
    lo = bpy.data.objects.new(name, ld)
    bpy.context.collection.objects.link(lo)
    lo.location = Vector(loc)
    direction = Vector(target) - lo.location
    lo.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()
    return lo

def add_studio_floor(z=-0.22):
    bpy.ops.mesh.primitive_plane_add(size=18.0, location=(0, 0, z))
    floor = bpy.context.active_object
    mat = bpy.data.materials.new("MatteFloor")
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (0.022, 0.032, 0.048, 1.0)
    bsdf.inputs["Roughness"].default_value = 0.42
    if "Specular IOR Level" in bsdf.inputs:
        bsdf.inputs["Specular IOR Level"].default_value = 0.4
    floor.data.materials.append(mat)
    return floor

def add_camera(loc, target, lens=52):
    cd = bpy.data.cameras.new("Cam")
    cd.lens = lens
    co = bpy.data.objects.new("Cam", cd)
    bpy.context.collection.objects.link(co)
    co.location = Vector(loc)
    direction = Vector(target) - co.location
    co.rotation_euler = direction.to_track_quat('-Z', 'Y').to_euler()
    bpy.context.scene.camera = co
    return co

def setup_studio_lights():
    # Crisp neutral-cool key, soft warm fill, electric cyan rim
    add_area_light("Key",  (1.5, -1.6, 1.8), (0, 0, 0), energy=140, size=1.4, color=(0.98, 0.99, 1.0))
    add_area_light("Fill", (-1.8, -0.8, 1.1), (0, 0, 0), energy=48,  size=2.0, color=(0.75, 0.88, 1.0))
    add_area_light("Rim",  (0.2,  1.9, 1.0), (0, 0, 0), energy=95,  size=1.2, color=(0.25, 0.85, 0.98))
    add_area_light("Under",(0.0, -0.2, -1.2), (0, 0, 0), energy=22, size=1.6, color=(0.20, 0.80, 0.65))

def render_shot(filename):
    bpy.context.scene.render.filepath = str(OUT_DIR / filename)
    bpy.ops.render.render(write_still=True)
    print("Rendered", filename)

def enrich_soldermask_materials():
    """Deepen solder mask green slightly for rich studio contrast."""
    for mat in bpy.data.materials:
        if not mat.use_nodes:
            continue
        lname = mat.name.lower()
        if "soldermask" in lname or "mask" in lname:
            bsdf = mat.node_tree.nodes.get("Principled BSDF")
            if bsdf and not bsdf.inputs["Base Color"].is_linked:
                bsdf.inputs["Base Color"].default_value = (0.015, 0.14, 0.075, 1.0)
                bsdf.inputs["Roughness"].default_value = 0.28
                if "Coat Weight" in bsdf.inputs:
                    bsdf.inputs["Coat Weight"].default_value = 0.35

def main():
    clear_scene()
    setup_cycles(samples=48, res_x=1600, res_y=1000)
    b1, _ = import_board("BoardTop")
    enrich_soldermask_materials()
    add_studio_floor(z=-0.30)
    setup_studio_lights()

    # Shot 1: Hero Top-Side 3/4 view (skip when --dual-only)
    if "--dual-only" not in sys.argv:
        b1.rotation_euler = Euler((math.radians(14), math.radians(-10), math.radians(28)), 'XYZ')
        b1.location = (0, 0, 0.04)
        add_camera((0.0, -1.78, 1.28), (0, 0, 0.02), lens=48)
        render_shot("hero_front_studio.png")

        # Shot 2: Hero Bottom-Side 3/4 view (flipped cleanly facing camera!)
        b1.rotation_euler = Euler((math.radians(192), math.radians(10), math.radians(-148)), 'XYZ')
        b1.location = (0, 0, 0.04)
        cam = bpy.context.scene.camera
        cam.location = Vector((0.0, -1.78, 1.32))
        cam.rotation_euler = (Vector((0, 0, 0.02)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
        cam.data.lens = 48
        render_shot("hero_back_studio.png")
    else:
        add_camera((0.0, -2.95, 2.08), (0, 0, 0.02), lens=46)
    cam = bpy.context.scene.camera

    # Shot 3: Dual-Board Floating Showcase (cleanly separated side-by-side!)
    b2, _ = import_board("BoardBack")
    enrich_soldermask_materials()
    b1.rotation_euler = Euler((math.radians(18), math.radians(-10), math.radians(22)), 'XYZ')
    b1.location = (-0.72, 0.0, 0.05)
    b2.rotation_euler = Euler((math.radians(196), math.radians(10), math.radians(-158)), 'XYZ')
    b2.location = (0.72, 0.0, 0.05)
    cam.location = Vector((0.0, -2.95, 2.08))
    cam.rotation_euler = (Vector((0, 0, 0.02)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
    cam.data.lens = 46
    render_shot("hero_dual_studio.png")

if __name__ == "__main__":
    main()
