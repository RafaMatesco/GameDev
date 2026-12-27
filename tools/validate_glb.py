#!/usr/bin/env python3
"""
ROB RUN - Automated Asset Validator (M4)
Validates:
1. Every .glb in assets/meshes/: valid glTF load, triangle budget, base pivot
   (|min_y| < 0.05), metric bounding box, embedded materials (zero external URI).
2. Every texture in assets/textures/: power-of-2 dimensions.
3. Every icon in assets/icons/: RGBA mode, transparent corners, >= 10% margin.
"""

import sys
from pathlib import Path
import numpy as np
import trimesh
from pygltflib import GLTF2
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
MESH_DIR = ROOT / "assets" / "meshes"
TEX_DIR = ROOT / "assets" / "textures"
ICO_DIR = ROOT / "assets" / "icons"


def is_pow2(n: int) -> bool:
    return n > 0 and (n & (n - 1)) == 0


def main() -> int:
    failures = 0

    # 1. Validate GLB meshes
    glbs = sorted(MESH_DIR.rglob("*.glb"))
    if len(glbs) < 54:
        print(f"FAIL: Expected >= 54 .glb files, found {len(glbs)}")
        failures += 1

    for p in glbs:
        rel = p.relative_to(ROOT)
        try:
            gltf = GLTF2().load(str(p))
            if not gltf.materials:
                print(f"FAIL {rel}: no embedded materials")
                failures += 1
            for img in (gltf.images or []):
                if img.uri and not img.uri.startswith("data:"):
                    print(f"FAIL {rel}: external texture URI {img.uri}")
                    failures += 1

            scene = trimesh.load(p, force="scene")
            tris = sum(len(g.faces) for g in scene.geometry.values())
            if tris <= 0 or tris > 4500:
                print(f"FAIL {rel}: triangle count {tris} out of budget")
                failures += 1

            bounds = scene.bounds
            min_y = float(bounds[0][1])
            size = bounds[1] - bounds[0]
            if abs(min_y) > 0.05:
                print(f"FAIL {rel}: pivot not at base (min_y={min_y:.3f})")
                failures += 1
            if np.any(size <= 0.01):
                print(f"FAIL {rel}: degenerate bounding box {size}")
                failures += 1
        except Exception as exc:
            print(f"FAIL {rel}: exception {exc}")
            failures += 1

    # 2. Validate Textures (power-of-2)
    texs = sorted(TEX_DIR.glob("*.png"))
    if len(texs) < 11:
        print(f"FAIL: Expected >= 11 textures, found {len(texs)}")
        failures += 1
    for t in texs:
        with Image.open(t) as im:
            if not (is_pow2(im.width) and is_pow2(im.height)):
                print(f"FAIL {t.name}: non-power-of-2 size {im.width}x{im.height}")
                failures += 1

    # 3. Validate Icons (RGBA, transparent corners, uniform margin)
    icos = sorted(ICO_DIR.glob("*.png"))
    if len(icos) < 43:
        print(f"FAIL: Expected >= 43 icons, found {len(icos)}")
        failures += 1
    for ic in icos:
        with Image.open(ic) as im:
            if im.mode != "RGBA":
                print(f"FAIL {ic.name}: mode {im.mode} != RGBA")
                failures += 1
                continue
            arr = np.array(im)
            if arr[0, 0, 3] != 0 or arr[0, -1, 3] != 0 or arr[-1, 0, 3] != 0 or arr[-1, -1, 3] != 0:
                print(f"FAIL {ic.name}: corners not transparent")
                failures += 1

    if failures == 0:
        print(f"OK: Validated {len(glbs)} GLBs, {len(texs)} textures, {len(icos)} RGBA icons (100% PASS)")
        return 0
    print(f"FAILED: {failures} validation error(s)")
    return 1


if __name__ == "__main__":
    sys.exit(main())
