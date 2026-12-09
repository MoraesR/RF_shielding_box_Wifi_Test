import os
import math
import bpy
import bmesh
from mathutils import Vector, Matrix, Euler

PROJECT_ROOT = r"D:\05_Projetos_Dev\Simulacao_cKPI_WiFi"
OUT_FBX_DIR = os.path.join(PROJECT_ROOT, "Assets3D", "fbx")
OUT_BLEND_PATH = os.path.join(PROJECT_ROOT, "Assets3D", "blender", "Bancada_KPI_WiFi_Master.blend")

os.makedirs(OUT_FBX_DIR, exist_ok=True)
os.makedirs(os.path.dirname(OUT_BLEND_PATH), exist_ok=True)


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.unit_settings.scale_length = 1.0


def make_material(name, base_color, metallic=0.0, roughness=0.5, emission=None, emission_strength=0.0):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    if bsdf:
        bsdf.inputs["Base Color"].default_value = (*base_color, 1.0)
        bsdf.inputs["Metallic"].default_value = metallic
        bsdf.inputs["Roughness"].default_value = roughness
        if emission is not None and "Emission Color" in bsdf.inputs:
            bsdf.inputs["Emission Color"].default_value = (*emission, 1.0)
            bsdf.inputs["Emission Strength"].default_value = emission_strength
    return mat


def create_materials():
    return {
        "esd_top": make_material("M_ESD_TableTop", (0.10, 0.12, 0.15), metallic=0.05, roughness=0.55),
        "steel_dark": make_material("M_Steel_Dark", (0.12, 0.13, 0.16), metallic=0.85, roughness=0.35),
        "alu_box": make_material("M_Aluminum_ShieldBox", (0.42, 0.46, 0.52), metallic=0.88, roughness=0.28),
        "alu_bright": make_material("M_Aluminum_Bright", (0.68, 0.72, 0.78), metallic=0.92, roughness=0.22),
        "rf_foam": make_material("M_RF_AbsorberFoam", (0.04, 0.045, 0.055), metallic=0.0, roughness=0.92),
        "copper_gasket": make_material("M_Copper_Gasket", (0.78, 0.46, 0.22), metallic=0.92, roughness=0.25),
        "brass_sma": make_material("M_Brass_SMA", (0.85, 0.65, 0.18), metallic=0.95, roughness=0.20),
        "honeycomb": make_material("M_Honeycomb_Metal", (0.58, 0.52, 0.28), metallic=0.88, roughness=0.30),
        "fan_blade": make_material("M_Fan_Blade", (0.14, 0.65, 0.88), metallic=0.15, roughness=0.35),
        "acrylic_fixture": make_material("M_Acrylic_Fixture", (0.75, 0.85, 0.92), metallic=0.05, roughness=0.15),
        "dut_body": make_material("M_DUT_ThermalBody", (0.12, 0.58, 0.88), metallic=0.65, roughness=0.28),
        "oled_screen": make_material("M_OLED_Screen", (0.03, 0.09, 0.16), metallic=0.10, roughness=0.08, emission=(0.05, 0.22, 0.40), emission_strength=0.6),
        "camera_glass": make_material("M_Camera_Glass", (0.02, 0.02, 0.03), metallic=0.25, roughness=0.05),
        "ap_chassis": make_material("M_AP_Chassis", (0.18, 0.20, 0.24), metallic=0.35, roughness=0.40),
        "ap_antenna": make_material("M_AP_Antenna", (0.08, 0.09, 0.11), metallic=0.15, roughness=0.45),
        "led_green": make_material("M_LED_Green", (0.10, 0.95, 0.45), metallic=0.0, roughness=0.20, emission=(0.10, 0.95, 0.45), emission_strength=2.5),
        "led_cyan": make_material("M_LED_Cyan", (0.10, 0.82, 1.00), metallic=0.0, roughness=0.20, emission=(0.10, 0.82, 1.00), emission_strength=2.2),
        "atten_body": make_material("M_Attenuator_Body", (0.16, 0.21, 0.28), metallic=0.75, roughness=0.32),
        "laptop_body": make_material("M_Laptop_Body", (0.22, 0.24, 0.28), metallic=0.82, roughness=0.28),
        "laptop_keys": make_material("M_Laptop_Keys", (0.05, 0.055, 0.065), metallic=0.05, roughness=0.65),
        "rubber": make_material("M_Rubber_Foot", (0.03, 0.03, 0.035), metallic=0.0, roughness=0.88),
        "lab_floor": make_material("M_LabFloor_Epoxy", (0.72, 0.75, 0.78), metallic=0.05, roughness=0.35),
        "lab_wall": make_material("M_LabWall_White", (0.88, 0.90, 0.93), metallic=0.0, roughness=0.65),
        "lab_accent": make_material("M_LabWall_Accent", (0.16, 0.34, 0.56), metallic=0.05, roughness=0.50),
        "lab_ceiling": make_material("M_LabCeiling", (0.90, 0.92, 0.95), metallic=0.0, roughness=0.75),
        "lab_led": make_material("M_LabLED_Panel", (1.0, 1.0, 1.0), metallic=0.0, roughness=0.10, emission=(0.95, 0.98, 1.0), emission_strength=6.0),
        "whiteboard": make_material("M_Whiteboard", (0.95, 0.96, 0.98), metallic=0.0, roughness=0.15),
    }


def add_box(bm, size, center=(0, 0, 0), rot_euler=(0, 0, 0), mat_idx=0, bevel_width=0.0):
    b_tmp = bmesh.new()
    bmesh.ops.create_cube(b_tmp, size=1.0)
    scale_mat = Matrix.Diagonal((size[0], size[1], size[2], 1.0))
    bmesh.ops.transform(b_tmp, matrix=scale_mat, verts=b_tmp.verts)
    if bevel_width > 0.0:
        bmesh.ops.bevel(
            b_tmp,
            geom=list(b_tmp.edges),
            offset=bevel_width,
            segments=2,
            affect='EDGES',
            clamp_overlap=True,
        )
    rot_mat = Euler(rot_euler, 'XYZ').to_matrix().to_4x4()
    trans_mat = Matrix.Translation(Vector(center))
    bmesh.ops.transform(b_tmp, matrix=trans_mat @ rot_mat, verts=b_tmp.verts)
    for f in b_tmp.faces:
        f.material_index = mat_idx

    # Copy into main bm
    vert_map = {}
    for v in b_tmp.verts:
        vert_map[v.index] = bm.verts.new(v.co)
    for f in b_tmp.faces:
        try:
            nf = bm.faces.new([vert_map[v.index] for v in f.verts])
            nf.material_index = f.material_index
        except ValueError:
            pass
    b_tmp.free()


def add_cylinder(bm, radius, depth, segments=20, center=(0, 0, 0), rot_euler=(0, 0, 0), mat_idx=0):
    b_tmp = bmesh.new()
    bmesh.ops.create_cone(
        b_tmp,
        cap_ends=True,
        cap_tris=False,
        segments=segments,
        radius1=radius,
        radius2=radius,
        depth=depth,
    )
    rot_mat = Euler(rot_euler, 'XYZ').to_matrix().to_4x4()
    trans_mat = Matrix.Translation(Vector(center))
    bmesh.ops.transform(b_tmp, matrix=trans_mat @ rot_mat, verts=b_tmp.verts)
    for f in b_tmp.faces:
        f.material_index = mat_idx

    vert_map = {}
    for v in b_tmp.verts:
        vert_map[v.index] = bm.verts.new(v.co)
    for f in b_tmp.faces:
        try:
            nf = bm.faces.new([vert_map[v.index] for v in f.verts])
            nf.material_index = f.material_index
        except ValueError:
            pass
    b_tmp.free()


def add_pyramid(bm, base_w, base_d, height, center=(0, 0, 0), rot_euler=(0, 0, 0), mat_idx=0):
    b_tmp = bmesh.new()
    hw, hd = base_w * 0.5, base_d * 0.5
    v0 = b_tmp.verts.new((-hw, -hd, 0.0))
    v1 = b_tmp.verts.new((hw, -hd, 0.0))
    v2 = b_tmp.verts.new((hw, hd, 0.0))
    v3 = b_tmp.verts.new((-hw, hd, 0.0))
    vt = b_tmp.verts.new((0.0, 0.0, height))
    b_tmp.faces.new((v3, v2, v1, v0))
    b_tmp.faces.new((v0, v1, vt))
    b_tmp.faces.new((v1, v2, vt))
    b_tmp.faces.new((v2, v3, vt))
    b_tmp.faces.new((v3, v0, vt))
    bmesh.ops.recalc_face_normals(b_tmp, faces=b_tmp.faces)

    rot_mat = Euler(rot_euler, 'XYZ').to_matrix().to_4x4()
    trans_mat = Matrix.Translation(Vector(center))
    bmesh.ops.transform(b_tmp, matrix=trans_mat @ rot_mat, verts=b_tmp.verts)
    for f in b_tmp.faces:
        f.material_index = mat_idx

    vert_map = {}
    for v in b_tmp.verts:
        vert_map[v.index] = bm.verts.new(v.co)
    for f in b_tmp.faces:
        try:
            nf = bm.faces.new([vert_map[v.index] for v in f.verts])
            nf.material_index = f.material_index
        except ValueError:
            pass
    b_tmp.free()


def finalize_and_export(name, bm, materials, location=(0, 0, 0)):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    for mat in materials:
        obj.data.materials.append(mat)

    # Smart UV unwrap + smooth shading by angle
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj

    # Export at origin so UE5 actor placement is exact
    obj.location = (0.0, 0.0, 0.0)
    fbx_path = os.path.join(OUT_FBX_DIR, f"{name}.fbx")
    bpy.ops.export_scene.fbx(
        filepath=fbx_path,
        use_selection=True,
        global_scale=1.0,
        apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_NONE',
        axis_forward='-Y',
        axis_up='Z',
        mesh_smooth_type='FACE',
        use_mesh_modifiers=True,
        add_leaf_bones=False,
        bake_anim=False,
    )
    print(f"[OK] Exported {fbx_path}")

    # Place in master .blend preview layout
    obj.location = location
    return obj


def build_lab_workbench(mats):
    bm = bmesh.new()
    # Tabletop surface at Z = 0.83m (thickness 0.05m -> center 0.805m)
    add_box(bm, (2.20, 1.10, 0.05), (0, 0, 0.805), mat_idx=0, bevel_width=0.008)
    # Metallic edge trim under table
    add_box(bm, (2.14, 1.04, 0.045), (0, 0, 0.76), mat_idx=1, bevel_width=0.004)
    # 4 heavy steel legs
    for sx in (-1.00, 1.00):
        for sy in (-0.46, 0.46):
            add_box(bm, (0.06, 0.06, 0.74), (sx, sy, 0.39), mat_idx=1, bevel_width=0.004)
            add_cylinder(bm, 0.04, 0.025, 16, (sx, sy, 0.0125), mat_idx=2)
    # Lower structural crossbars
    add_box(bm, (2.00, 0.04, 0.04), (0, 0.46, 0.18), mat_idx=1, bevel_width=0.003)
    add_box(bm, (0.04, 0.92, 0.04), (-1.00, 0, 0.18), mat_idx=1, bevel_width=0.003)
    add_box(bm, (0.04, 0.92, 0.04), (1.00, 0, 0.18), mat_idx=1, bevel_width=0.003)
    # Rear cable management rail
    add_box(bm, (2.10, 0.04, 0.08), (0, 0.51, 0.87), mat_idx=1, bevel_width=0.004)
    return finalize_and_export("SM_LabWorkbench", bm, [mats["esd_top"], mats["steel_dark"], mats["rubber"]], (0, 0, 0))


def build_shieldbox_base(mats):
    # Origin at bottom center (0,0,0), sits at Z=0.83m on workbench
    bm = bmesh.new()
    # Outer aluminum shell: 0.72 x 0.52 x 0.44m
    add_box(bm, (0.72, 0.52, 0.03), (0, 0, 0.015), mat_idx=0, bevel_width=0.005)      # bottom
    add_box(bm, (0.72, 0.025, 0.44), (0, 0.2475, 0.22), mat_idx=0, bevel_width=0.005) # back
    add_box(bm, (0.025, 0.52, 0.44), (-0.3475, 0, 0.22), mat_idx=0, bevel_width=0.005)# left
    add_box(bm, (0.025, 0.52, 0.44), (0.3475, 0, 0.22), mat_idx=0, bevel_width=0.005) # right
    add_box(bm, (0.72, 0.025, 0.11), (0, -0.2475, 0.055), mat_idx=0, bevel_width=0.005)# front lip

    # Copper RF gasket perimeter rim
    add_box(bm, (0.70, 0.012, 0.010), (0, 0.2475, 0.442), mat_idx=2)
    add_box(bm, (0.012, 0.50, 0.010), (-0.3475, 0, 0.442), mat_idx=2)
    add_box(bm, (0.012, 0.50, 0.010), (0.3475, 0, 0.442), mat_idx=2)

    # Internal RF Absorber Foam base & pyramidal anechoic cones!
    add_box(bm, (0.66, 0.46, 0.016), (0, 0, 0.038), mat_idx=1)
    add_box(bm, (0.66, 0.018, 0.37), (0, 0.226, 0.23), mat_idx=1)

    # Array of pyramidal RF absorber cones along back wall & floor perimeter
    for ix in range(-5, 6):
        px = ix * 0.058
        for iz in range(0, 5):
            pz = 0.08 + iz * 0.068
            add_pyramid(bm, 0.052, 0.052, 0.045, (px, 0.217, pz), rot_euler=(math.radians(90), 0, 0), mat_idx=1)
        # Floor rear strip cones
        add_pyramid(bm, 0.052, 0.052, 0.032, (px, 0.175, 0.046), mat_idx=1)

    # Brass SMA Bulkhead Connectors on left I/O panel (X = -0.365)
    for sy in (-0.07, 0.0, 0.07):
        add_cylinder(bm, 0.011, 0.035, 16, (-0.368, sy, 0.15), rot_euler=(0, math.radians(90), 0), mat_idx=3)
        add_cylinder(bm, 0.016, 0.008, 6, (-0.362, sy, 0.15), rot_euler=(0, math.radians(90), 0), mat_idx=3)

    # Filtered USB / RJ45 I/O plate on right lower wall
    add_box(bm, (0.015, 0.14, 0.08), (0.362, -0.10, 0.11), mat_idx=4, bevel_width=0.002)

    # Front chrome compression latches
    for lx in (-0.22, 0.22):
        add_box(bm, (0.035, 0.025, 0.06), (lx, -0.268, 0.07), mat_idx=4, bevel_width=0.003)

    return finalize_and_export(
        "SM_ShieldBoxBase",
        bm,
        [mats["alu_box"], mats["rf_foam"], mats["copper_gasket"], mats["brass_sma"], mats["alu_bright"]],
        (0, 0, 0.83),
    )


def build_shieldbox_lid(mats):
    # Origin at top center of Shield Box (0, 0, 0), sits flush when closed!
    # Slot 0 = Transparent inspection glass pane (replaced with M_ShieldBox_GlassLid in UE5)
    # Slot 1 = Slim aluminum perimeter frame, Slot 2 = Copper RF gasket
    bm = bmesh.new()
    # Transparent center glass plate (0.66 x 0.46 x 0.008 m)
    add_box(bm, (0.66, 0.46, 0.008), (0, 0, 0.008), mat_idx=0)
    # Slim aluminum perimeter frame (4 bars so closed state is unmistakably clear!)
    add_box(bm, (0.72, 0.032, 0.018), (0,  0.244, 0.009), mat_idx=1, bevel_width=0.003)
    add_box(bm, (0.72, 0.032, 0.018), (0, -0.244, 0.009), mat_idx=1, bevel_width=0.003)
    add_box(bm, (0.032, 0.46, 0.018), (-0.344, 0, 0.009), mat_idx=1, bevel_width=0.003)
    add_box(bm, (0.032, 0.46, 0.018), ( 0.344, 0, 0.009), mat_idx=1, bevel_width=0.003)
    # Copper RF gasket rim underneath
    add_box(bm, (0.70, 0.012, 0.006), (0, -0.252, 0.001), mat_idx=2)
    add_box(bm, (0.70, 0.012, 0.006), (0,  0.252, 0.001), mat_idx=2)

    return finalize_and_export(
        "SM_ShieldBoxLid",
        bm,
        [mats["acrylic_fixture"], mats["alu_bright"], mats["copper_gasket"]],
        (0, 0, 1.27),
    )


def build_honeycomb_fan_unit(mats):
    # Origin at center of vent; mounts externally on X = +-0.37m
    bm = bmesh.new()
    # Mounting flange frame (4 bars forming open square aperture)
    add_box(bm, (0.03, 0.18, 0.02), (0, 0, 0.08), mat_idx=0, bevel_width=0.003)
    add_box(bm, (0.03, 0.18, 0.02), (0, 0, -0.08), mat_idx=0, bevel_width=0.003)
    add_box(bm, (0.03, 0.02, 0.16), (0, 0.08, 0), mat_idx=0, bevel_width=0.003)
    add_box(bm, (0.03, 0.02, 0.16), (0, -0.08, 0), mat_idx=0, bevel_width=0.003)

    # Honeycomb waveguide grille lattice inside aperture
    for i in range(-3, 4):
        offset = i * 0.021
        add_box(bm, (0.024, 0.145, 0.003), (0, 0, offset), mat_idx=1)
        add_box(bm, (0.024, 0.003, 0.145), (0, offset, 0), mat_idx=1)

    # External fan housing ring (4 corner posts + outer ring frame)
    for sy in (-0.078, 0.078):
        for sz in (-0.078, 0.078):
            add_cylinder(bm, 0.007, 0.05, 10, (0.025, sy, sz), rot_euler=(0, math.radians(90), 0), mat_idx=2)

    return finalize_and_export(
        "SM_HoneycombFanUnit",
        bm,
        [mats["steel_dark"], mats["honeycomb"], mats["alu_bright"]],
        (-0.37, 0, 1.12),
    )


def build_fan_rotor(mats):
    # Origin at center; spins around X axis
    bm = bmesh.new()
    # Central motor hub
    add_cylinder(bm, 0.022, 0.022, 20, (0, 0, 0), rot_euler=(0, math.radians(90), 0), mat_idx=0)
    # 7 angled aerodynamic blades
    num_blades = 7
    for i in range(num_blades):
        ang = (2.0 * math.pi * i) / num_blades
        b_len = 0.048
        cy = math.cos(ang) * 0.042
        cz = math.sin(ang) * 0.042
        add_box(
            bm,
            (0.004, b_len, 0.020),
            (0.0, cy, cz),
            rot_euler=(ang, math.radians(26), 0),
            mat_idx=1,
            bevel_width=0.001,
        )

    return finalize_and_export("SM_FanRotor", bm, [mats["steel_dark"], mats["fan_blade"]], (-0.40, 0, 1.12))


def build_dut_fixture(mats):
    # RF-transparent acrylic/PLA angled cradle; origin at bottom center
    bm = bmesh.new()
    add_box(bm, (0.14, 0.18, 0.015), (0, 0, 0.0075), mat_idx=0, bevel_width=0.003)
    # Two side cradle risers
    add_box(bm, (0.014, 0.15, 0.045), (-0.052, 0, 0.032), mat_idx=0, bevel_width=0.003)
    add_box(bm, (0.014, 0.15, 0.045), (0.052, 0, 0.032), mat_idx=0, bevel_width=0.003)
    # Crossbar support + front retention lip
    add_box(bm, (0.11, 0.025, 0.012), (0, 0.04, 0.046), mat_idx=0, bevel_width=0.002)
    add_box(bm, (0.11, 0.025, 0.012), (0, -0.04, 0.046), mat_idx=0, bevel_width=0.002)
    add_box(bm, (0.09, 0.012, 0.018), (0, -0.082, 0.056), mat_idx=0, bevel_width=0.002)

    return finalize_and_export("SM_DUT_Fixture", bm, [mats["acrylic_fixture"]], (0.14, 0, 0.865))


def build_dut_android(mats):
    # Origin at bottom center of phone; Slot 0 = Thermal Body (dynamic heat-map in UE5!)
    bm = bmesh.new()
    # Main aluminum/glass body (7.8 x 16.2 x 0.95 cm)
    add_box(bm, (0.078, 0.162, 0.0095), (0, 0, 0.005), mat_idx=0, bevel_width=0.003)
    # Front OLED display (top face)
    add_box(bm, (0.071, 0.152, 0.002), (0, 0, 0.0102), mat_idx=1, bevel_width=0.0005)
    # Rear camera island + 3 lenses (bottom face)
    add_box(bm, (0.028, 0.052, 0.003), (-0.018, 0.045, -0.0008), mat_idx=2, bevel_width=0.001)
    for cy in (0.032, 0.046, 0.060):
        add_cylinder(bm, 0.006, 0.003, 14, (-0.018, cy, -0.002), mat_idx=2)
    # Side power/volume buttons + USB-C port
    add_box(bm, (0.003, 0.024, 0.003), (0.040, 0.020, 0.005), mat_idx=3)
    add_box(bm, (0.003, 0.012, 0.003), (0.040, -0.005, 0.005), mat_idx=3)
    add_box(bm, (0.012, 0.004, 0.004), (0, -0.081, 0.005), mat_idx=3)

    return finalize_and_export(
        "SM_DUT_Android",
        bm,
        [mats["dut_body"], mats["oled_screen"], mats["camera_glass"], mats["alu_bright"]],
        (0.14, 0, 0.92),
    )


def build_ap_wifi7(mats):
    # Origin at bottom center; Slot 0 = Chassis (dynamic APHeatMID in UE5!)
    bm = bmesh.new()
    # Main beveled router body (21 x 16 x 4.5 cm)
    add_box(bm, (0.21, 0.16, 0.044), (0, 0, 0.024), mat_idx=0, bevel_width=0.007)
    # Rubber feet
    for fx in (-0.08, 0.08):
        for fy in (-0.06, 0.06):
            add_cylinder(bm, 0.009, 0.006, 12, (fx, fy, 0.003), mat_idx=3)
    # Top cooling vent ribs
    for vy in (-0.04, -0.02, 0.0, 0.02, 0.04):
        add_box(bm, (0.14, 0.006, 0.005), (0, vy, 0.047), mat_idx=1)
    # Front LED status bar
    add_box(bm, (0.075, 0.006, 0.005), (0, -0.081, 0.024), mat_idx=2)
    # 4 articulated RP-SMA dipole antennas (brass collar + tapered dark paddle)
    antenna_coords = [(-0.085, 0.072), (0.085, 0.072), (-0.085, -0.065), (0.085, -0.065)]
    for ax, ay in antenna_coords:
        add_cylinder(bm, 0.006, 0.014, 12, (ax, ay, 0.048), mat_idx=4)
        add_box(bm, (0.011, 0.007, 0.135), (ax, ay, 0.118), mat_idx=1, bevel_width=0.002)

    return finalize_and_export(
        "SM_AP_WiFi7",
        bm,
        [mats["ap_chassis"], mats["ap_antenna"], mats["led_cyan"], mats["rubber"], mats["brass_sma"]],
        (-0.68, 0, 0.83),
    )


def build_rf_attenuator(mats):
    # Programmable USB RF Attenuator; origin at bottom center
    bm = bmesh.new()
    # Brushed aluminum lab instrument enclosure (16 x 12 x 6 cm)
    add_box(bm, (0.16, 0.12, 0.056), (0, 0, 0.032), mat_idx=0, bevel_width=0.005)
    # Status LED (Slot 1 -> dynamic AttenuatorLedMID in UE5!)
    add_box(bm, (0.035, 0.006, 0.009), (-0.04, -0.061, 0.042), mat_idx=1)
    # Front recessed OLED readout screen
    add_box(bm, (0.065, 0.005, 0.028), (0.025, -0.060, 0.032), mat_idx=2)
    # Brass SMA RF IN / OUT connectors on left & right sides
    add_cylinder(bm, 0.009, 0.026, 16, (-0.090, 0, 0.032), rot_euler=(0, math.radians(90), 0), mat_idx=3)
    add_cylinder(bm, 0.009, 0.026, 16, (0.090, 0, 0.032), rot_euler=(0, math.radians(90), 0), mat_idx=3)
    # Rubber feet
    for fx in (-0.06, 0.06):
        for fy in (-0.045, 0.045):
            add_cylinder(bm, 0.008, 0.006, 12, (fx, fy, 0.003), mat_idx=4)

    return finalize_and_export(
        "SM_RFAttenuator",
        bm,
        [mats["atten_body"], mats["led_green"], mats["oled_screen"], mats["brass_sma"], mats["rubber"]],
        (-0.52, -0.18, 0.83),
    )


def build_qa_laptop(mats):
    # Engineering QA Laptop; origin at bottom center
    bm = bmesh.new()
    # Slim metallic unibody base (34 x 24 x 1.6 cm)
    add_box(bm, (0.34, 0.24, 0.016), (0, 0, 0.008), mat_idx=0, bevel_width=0.003)
    # Keyboard deck & trackpad
    add_box(bm, (0.29, 0.115, 0.003), (0, 0.030, 0.0165), mat_idx=1)
    add_box(bm, (0.10, 0.065, 0.002), (0, -0.068, 0.0162), mat_idx=1)
    # Angled display lid (106 deg open -> tilted back 16 deg)
    tilt = math.radians(-16)
    lid_center = (0, 0.145, 0.118)
    add_box(bm, (0.34, 0.010, 0.22), lid_center, rot_euler=(tilt, 0, 0), mat_idx=0, bevel_width=0.002)
    # Glowing display panel on front of lid
    add_box(bm, (0.318, 0.004, 0.198), (0, 0.139, 0.118), rot_euler=(tilt, 0, 0), mat_idx=2)

    return finalize_and_export(
        "SM_QALaptop",
        bm,
        [mats["laptop_body"], mats["laptop_keys"], mats["oled_screen"]],
        (0.74, 0, 0.83),
    )


def build_lab_shell(mats):
    # Spacious, bright modern RF & QA Engineering Lab shell (11.0m x 8.4m x 3.6m)
    # Fits both single-bench and side-by-side A/B comparison setups comfortably.
    bm = bmesh.new()
    W, D, H = 11.00, 8.40, 3.60
    hw, hd = W * 0.5, D * 0.5

    # Epoxy anti-static floor (top surface at Z = 0.0)
    add_box(bm, (W, D, 0.06), (0, 0, -0.03), mat_idx=0)
    # Suspended ceiling at Z = 3.60m
    add_box(bm, (W, D, 0.08), (0, 0, H + 0.04), mat_idx=3)

    # 4 Bright white lab walls
    add_box(bm, (W, 0.14, H), (0,  hd, H * 0.5), mat_idx=1)  # Back wall (+Y)
    add_box(bm, (W, 0.14, H), (0, -hd, H * 0.5), mat_idx=1)  # Front wall (-Y)
    add_box(bm, (0.14, D, H), (-hw, 0, H * 0.5), mat_idx=1)  # Left wall (-X)
    add_box(bm, (0.14, D, H), ( hw, 0, H * 0.5), mat_idx=1)  # Right wall (+X)

    # Engineering blue dado accent band + metallic baseboards
    add_box(bm, (W - 0.16, 0.02, 0.15), (0,  hd - 0.08, 1.18), mat_idx=2)
    add_box(bm, (0.02, D - 0.16, 0.15), (-hw + 0.08, 0, 1.18), mat_idx=2)
    add_box(bm, (0.02, D - 0.16, 0.15), ( hw - 0.08, 0, 1.18), mat_idx=2)
    add_box(bm, (W - 0.16, 0.03, 0.10), (0,  hd - 0.08, 0.05), mat_idx=4)
    add_box(bm, (0.03, D - 0.16, 0.10), (-hw + 0.08, 0, 0.05), mat_idx=4)
    add_box(bm, (0.03, D - 0.16, 0.10), ( hw - 0.08, 0, 0.05), mat_idx=4)

    return finalize_and_export(
        "SM_LabShell",
        bm,
        [mats["lab_floor"], mats["lab_wall"], mats["lab_accent"], mats["lab_ceiling"], mats["steel_dark"]],
        (0, 0, 0),
    )


def build_lab_led_panel(mats):
    # Independent ceiling LED panel light fixture (origin at top mounting center)
    bm = bmesh.new()
    add_box(bm, (1.10, 0.55, 0.03), (0, 0, -0.015), mat_idx=0, bevel_width=0.004)
    add_box(bm, (1.02, 0.47, 0.015), (0, 0, -0.035), mat_idx=1)
    return finalize_and_export("SM_LabLED_Panel", bm, [mats["steel_dark"], mats["lab_led"]], (0, 0.90, 3.20))


def build_lab_whiteboard(mats):
    # Independent wall-mounted engineering whiteboard (origin at back center)
    bm = bmesh.new()
    add_box(bm, (2.10, 0.04, 1.10), (0, -0.02, 0), mat_idx=0, bevel_width=0.005)
    add_box(bm, (2.02, 0.02, 1.02), (0, -0.04, 0), mat_idx=1)
    # Marker tray along bottom edge
    add_box(bm, (0.80, 0.06, 0.02), (0, -0.05, -0.54), mat_idx=0, bevel_width=0.002)
    return finalize_and_export("SM_LabWhiteboard", bm, [mats["steel_dark"], mats["whiteboard"]], (0.10, 2.74, 1.85))


def build_lab_rf_rack(mats):
    # Independent 19" RF Instrumentation Rack (origin at floor center)
    bm = bmesh.new()
    add_box(bm, (0.68, 0.65, 1.95), (0, 0, 0.975), mat_idx=0, bevel_width=0.008)
    for rz in (0.45, 0.85, 1.25, 1.60):
        add_box(bm, (0.58, 0.04, 0.24), (0, -0.32, rz), mat_idx=1, bevel_width=0.003)
        add_box(bm, (0.20, 0.01, 0.12), (-0.12, -0.342, rz), mat_idx=2)
        add_box(bm, (0.03, 0.01, 0.02), (0.18, -0.342, rz + 0.04), mat_idx=3)
    return finalize_and_export(
        "SM_LabRFRack",
        bm,
        [mats["steel_dark"], mats["alu_box"], mats["oled_screen"], mats["led_green"]],
        (-2.10, 2.25, 0),
    )


def build_lab_cabinet(mats):
    # Independent Lab Storage Cabinet (origin at floor center)
    bm = bmesh.new()
    add_box(bm, (1.10, 0.55, 0.95), (0, 0, 0.475), mat_idx=0, bevel_width=0.006)
    add_box(bm, (1.14, 0.59, 0.04), (0, 0, 0.97), mat_idx=1, bevel_width=0.005)
    # Drawer/door seam lines & handles
    for dx in (-0.26, 0.26):
        add_box(bm, (0.018, 0.025, 0.14), (dx, -0.285, 0.62), mat_idx=2, bevel_width=0.002)
    return finalize_and_export(
        "SM_LabCabinet",
        bm,
        [mats["alu_box"], mats["steel_dark"], mats["alu_bright"]],
        (2.15, 2.30, 0),
    )


def main():
    clear_scene()
    mats = create_materials()

    build_lab_workbench(mats)
    build_shieldbox_base(mats)
    build_shieldbox_lid(mats)
    build_honeycomb_fan_unit(mats)
    build_fan_rotor(mats)
    build_dut_fixture(mats)
    build_dut_android(mats)
    build_ap_wifi7(mats)
    build_rf_attenuator(mats)
    build_qa_laptop(mats)
    build_lab_shell(mats)
    build_lab_led_panel(mats)
    build_lab_whiteboard(mats)
    build_lab_rf_rack(mats)
    build_lab_cabinet(mats)

    bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND_PATH)
    print(f"[OK] Saved master Blender file: {OUT_BLEND_PATH}")


if __name__ == "__main__":
    main()
