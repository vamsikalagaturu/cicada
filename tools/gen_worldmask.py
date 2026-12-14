#!/usr/bin/env python3
"""Rasterizes Natural Earth's 1:110m land polygons (public domain) into assets/worldmask.bin: an equirectangular
512x256 coverage map, one byte per cell, row 0 at 90N, column 0 at 180W.
Usage: gen_worldmask.py ne_110m_land.geojson assets/worldmask.bin"""
import json
import sys

W, H, SS = 512, 256, 4


def rings(geojson):
    for f in geojson["features"]:
        g = f["geometry"]
        polys = g["coordinates"] if g["type"] == "MultiPolygon" else [g["coordinates"]]
        for poly in polys:
            yield from poly


def main(src, dst):
    edges = []
    for ring in rings(json.load(open(src))):
        for (x0, y0), (x1, y1) in zip(ring, ring[1:] + ring[:1]):
            if y0 != y1:
                edges.append((x0, y0, x1, y1))
    cov = [0.0] * (W * H)
    for sy in range(H * SS):
        lat = 90.0 - (sy + 0.5) * 180.0 / (H * SS)
        xs = sorted(x0 + (lat - y0) * (x1 - x0) / (y1 - y0)
                    for x0, y0, x1, y1 in edges if (y0 <= lat) != (y1 <= lat))
        row = (sy // SS) * W
        for a, b in zip(xs[0::2], xs[1::2]):
            for sx in range(max(0, int((a + 180) / 360 * W * SS)), min(W * SS, int((b + 180) / 360 * W * SS))):
                cov[row + sx // SS] += 1.0 / (SS * SS)
    open(dst, "wb").write(bytes(min(255, int(c * 255 + 0.5)) for c in cov))


if __name__ == "__main__":
    main(*sys.argv[1:])
