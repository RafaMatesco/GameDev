#!/usr/bin/env python3
"""
ROB RUN - Power-of-2 Textures & 43 RGBA Transparent Icons Generator (M4)
- Tileable 512x512 terrain/material textures
- 1024x512 Overworld desert map & Looty Bay tactical map
- 43 RGBA 128x128 icons with transparent background and 12% uniform margin
"""

from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
TEX_DIR = ROOT / "assets" / "textures"
ICO_DIR = ROOT / "assets" / "icons"


def hex_rgb(h: str):
    h = h.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16))


def gen_tileable_texture(name: str, base_hex: str, accent_hex: str, mode: str, size: int = 512):
    rng = np.random.default_rng(abs(hash(name)) % (2**32))
    base = np.array(hex_rgb(base_hex), dtype=np.float32)
    acc = np.array(hex_rgb(accent_hex), dtype=np.float32)
    arr = np.tile(base, (size, size, 1))

    noise = rng.normal(0.0, 1.0, (size, size, 1))
    if mode == "grain":
        arr += noise * 9.0
    elif mode == "planks":
        for y in range(0, size, 64):
            arr[y : y + 3, :, :] = acc
        arr += noise * 6.0
    elif mode == "panels":
        for i in range(0, size, 128):
            arr[i : i + 4, :, :] = acc
            arr[:, i : i + 4, :] = acc
        arr += noise * 4.5
    elif mode == "waves":
        yy, xx = np.mgrid[0:size, 0:size]
        wave = np.sin(xx * 2.0 * np.pi / 64.0 + np.sin(yy * 2.0 * np.pi / 128.0)) * 0.5 + 0.5
        arr = arr * (0.88 + 0.14 * wave[..., None]) + acc * (0.10 * wave[..., None])
    elif mode == "concrete":
        arr += noise * 7.0
        for y in range(0, size, 128):
            arr[y : y + 2, :, :] = acc

    img = Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8), mode="RGB")
    img.save(TEX_DIR / name)


def gen_maps():
    # 1. overworld_desert_map.png (1024x512)
    w, h = 1024, 512
    img = Image.new("RGB", (w, h), hex_rgb("#161D29"))
    dr = ImageDraw.Draw(img)
    # Subtle topographic bands
    for r in range(420, 60, -45):
        col = (22 + (420 - r) // 35, 30 + (420 - r) // 30, 42 + (420 - r) // 45)
        dr.ellipse((w // 2 - r, h // 2 - r // 2, w // 2 + r, h // 2 + r // 2), outline=col, width=2)
    # Subtle coastal strip on bottom right
    dr.polygon([(w - 220, h), (w, h - 180), (w, h)], fill=hex_rgb("#1E4658"))
    img.save(TEX_DIR / "overworld_desert_map.png")

    # 2. looty_bay_tactical_map.png (1024x512)
    img2 = Image.new("RGB", (w, h), hex_rgb("#225768"))
    dr2 = ImageDraw.Draw(img2)
    # 3 islands
    dr2.rounded_rectangle((70, 50, 340, 460), radius=24, fill=hex_rgb("#D8CCA8"), outline=hex_rgb("#EDE0C4"), width=4)
    dr2.rounded_rectangle((390, 80, 634, 430), radius=22, fill=hex_rgb("#D4C9A8"), outline=hex_rgb("#EDE0C4"), width=4)
    dr2.rounded_rectangle((684, 50, 954, 460), radius=24, fill=hex_rgb("#D0C8AA"), outline=hex_rgb("#EDE0C4"), width=4)
    # East-West highway + 2 central bridges + North bridge
    dr2.rectangle((20, 238, 1004, 274), fill=hex_rgb("#3A3F47"))
    dr2.rectangle((260, 88, 764, 114), fill=hex_rgb("#4E7B99"))
    img2.save(TEX_DIR / "looty_bay_tactical_map.png")


def gen_icon(name: str, shape: str, primary_hex: str, accent_hex: str = "#FFFFFF"):
    sz = 128
    # 12% uniform margin -> inner box [16..112]
    m = 16
    img = Image.new("RGBA", (sz, sz), (0, 0, 0, 0))
    dr = ImageDraw.Draw(img)
    pcol = hex_rgb(primary_hex) + (255,)
    acol = hex_rgb(accent_hex) + (255,)
    bg = (18, 22, 31, 235)

    # Clean tactical badge backing strictly inside 12% margin
    dr.rounded_rectangle((m, m, sz - m, sz - m), radius=18, fill=bg, outline=pcol, width=4)

    cx, cy = sz // 2, sz // 2
    if shape == "house":
        dr.polygon([(cx, 32), (94, 62), (34, 62)], fill=pcol)
        dr.rectangle((42, 62, 86, 94), fill=acol)
    elif shape == "pin":
        dr.ellipse((42, 30, 86, 74), fill=pcol)
        dr.polygon([(46, 62), (82, 62), (cx, 98)], fill=pcol)
        dr.ellipse((55, 43, 73, 61), fill=acol)
    elif shape == "star":
        dr.polygon([(cx, 30), (74, 54), (98, 58), (78, 74), (84, 98), (cx, 84), (44, 98), (50, 74), (30, 58), (54, 54)], fill=pcol)
    elif shape == "shield":
        dr.polygon([(38, 34), (90, 34), (88, 70), (cx, 98), (40, 70)], fill=pcol, outline=acol, width=3)
    elif shape == "gun":
        dr.rectangle((34, 48, 94, 64), fill=pcol)
        dr.rectangle((42, 64, 58, 90), fill=acol)
    elif shape == "box":
        dr.rectangle((36, 40, 92, 90), fill=pcol, outline=acol, width=3)
        dr.line((36, 64, 92, 64), fill=acol, width=4)
    elif shape == "cash":
        dr.rounded_rectangle((30, 44, 98, 84), radius=6, fill=pcol, outline=acol, width=3)
        dr.ellipse((52, 52, 76, 76), fill=acol)
    elif shape == "mask":
        dr.ellipse((36, 32, 92, 96), fill=pcol)
        dr.rectangle((46, 52, 60, 62), fill=acol)
        dr.rectangle((68, 52, 82, 62), fill=acol)
    elif shape == "device":
        dr.rectangle((40, 52, 88, 92), fill=pcol, outline=acol, width=3)
        dr.line((52, 52, 52, 32), fill=acol, width=4)
        dr.line((76, 52, 76, 32), fill=acol, width=4)
    elif shape == "cross":
        dr.rectangle((54, 34, 74, 94), fill=pcol)
        dr.rectangle((34, 54, 94, 74), fill=pcol)
    else:
        dr.polygon([(cx, 32), (96, cy), (cx, 96), (32, cy)], fill=pcol, outline=acol, width=3)

    img.save(ICO_DIR / name)


def generate_all():
    TEX_DIR.mkdir(parents=True, exist_ok=True)
    ICO_DIR.mkdir(parents=True, exist_ok=True)

    # 9 Tileable Textures (512x512)
    gen_tileable_texture("tex_asphalt.png", "#3A3F47", "#2D3138", "grain")
    gen_tileable_texture("tex_sidewalk.png", "#B8B4AC", "#8F8B84", "panels")
    gen_tileable_texture("tex_beach_sand.png", "#EDE0C4", "#D8C6A2", "grain")
    gen_tileable_texture("tex_desert_sand.png", "#D4A36A", "#BA874E", "grain")
    gen_tileable_texture("tex_desert_rock.png", "#9E5B3C", "#6E3C26", "concrete")
    gen_tileable_texture("tex_concrete_wall.png", "#D8D5CE", "#A8A59E", "concrete")
    gen_tileable_texture("tex_wood_planks.png", "#966F4B", "#5E432B", "planks")
    gen_tileable_texture("tex_metal_panel.png", "#5A6574", "#3B434F", "panels")
    gen_tileable_texture("tex_water_surface.png", "#2E6F7E", "#4FA4B8", "waves")
    gen_maps()

    # 43 RGBA Transparent Icons (128x128, 12% margin)
    icons = [
        # Overworld Nav (4)
        ("nav_home.png", "house", "#63C74D", "#FFFFFF"),
        ("nav_sales_center.png", "box", "#F59E0B", "#FFFFFF"),
        ("nav_hub.png", "star", "#F43F5E", "#FFFFFF"),
        ("nav_looty_bay.png", "pin", "#5BC0EB", "#FFFFFF"),
        # Looty Bay Map Pins (12)
        ("pin_bank.png", "cash", "#22C55E", "#FFFFFF"),
        ("pin_hotel.png", "star", "#F43F5E", "#FFFFFF"),
        ("pin_police.png", "shield", "#2563EB", "#FFFFFF"),
        ("pin_hospital.png", "cross", "#E63946", "#FFFFFF"),
        ("pin_gallery.png", "diamond", "#E8B949", "#FFFFFF"),
        ("pin_jewelry.png", "diamond", "#5BC0EB", "#FFFFFF"),
        ("pin_shop.png", "box", "#F59E0B", "#FFFFFF"),
        ("pin_atm.png", "cash", "#5BC0EB", "#FFFFFF"),
        ("pin_fence.png", "cash", "#B5F23D", "#12161F"),
        ("pin_cargo.png", "box", "#F59E0B", "#FFFFFF"),
        ("pin_smuggler.png", "pin", "#D4A36A", "#FFFFFF"),
        ("pin_territory_flag.png", "star", "#63C74D", "#FFFFFF"),
        # Roles & Status (6)
        ("role_civilian.png", "pin", "#5BC0EB", "#FFFFFF"),
        ("role_criminal.png", "mask", "#E63946", "#FFFFFF"),
        ("role_cop.png", "shield", "#2563EB", "#FFFFFF"),
        ("status_bounty.png", "star", "#F43F5E", "#FFFFFF"),
        ("status_mask.png", "mask", "#E63946", "#F59E0B"),
        ("status_jail_years.png", "shield", "#F59E0B", "#FFFFFF"),
        # Adjacency Structures (7)
        ("adj_arms.png", "gun", "#E63946", "#FFFFFF"),
        ("adj_gear.png", "shield", "#5BC0EB", "#FFFFFF"),
        ("adj_bunker.png", "shield", "#63C74D", "#FFFFFF"),
        ("adj_lab.png", "device", "#B5F23D", "#12161F"),
        ("adj_reservoir.png", "diamond", "#2E6F7E", "#FFFFFF"),
        ("adj_checkpoint.png", "star", "#F59E0B", "#FFFFFF"),
        ("adj_black_market.png", "cash", "#B5F23D", "#12161F"),
        # Inventory & Black Market (14)
        ("item_pistol.png", "gun", "#94A3B8", "#FFFFFF"),
        ("item_smg.png", "gun", "#5BC0EB", "#FFFFFF"),
        ("item_rifle.png", "gun", "#E63946", "#FFFFFF"),
        ("item_ammo.png", "box", "#E8B949", "#FFFFFF"),
        ("item_vest.png", "shield", "#4E7B99", "#FFFFFF"),
        ("item_bag.png", "box", "#8C6848", "#FFFFFF"),
        ("item_medkit.png", "cross", "#E63946", "#FFFFFF"),
        ("item_lockpick.png", "device", "#E8B949", "#FFFFFF"),
        ("item_jammer.png", "device", "#F43F5E", "#FFFFFF"),
        ("item_breach_decoder.png", "device", "#B5F23D", "#12161F"),
        ("item_cargo_box.png", "box", "#F59E0B", "#FFFFFF"),
        ("item_cash_dirty.png", "cash", "#F59E0B", "#FFFFFF"),
        ("item_cash_clean.png", "cash", "#22C55E", "#FFFFFF"),
        ("item_settlement_title.png", "house", "#E8B949", "#FFFFFF"),
    ]
    for fname, shape, pcol, acol in icons:
        gen_icon(fname, shape, pcol, acol)

    print(f"OK: Generated 11 textures in assets/textures/ and {len(icons)} RGBA icons in assets/icons/")


if __name__ == "__main__":
    generate_all()
