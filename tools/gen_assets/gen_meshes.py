#!/usr/bin/env python3
"""
ROB RUN - Stylized Low-Poly Tactical GLB Asset Generator (M4)
Generates all 54 cataloged .glb meshes from scratch with:
- Pivot at base center (0, 0, 0), min_y == 0.0
- Metric scale (1u = 1m), +Z forward, Y up
- Embedded PBR materials (zero external texture dependencies)
"""

import math
from pathlib import Path
import numpy as np
import trimesh
from trimesh.visual.material import PBRMaterial

ROOT = Path(__file__).resolve().parents[2]
MESH_DIR = ROOT / "assets" / "meshes"


def hex_rgba(h: str, alpha: int = 255):
    h = h.lstrip("#")
    return [int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), alpha]


def make_mat(name: str, hex_col: str, rough: float = 0.72, metal: float = 0.08, emissive: str | None = None):
    rgba = [c / 255.0 for c in hex_rgba(hex_col)]
    em = [c / 255.0 for c in hex_rgba(emissive)[:3]] if emissive else [0.0, 0.0, 0.0]
    return PBRMaterial(
        name=name,
        baseColorFactor=rgba,
        roughnessFactor=rough,
        metallicFactor=metal,
        emissiveFactor=em,
    )


def box_part(size, pos=(0, 0, 0), hex_col="#CCCCCC", rough=0.72, metal=0.08, emissive=None, rot_deg=(0, 0, 0), name="box"):
    m = trimesh.creation.box(extents=size)
    if any(rot_deg):
        rx, ry, rz = [math.radians(a) for a in rot_deg]
        T = trimesh.transformations.euler_matrix(rx, ry, rz)
        m.apply_transform(T)
    m.apply_translation(pos)
    m.visual = trimesh.visual.TextureVisuals(material=make_mat(name, hex_col, rough, metal, emissive))
    return m


def cyl_part(radius, height, pos=(0, 0, 0), sections=12, hex_col="#CCCCCC", rough=0.7, metal=0.1, emissive=None, rot_deg=(0, 0, 0), name="cyl"):
    m = trimesh.creation.cylinder(radius=radius, height=height, sections=sections)
    # trimesh cylinder is along Z; rotate 90 deg X so it stands along Y
    m.apply_transform(trimesh.transformations.rotation_matrix(math.radians(90), [1, 0, 0]))
    if any(rot_deg):
        rx, ry, rz = [math.radians(a) for a in rot_deg]
        m.apply_transform(trimesh.transformations.euler_matrix(rx, ry, rz))
    m.apply_translation(pos)
    m.visual = trimesh.visual.TextureVisuals(material=make_mat(name, hex_col, rough, metal, emissive))
    return m


def cone_part(radius, height, pos=(0, 0, 0), sections=10, hex_col="#CCCCCC", rough=0.75, metal=0.05, name="cone"):
    m = trimesh.creation.cone(radius=radius, height=height, sections=sections)
    m.apply_transform(trimesh.transformations.rotation_matrix(math.radians(-90), [1, 0, 0]))
    m.apply_translation(pos)
    m.visual = trimesh.visual.TextureVisuals(material=make_mat(name, hex_col, rough, metal))
    return m


def export_parts(rel_path: str, parts: list[trimesh.Trimesh]):
    out = MESH_DIR / rel_path
    out.parent.mkdir(parents=True, exist_ok=True)
    # Normalize pivot so min_y == 0.0 and center X/Z around 0
    all_bounds = np.array([p.bounds for p in parts])
    min_y = float(np.min(all_bounds[:, 0, 1]))
    cx = float(0.5 * (np.min(all_bounds[:, 0, 0]) + np.max(all_bounds[:, 1, 0])))
    cz = float(0.5 * (np.min(all_bounds[:, 0, 2]) + np.max(all_bounds[:, 1, 2])))
    scene = trimesh.Scene()
    for idx, p in enumerate(parts):
        p = p.copy()
        p.apply_translation([-cx, -min_y, -cz])
        scene.add_geometry(p, node_name=f"part_{idx}", geom_name=f"geom_{idx}")
    scene.export(out, file_type="glb")


def make_building(w, h, d, wall_hex, accent_hex, roof_hex="#3A3F47", floors=2, glass_hex="#4E7B99", sign_emissive=None):
    parts = [
        box_part((w, h, d), (0, h * 0.5, 0), wall_hex, 0.82, 0.04, name="wall"),
        box_part((w + 0.5, 0.45, d + 0.5), (0, h + 0.22, 0), roof_hex, 0.78, 0.12, name="roof"),
        box_part((w + 0.65, 0.32, d + 0.65), (0, h + 0.55, 0), accent_hex, 0.45, 0.2, sign_emissive, name="fascia"),
        # Entrance canopy
        box_part((w * 0.42, 0.28, 1.8), (0, 3.2, d * 0.5 + 0.85), accent_hex, 0.55, 0.2, name="canopy"),
        box_part((w * 0.28, 2.8, 0.22), (0, 1.4, d * 0.5 + 0.05), "#222A35", 0.35, 0.3, name="door"),
    ]
    # Window bands per floor
    for fl in range(floors):
        wy = 2.0 + fl * (h / max(1, floors))
        if wy + 1.0 < h:
            parts.append(box_part((w * 0.82, 1.15, d + 0.14), (0, wy, 0), glass_hex, 0.22, 0.45, name=f"win_z_{fl}"))
            parts.append(box_part((w + 0.14, 1.15, d * 0.76), (0, wy, 0), glass_hex, 0.22, 0.45, name=f"win_x_{fl}"))
    return parts


def make_vehicle(body_hex, cabin_hex, length=4.3, width=2.0, body_h=0.82, cabin_h=0.62, is_van=False, lightbar=False, accent_hex=None):
    wheel_r = 0.36
    wheel_w = 0.26
    parts = []
    # 4 wheels touching Y=0
    for sx in (-1, 1):
        for sz in (-1, 1):
            w_mesh = cyl_part(wheel_r, wheel_w, (sx * (width * 0.48), wheel_r, sz * (length * 0.32)),
                              sections=12, hex_col="#23262C", rough=0.88, metal=0.05, rot_deg=(0, 0, 90), name="wheel")
            parts.append(w_mesh)
    # Chassis & body
    body_y = wheel_r + body_h * 0.5
    parts.append(box_part((width, body_h, length), (0, body_y, 0), body_hex, 0.38, 0.35, name="body"))
    if is_van:
        parts.append(box_part((width * 0.96, cabin_h + 0.55, length * 0.76), (0, body_y + body_h * 0.5 + (cabin_h + 0.55) * 0.5 - 0.05, -length * 0.09), body_hex, 0.48, 0.22, name="cargo_box"))
        parts.append(box_part((width * 0.86, 0.55, 0.18), (0, body_y + body_h * 0.5 + 0.35, length * 0.30), cabin_hex, 0.18, 0.5, name="windshield"))
    else:
        parts.append(box_part((width * 0.84, cabin_h, length * 0.48), (0, body_y + body_h * 0.5 + cabin_h * 0.5 - 0.04, -0.15), cabin_hex, 0.22, 0.45, name="cabin"))
    if accent_hex:
        parts.append(box_part((width + 0.05, 0.18, length * 0.92), (0, body_y + 0.05, 0), accent_hex, 0.4, 0.2, name="stripe"))
    # Headlights (+Z) and taillights (-Z)
    for sx in (-1, 1):
        parts.append(box_part((0.36, 0.18, 0.12), (sx * width * 0.32, body_y + 0.08, length * 0.5 + 0.02), "#FFF6D6", 0.2, 0.1, "#FFF0B5", name="headlight"))
        parts.append(box_part((0.36, 0.16, 0.12), (sx * width * 0.32, body_y + 0.08, -length * 0.5 - 0.02), "#E63946", 0.2, 0.1, "#E63946", name="taillight"))
    if lightbar:
        top_y = body_y + body_h * 0.5 + cabin_h + 0.08
        parts.append(box_part((0.52, 0.18, 0.28), (-0.28, top_y, -0.1), "#E63946", 0.2, 0.1, "#FF3344", name="siren_r"))
        parts.append(box_part((0.52, 0.18, 0.28), (0.28, top_y, -0.1), "#2563EB", 0.2, 0.1, "#3B82F6", name="siren_b"))
    return parts


def make_character(torso_hex, pants_hex, head_hex, vest_hex=None, hat_hex=None, mask=False):
    # Exact 1.75m height
    parts = [
        # Boots + Legs (0.0 -> 0.88m)
        box_part((0.20, 0.86, 0.22), (-0.13, 0.43, 0), pants_hex, 0.82, 0.05, name="leg_l"),
        box_part((0.20, 0.86, 0.22), (0.13, 0.43, 0), pants_hex, 0.82, 0.05, name="leg_r"),
        # Torso (0.86 -> 1.44m)
        box_part((0.50, 0.58, 0.28), (0, 1.15, 0), torso_hex, 0.72, 0.08, name="torso"),
        # Arms
        box_part((0.15, 0.54, 0.17), (-0.34, 1.13, 0), torso_hex, 0.72, 0.05, name="arm_l"),
        box_part((0.15, 0.54, 0.17), (0.34, 1.13, 0), torso_hex, 0.72, 0.05, name="arm_r"),
        # Head (1.45 -> 1.75m)
        box_part((0.28, 0.30, 0.28), (0, 1.60, 0), "#1F232B" if mask else head_hex, 0.65, 0.05, name="head"),
    ]
    if vest_hex:
        parts.append(box_part((0.54, 0.44, 0.33), (0, 1.18, 0), vest_hex, 0.78, 0.12, name="vest"))
    if mask:
        parts.append(box_part((0.22, 0.07, 0.06), (0, 1.63, 0.13), "#E0B694", 0.6, 0.0, name="eye_slit"))
    if hat_hex:
        parts.append(box_part((0.32, 0.08, 0.36), (0, 1.74, 0.03), hat_hex, 0.6, 0.1, name="cap"))
    return parts


def make_weapon(length, body_hex, grip_hex="#23262C", barrel_r=0.025):
    return [
        box_part((0.06, 0.10, length * 0.72), (0, 0.16, length * 0.12), body_hex, 0.35, 0.75, name="receiver"),
        cyl_part(barrel_r, length * 0.42, (0, 0.17, length * 0.50), 8, "#1E2228", 0.3, 0.85, rot_deg=(90, 0, 0), name="barrel"),
        box_part((0.05, 0.15, 0.08), (0, 0.07, -length * 0.12), grip_hex, 0.85, 0.1, rot_deg=(12, 0, 0), name="grip"),
    ]


def generate_all():
    # --- A. Looty Bay Infrastructure (6) ---
    export_parts("city/bridge_segment.glb", [
        box_part((18.0, 0.9, 10.0), (0, 0.45, 0), "#3A3F47", 0.85, 0.08, name="deck"),
        box_part((18.0, 0.8, 0.35), (0, 1.25, 4.8), "#D8D5CE", 0.7, 0.2, name="rail_n"),
        box_part((18.0, 0.8, 0.35), (0, 1.25, -4.8), "#D8D5CE", 0.7, 0.2, name="rail_s"),
        box_part((18.0, 0.08, 0.30), (0, 0.92, 0), "#E8B949", 0.5, 0.05, name="lane_mark"),
    ])
    export_parts("city/road_straight.glb", [
        box_part((8.0, 0.16, 12.0), (0, 0.08, 0), "#3A3F47", 0.88, 0.05, name="asphalt"),
        box_part((0.22, 0.02, 11.6), (0, 0.17, 0), "#E8B949", 0.6, 0.0, name="center_line"),
    ])
    export_parts("city/road_intersection.glb", [
        box_part((12.0, 0.16, 12.0), (0, 0.08, 0), "#3A3F47", 0.88, 0.05, name="asphalt"),
        box_part((1.2, 0.02, 1.2), (0, 0.17, 0), "#D8D5CE", 0.6, 0.0, name="center"),
    ])
    export_parts("city/pier_dock.glb", [
        box_part((8.0, 0.4, 14.0), (0, 1.2, 0), "#8C6848", 0.88, 0.04, name="planks"),
        *[cyl_part(0.24, 1.4, (sx * 3.4, 0.7, sz * 5.6), 8, "#5A4230", 0.9, 0.0, name="piling")
          for sx in (-1, 1) for sz in (-1, 0, 1)],
    ])
    export_parts("city/street_lamp_modern.glb", [
        cyl_part(0.11, 5.2, (0, 2.6, 0), 8, "#4A5260", 0.45, 0.65, name="pole"),
        box_part((0.16, 0.12, 1.4), (0, 5.15, 0.65), "#4A5260", 0.45, 0.65, name="arm"),
        box_part((0.28, 0.10, 0.45), (0, 5.06, 1.2), "#FFF2CC", 0.2, 0.1, "#FFE8A8", name="bulb"),
    ])
    export_parts("city/palm_tree.glb", [
        cyl_part(0.24, 2.4, (0, 1.2, 0), 8, "#8A6244", 0.9, 0.0, rot_deg=(4, 0, 0), name="trunk1"),
        cyl_part(0.19, 2.6, (0, 3.5, 0.18), 8, "#946B4B", 0.9, 0.0, rot_deg=(7, 0, 0), name="trunk2"),
        cyl_part(0.14, 2.2, (0, 5.6, 0.45), 8, "#9E7454", 0.9, 0.0, rot_deg=(5, 0, 0), name="trunk3"),
        *[box_part((0.65, 0.12, 2.6), (math.sin(a) * 1.25, 6.5, 0.55 + math.cos(a) * 1.25),
                   "#4A9E52", 0.75, 0.0, rot_deg=(24, math.degrees(a), 0), name=f"frond_{i}")
          for i, a in enumerate([k * math.pi / 3.0 for k in range(6)])],
    ])

    # --- B. Looty Bay Buildings & Targets (9) ---
    export_parts("city/grand_hotel.glb", make_building(20.0, 14.0, 14.0, "#EAD4C0", "#E63946", "#3A3F47", 4, "#5B8FA8", "#E63946"))
    export_parts("city/looty_bay_bank.glb", make_building(20.0, 13.0, 14.0, "#D8D5CE", "#22C55E", "#2D3748", 3, "#4E7B99", "#22C55E") + [
        cyl_part(0.45, 9.5, (x, 4.75, 7.2), 10, "#E4E1DA", 0.75, 0.05, name=f"col_{i}")
        for i, x in enumerate([-6.5, -2.8, 2.8, 6.5])
    ])
    export_parts("city/police_station.glb", make_building(14.0, 8.0, 10.0, "#C4CEDC", "#2563EB", "#2D3748", 2, "#4E7B99", "#2563EB"))
    export_parts("city/hospital.glb", make_building(12.0, 9.0, 10.0, "#DCDFE4", "#E63946", "#3A3F47", 3, "#5B8FA8") + [
        box_part((2.4, 0.65, 0.25), (0, 6.8, 5.15), "#E63946", 0.3, 0.1, "#E63946", name="cross_h"),
        box_part((0.65, 2.4, 0.25), (0, 6.8, 5.15), "#E63946", 0.3, 0.1, "#E63946", name="cross_v"),
    ])
    export_parts("city/art_gallery.glb", make_building(16.0, 7.0, 10.0, "#E0D2BE", "#E8B949", "#4A3E35", 2, "#6FA0B8"))
    export_parts("city/jewelry_store.glb", make_building(10.0, 5.5, 8.0, "#D5D9E2", "#5BC0EB", "#2D3748", 1, "#7AD0F5", "#5BC0EB"))
    export_parts("city/shop_commercial.glb", make_building(16.0, 9.0, 11.0, "#CFC8BC", "#F59E0B", "#3A3F47", 2, "#4E7B99"))
    export_parts("city/house_loraine.glb", make_building(16.0, 7.5, 11.0, "#E8DCC8", "#63C74D", "#9E5B3C", 2, "#5B8FA8"))
    export_parts("city/gas_station.glb", [
        box_part((12.0, 0.5, 8.0), (0, 4.4, 0), "#D8D5CE", 0.6, 0.2, name="canopy"),
        box_part((12.2, 0.3, 8.2), (0, 4.75, 0), "#F59E0B", 0.4, 0.2, "#F59E0B", name="trim"),
        *[cyl_part(0.25, 4.4, (sx * 4.5, 2.2, sz * 2.8), 8, "#3A3F47", 0.5, 0.5, name="pillar")
          for sx in (-1, 1) for sz in (-1, 1)],
        box_part((1.0, 1.5, 0.7), (-2.0, 0.75, 0), "#E63946", 0.5, 0.3, name="pump1"),
        box_part((1.0, 1.5, 0.7), (2.0, 0.75, 0), "#E63946", 0.5, 0.3, name="pump2"),
    ])

    # --- C. Desert & Bases (6) ---
    export_parts("desert/plot_foundation.glb", [
        box_part((18.0, 0.25, 16.0), (0, 0.125, 0), "#A89B88", 0.9, 0.05, name="slab"),
        box_part((18.3, 0.14, 16.3), (0, 0.08, 0), "#E8B949", 0.6, 0.1, name="rim"),
    ])
    export_parts("desert/base_house.glb", make_building(9.0, 4.2, 7.5, "#C8A986", "#9E5B3C", "#4A2E25", 1, "#4E7B99"))
    export_parts("desert/base_garage.glb", [
        box_part((7.5, 3.6, 8.5), (0, 1.8, 0), "#7A7E86", 0.72, 0.35, name="shell"),
        box_part((5.2, 2.7, 0.25), (0, 1.35, 4.25), "#3A3F47", 0.55, 0.55, name="roller_door"),
    ])
    export_parts("desert/base_wall_defense.glb", [
        box_part((6.0, 2.6, 0.6), (0, 1.3, 0), "#6E665E", 0.88, 0.15, name="wall"),
        box_part((6.1, 0.25, 0.75), (0, 2.7, 0), "#E63946", 0.5, 0.2, name="cap"),
    ])
    export_parts("desert/desert_rock_01.glb", [
        cone_part(3.8, 4.2, (0, 2.1, 0), 7, "#9E5B3C", 0.92, 0.02, name="rock_main"),
        cone_part(2.4, 2.8, (2.1, 1.4, 0.9), 6, "#8C4E32", 0.92, 0.02, name="rock_side"),
    ])
    export_parts("desert/cactus_01.glb", [
        cyl_part(0.24, 3.0, (0, 1.5, 0), 8, "#4A8C4E", 0.85, 0.0, name="stem"),
        cyl_part(0.16, 1.1, (0.48, 1.9, 0), 8, "#4A8C4E", 0.85, 0.0, rot_deg=(0, 0, -25), name="arm_r"),
        cyl_part(0.16, 0.95, (-0.45, 1.55, 0), 8, "#4A8C4E", 0.85, 0.0, rot_deg=(0, 0, 28), name="arm_l"),
    ])

    # --- D. 7 Adjacency Structures (7) ---
    export_parts("desert/adj_arms_factory.glb", make_building(10.0, 5.0, 8.0, "#6E6862", "#E63946", "#3A3F47", 1) + [
        cyl_part(0.55, 4.2, (3.4, 7.1, -2.0), 10, "#4A4E56", 0.7, 0.4, name="chimney")
    ])
    export_parts("desert/adj_gear_factory.glb", make_building(10.0, 5.0, 8.0, "#68707A", "#5BC0EB", "#2D3748", 1))
    export_parts("desert/adj_bunker.glb", [
        box_part((9.0, 2.8, 8.0), (0, 1.4, 0), "#6A6D68", 0.9, 0.15, name="bunker"),
        box_part((9.6, 0.6, 8.6), (0, 3.0, 0), "#4F544E", 0.88, 0.2, name="roof_slab"),
    ])
    export_parts("desert/adj_laboratory.glb", make_building(9.0, 4.8, 8.0, "#D8DFE6", "#B5F23D", "#2D3748", 1, "#62D4F5", "#B5F23D"))
    export_parts("desert/adj_reservoir.glb", [
        cyl_part(4.2, 4.0, (0, 2.0, 0), 14, "#4E7B99", 0.45, 0.4, name="tank"),
        cyl_part(4.35, 0.35, (0, 4.1, 0), 14, "#2E6F7E", 0.3, 0.5, name="rim"),
    ])
    export_parts("desert/adj_checkpoint.glb", [
        box_part((4.0, 3.2, 4.0), (0, 1.6, 0), "#8A7B68", 0.85, 0.1, name="booth"),
        box_part((5.5, 0.18, 0.18), (4.2, 1.2, 0), "#E63946", 0.4, 0.2, name="barrier"),
    ])
    export_parts("desert/adj_black_market.glb", make_building(10.0, 4.5, 8.0, "#2C323E", "#B5F23D", "#12161F", 1, "#3A4658", "#B5F23D"))

    # --- E. Support Nodes (3) ---
    export_parts("hubs/prison_hall.glb", make_building(24.0, 9.0, 18.0, "#8E939E", "#F59E0B", "#4A4E58", 2, "#5A6574"))
    export_parts("hubs/lennys_motel_interior.glb", make_building(26.0, 7.0, 10.0, "#DECBB0", "#F43F5E", "#4A2E25", 2, "#5B8FA8", "#F43F5E"))
    export_parts("hubs/sales_hangar.glb", [
        box_part((14.0, 7.5, 14.0), (0, 3.75, 0), "#9EA6B2", 0.65, 0.45, name="hangar"),
        box_part((14.4, 0.5, 14.4), (0, 7.75, 0), "#E8B949", 0.5, 0.3, name="roof_trim"),
        box_part((9.5, 5.4, 0.3), (0, 2.7, 7.05), "#2D3748", 0.5, 0.4, name="bay_door"),
    ])

    # --- F. Vehicles (5) ---
    export_parts("vehicles/sedan_starter.glb", make_vehicle("#4C6B8A", "#7EA8C8", 4.3, 1.95, 0.82, 0.60))
    export_parts("vehicles/sports_showroom.glb", make_vehicle("#E63946", "#2B323E", 4.4, 2.02, 0.68, 0.50, accent_hex="#F59E0B"))
    export_parts("vehicles/police_interceptor.glb", make_vehicle("#1E2C48", "#E4E8F0", 4.5, 2.04, 0.84, 0.62, lightbar=True, accent_hex="#2563EB"))
    export_parts("vehicles/fence_van.glb", make_vehicle("#35423C", "#688A9A", 4.9, 2.15, 0.95, 0.72, is_van=True, accent_hex="#22C55E"))
    export_parts("vehicles/tax_van.glb", make_vehicle("#3B4554", "#688A9A", 5.1, 2.20, 0.98, 0.75, is_van=True, accent_hex="#E8B949"))

    # --- G. Characters & Equipment (8) ---
    export_parts("chars/char_civilian.glb", make_character("#5BC0EB", "#3A4252", "#E0B694"))
    export_parts("chars/char_criminal_masked.glb", make_character("#C83240", "#262A34", "#E0B694", vest_hex="#1E222A", mask=True))
    export_parts("chars/char_cop.glb", make_character("#2563EB", "#1E293B", "#E0B694", vest_hex="#182234", hat_hex="#1E3A8A"))
    export_parts("chars/char_prisoner.glb", make_character("#F58220", "#E06D14", "#E0B694"))
    export_parts("chars/duffel_bag.glb", [
        box_part((0.68, 0.34, 0.34), (0, 0.17, 0), "#282E38", 0.85, 0.05, name="bag"),
        box_part((0.40, 0.10, 0.08), (0, 0.36, 0), "#E8B949", 0.7, 0.1, name="strap"),
    ])
    export_parts("weapons/pistol_9mm.glb", make_weapon(0.28, "#3A404A"))
    export_parts("weapons/smg_tactical.glb", make_weapon(0.55, "#2C323C"))
    export_parts("weapons/rifle_carbine.glb", make_weapon(0.85, "#252B34"))

    # --- H. Interactive Props (10) ---
    export_parts("props/atm_terminal.glb", [
        box_part((0.92, 2.0, 0.72), (0, 1.0, 0), "#2563EB", 0.5, 0.35, name="body"),
        box_part((0.62, 0.45, 0.08), (0, 1.38, 0.36), "#5BC0EB", 0.2, 0.1, "#5BC0EB", name="screen"),
    ])
    export_parts("props/vault_door.glb", [
        box_part((2.8, 3.0, 0.45), (0, 1.5, 0), "#4A5260", 0.35, 0.82, name="frame"),
        cyl_part(0.65, 0.22, (0, 1.5, 0.28), 12, "#E8B949", 0.3, 0.85, rot_deg=(90, 0, 0), name="wheel"),
    ])
    export_parts("props/laundering_desk.glb", [
        box_part((2.6, 0.95, 1.2), (0, 0.475, 0), "#384640", 0.72, 0.2, name="desk"),
        box_part((0.8, 0.24, 0.48), (-0.4, 1.07, 0), "#22C55E", 0.6, 0.05, "#22C55E", name="cash"),
        box_part((0.55, 0.32, 0.45), (0.65, 1.11, 0), "#2D3748", 0.4, 0.5, name="counter"),
    ])
    export_parts("props/cargo_workbench.glb", [
        box_part((2.8, 0.95, 1.3), (0, 0.475, 0), "#6B543E", 0.85, 0.1, name="bench"),
        box_part((0.9, 0.75, 0.9), (0, 1.32, 0), "#D4A36A", 0.8, 0.05, name="crate"),
    ])
    export_parts("props/cargo_crate.glb", [
        box_part((1.1, 0.95, 1.1), (0, 0.475, 0), "#C48E48", 0.82, 0.1, name="wood"),
        box_part((1.14, 0.14, 1.14), (0, 0.48, 0), "#F59E0B", 0.5, 0.4, name="band"),
    ])
    export_parts("props/cash_stack.glb", [
        box_part((0.75, 0.22, 0.44), (0, 0.11, 0), "#22C55E", 0.65, 0.02, "#22C55E", name="bills"),
        box_part((0.14, 0.24, 0.46), (0, 0.11, 0), "#E8B949", 0.5, 0.1, name="strap"),
    ])
    export_parts("props/roulette_table.glb", [
        box_part((3.2, 0.92, 1.8), (0, 0.46, 0), "#1F7A48", 0.8, 0.05, name="felt"),
        box_part((3.35, 0.18, 1.95), (0, 0.92, 0), "#5E3B24", 0.65, 0.1, name="rail"),
        cyl_part(0.55, 0.18, (-0.85, 1.02, 0), 14, "#E8B949", 0.35, 0.7, name="wheel"),
    ])
    export_parts("props/jammer_device.glb", [
        box_part((0.55, 0.24, 0.38), (0, 0.12, 0), "#2A303C", 0.45, 0.6, name="case"),
        cyl_part(0.025, 0.42, (-0.18, 0.44, 0), 6, "#1E222A", 0.4, 0.8, name="ant1"),
        cyl_part(0.025, 0.42, (0.18, 0.44, 0), 6, "#1E222A", 0.4, 0.8, name="ant2"),
        box_part((0.12, 0.06, 0.12), (0, 0.26, 0), "#F43F5E", 0.2, 0.1, "#F43F5E", name="led"),
    ])
    export_parts("props/breach_decoder.glb", [
        box_part((0.50, 0.20, 0.36), (0, 0.10, 0), "#232834", 0.4, 0.65, name="body"),
        box_part((0.36, 0.04, 0.22), (0, 0.21, 0), "#B5F23D", 0.2, 0.1, "#B5F23D", name="screen"),
    ])
    export_parts("props/nightstand_safe.glb", [
        box_part((1.1, 1.35, 1.0), (0, 0.675, 0), "#3A404D", 0.45, 0.75, name="safe"),
        cyl_part(0.18, 0.12, (0, 0.72, 0.54), 10, "#E8B949", 0.3, 0.85, rot_deg=(90, 0, 0), name="dial"),
    ])

    print("OK: Generated 54 tactical low-poly .glb meshes in assets/meshes/")


if __name__ == "__main__":
    generate_all()
