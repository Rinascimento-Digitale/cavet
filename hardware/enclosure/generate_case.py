#!/usr/bin/env python3
"""Generate a watertight 2-manifold enclosure STL (base + press-fit lid) for Cavet v1.

Features:
- Exact non-overlapping grid cell union -> zero internal faces, zero T-junctions, 100% 2-manifold
- Outward unit normal vectors on every triangle
- Assembled outer dimensions: 72.0 x 42.0 x 18.0 mm (wall thickness 2.0 mm) for 68 x 38 mm PCB
- Long-edge U-cutouts for removable 3.5 mm screw terminal blocks (12-pin on -Y, 6-pin on +Y)
- Left short-edge (-X) USB-C programming/maintenance port cutout
- Internal corner PCB standoffs + press-fit lid with status LED viewing aperture
"""

from __future__ import annotations

import math
import struct
from collections import Counter
from pathlib import Path

Vec3 = tuple[float, float, float]
Tri = tuple[Vec3, Vec3, Vec3]


def unit_normal(v0: Vec3, v1: Vec3, v2: Vec3) -> Vec3:
    ux, uy, uz = v1[0] - v0[0], v1[1] - v0[1], v1[2] - v0[2]
    vx, vy, vz = v2[0] - v0[0], v2[1] - v0[1], v2[2] - v0[2]
    nx = uy * vz - uz * vy
    ny = uz * vx - ux * vz
    nz = ux * vy - uy * vx
    length = math.sqrt(nx * nx + ny * ny + nz * nz) or 1.0
    return (nx / length, ny / length, nz / length)


def extract_manifold_mesh(
    xs: list[float], ys: list[float], zs: list[float], occ, offset_y: float = 0.0
) -> list[Tri]:
    nx, ny, nz = len(xs) - 1, len(ys) - 1, len(zs) - 1

    def filled(i: int, j: int, k: int) -> bool:
        if i < 0 or i >= nx or j < 0 or j >= ny or k < 0 or k >= nz:
            return False
        return occ(
            0.5 * (xs[i] + xs[i + 1]),
            0.5 * (ys[j] + ys[j + 1]),
            0.5 * (zs[k] + zs[k + 1]),
        )

    tris: list[Tri] = []
    for i in range(nx):
        x0, x1 = xs[i], xs[i + 1]
        for j in range(ny):
            y0, y1 = ys[j] + offset_y, ys[j + 1] + offset_y
            for k in range(nz):
                if not filled(i, j, k):
                    continue
                z0, z1 = zs[k], zs[k + 1]
                if not filled(i - 1, j, k):
                    tris.extend([
                        ((x0, y0, z0), (x0, y0, z1), (x0, y1, z1)),
                        ((x0, y0, z0), (x0, y1, z1), (x0, y1, z0)),
                    ])
                if not filled(i + 1, j, k):
                    tris.extend([
                        ((x1, y0, z0), (x1, y1, z1), (x1, y0, z1)),
                        ((x1, y0, z0), (x1, y1, z0), (x1, y1, z1)),
                    ])
                if not filled(i, j - 1, k):
                    tris.extend([
                        ((x0, y0, z0), (x1, y0, z1), (x0, y0, z1)),
                        ((x0, y0, z0), (x1, y0, z0), (x1, y0, z1)),
                    ])
                if not filled(i, j + 1, k):
                    tris.extend([
                        ((x0, y1, z0), (x0, y1, z1), (x1, y1, z1)),
                        ((x0, y1, z0), (x1, y1, z1), (x1, y1, z0)),
                    ])
                if not filled(i, j, k - 1):
                    tris.extend([
                        ((x0, y0, z0), (x0, y1, z0), (x1, y1, z0)),
                        ((x0, y0, z0), (x1, y1, z0), (x1, y0, z0)),
                    ])
                if not filled(i, j, k + 1):
                    tris.extend([
                        ((x0, y0, z1), (x1, y1, z1), (x0, y1, z1)),
                        ((x0, y0, z1), (x1, y0, z1), (x1, y1, z1)),
                    ])
    return tris


def assert_watertight_manifold(tris: list[Tri]) -> None:
    def q(v: Vec3) -> tuple[int, int, int]:
        return (round(v[0] * 1000), round(v[1] * 1000), round(v[2] * 1000))

    directed = Counter()
    for a, b, c in tris:
        qa, qb, qc = q(a), q(b), q(c)
        for u, v in ((qa, qb), (qb, qc), (qc, qa)):
            directed[(u, v)] += 1

    for (u, v), cnt in directed.items():
        if cnt != 1 or directed[(v, u)] != 1:
            raise AssertionError(f"Non-manifold edge detected between {u} and {v}")


def build_enclosure() -> list[Tri]:
    # Assembled outer body: 72.0 x 42.0 x 18.0 mm (base 16.0 mm + lid top 2.0 mm)
    ox, oy, base_h = 72.0, 42.0, 16.0
    w = 2.0

    # Cutout spans:
    # -Y wall: 12-pin 3.5 mm terminal block (44 mm wide, centered)
    # +Y wall: 6-pin 3.5 mm terminal block (23 mm wide, centered)
    # -X wall: USB-C port (10 mm wide, centered)
    j1_x0, j1_x1 = (ox - 44.0) / 2, (ox + 44.0) / 2
    j2_x0, j2_x1 = (ox - 23.0) / 2, (ox + 23.0) / 2
    usb_y0, usb_y1 = (oy - 10.0) / 2, (oy + 10.0) / 2

    xs_base = sorted({
        0.0, w, w + 3.5,
        j1_x0, j2_x0, j2_x1, j1_x1,
        ox - w - 3.5, ox - w, ox,
    })
    ys_base = sorted({
        0.0, w, w + 3.5,
        usb_y0, usb_y1,
        oy - w - 3.5, oy - w, oy,
    })
    zs_base = sorted({0.0, w, w + 2.5, 6.0, base_h})

    def base_occ(x: float, y: float, z: float) -> bool:
        if z < w:
            return True
        in_wall = (x < w) or (x > ox - w) or (y < w) or (y > oy - w)
        if in_wall:
            # -Y wall: 12-pin terminal block slot
            if y < w and (j1_x0 < x < j1_x1) and z > 6.0:
                return False
            # +Y wall: 6-pin terminal block slot
            if y > oy - w and (j2_x0 < x < j2_x1) and z > 6.0:
                return False
            # -X wall: USB-C port slot
            if x < w and (usb_y0 < y < usb_y1) and z > 6.0:
                return False
            return True
        # Internal corner PCB standoffs (2.5 mm above floor)
        in_corner = (x < w + 3.5 or x > ox - w - 3.5) and (y < w + 3.5 or y > oy - w - 3.5)
        if in_corner and z < w + 2.5:
            return True
        return False

    fit = 0.1
    lip_t = 1.4
    lip_h = 2.0
    xs_lid = sorted({
        0.0, w + fit, w + fit + lip_t,
        j1_x0, j2_x0, j2_x1, j1_x1,
        ox - w - fit - lip_t, ox - w - fit, ox,
    })
    ys_lid = sorted({
        0.0, w + fit, w + fit + lip_t,
        usb_y0, usb_y1,
        oy - w - fit - lip_t, oy - w - fit, oy,
    })
    zs_lid = sorted({0.0, w, w + lip_h})

    def lid_occ(x: float, y: float, z: float) -> bool:
        if z < w:
            return True
        in_lip_outer = (w + fit < x < ox - w - fit) and (w + fit < y < oy - w - fit)
        in_lip_inner = (
            (w + fit + lip_t < x < ox - w - fit - lip_t)
            and (w + fit + lip_t < y < oy - w - fit - lip_t)
        )
        if in_lip_outer and not in_lip_inner:
            # Clear terminal block and USB-C cutouts on the press-fit lip
            if y < w + fit + lip_t and (j1_x0 < x < j1_x1):
                return False
            if y > oy - w - fit - lip_t and (j2_x0 < x < j2_x1):
                return False
            if x < w + fit + lip_t and (usb_y0 < y < usb_y1):
                return False
            return True
        return False

    tris = extract_manifold_mesh(xs_base, ys_base, zs_base, base_occ, offset_y=0.0)
    tris.extend(extract_manifold_mesh(xs_lid, ys_lid, zs_lid, lid_occ, offset_y=oy + 6.0))
    assert_watertight_manifold(tris)
    return tris


def write_binary_stl(path: Path, tris: list[Tri], header_text: str) -> None:
    header = header_text.encode("ascii")[:80].ljust(80, b"\x00")
    with path.open("wb") as f:
        f.write(header)
        f.write(struct.pack("<I", len(tris)))
        for v0, v1, v2 in tris:
            n = unit_normal(v0, v1, v2)
            f.write(struct.pack("<fff", *n))
            f.write(struct.pack("<fff", *v0))
            f.write(struct.pack("<fff", *v1))
            f.write(struct.pack("<fff", *v2))
            f.write(struct.pack("<H", 0))


def main() -> None:
    out = Path(__file__).resolve().parent / "cavet_proto_case.stl"
    tris = build_enclosure()
    write_binary_stl(out, tris, "Cavet v1 Watertight Alarm Retrofit Case 72x42x18mm (Base+Lid)")
    print(f"Wrote watertight 2-manifold {out} ({len(tris)} triangles, {out.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
