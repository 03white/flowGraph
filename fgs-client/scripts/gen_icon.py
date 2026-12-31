#!/usr/bin/env python3
"""Generate FGS app icon (legacy v1 design) (PNG) using only the Python standard library.

Design: blue gradient rounded square + white flowchart nodes (rounded rect ->
diamond -> rounded rect) connected by orthogonal arrows.
"""
import math
import os
import struct
import sys
import zlib

BASE = 1024
SS = 2  # supersampling factor
W = BASE * SS
H = W


def put_pixel(buf, x, y, r, g, b, a):
    if x < 0 or y < 0 or x >= W or y >= H or a <= 0:
        return
    idx = (y * W + x) * 4
    if a >= 255:
        buf[idx] = r
        buf[idx + 1] = g
        buf[idx + 2] = b
        buf[idx + 3] = 255
        return
    sa = a / 255.0
    da = buf[idx + 3] / 255.0
    out_a = sa + da * (1 - sa)
    if out_a <= 0:
        return
    buf[idx] = int(round((r * sa + buf[idx] * da * (1 - sa)) / out_a))
    buf[idx + 1] = int(round((g * sa + buf[idx + 1] * da * (1 - sa)) / out_a))
    buf[idx + 2] = int(round((b * sa + buf[idx + 2] * da * (1 - sa)) / out_a))
    buf[idx + 3] = int(round(out_a * 255))


def blend_rect(buf, x0, y0, x1, y1, color_fn):
    for y in range(max(0, y0), min(H, y1)):
        for x in range(max(0, x0), min(W, x1)):
            c = color_fn(x, y)
            if c:
                put_pixel(buf, x, y, *c)


def draw_rounded_rect(buf, x, y, w, h, r, color, stroke=None):
    """Coordinates in 1024-base space; color=(r,g,b,a) or callable."""
    sx, sy, sw, sh, sr = x * SS, y * SS, w * SS, h * SS, r * SS
    x0, y0 = int(sx), int(sy)
    x1, y1 = int(sx + sw) + 1, int(sy + sh) + 1
    for py in range(max(0, y0), min(H, y1)):
        cy = py + 0.5
        for px in range(max(0, x0), min(W, x1)):
            cx = px + 0.5
            dx = max(sx + sr - cx, 0.0, cx - (sx + sw - sr))
            dy = max(sy + sr - cy, 0.0, cy - (sy + sh - sr))
            dist = math.hypot(dx, dy)
            if dist <= sr:
                if callable(color):
                    c = color(cx, cy, sx, sy, sw, sh)
                else:
                    c = color
                if c:
                    put_pixel(buf, px, py, *c)


def draw_polygon(buf, pts, color):
    pts = [(x * SS, y * SS) for x, y in pts]
    ys = [p[1] for p in pts]
    ymin, ymax = int(min(ys)), int(max(ys)) + 1
    n = len(pts)
    for py in range(max(0, ymin), min(H, ymax)):
        y = py + 0.5
        xs = []
        for i in range(n):
            x1, y1 = pts[i]
            x2, y2 = pts[(i + 1) % n]
            if (y1 <= y < y2) or (y2 <= y < y1):
                t = (y - y1) / (y2 - y1)
                xs.append(x1 + t * (x2 - x1))
        xs.sort()
        for i in range(0, len(xs) - 1, 2):
            for px in range(max(0, int(xs[i])), min(W, int(xs[i + 1]) + 1)):
                put_pixel(buf, px, py, *color)


def draw_thick_segment(buf, p1, p2, width, color):
    """Rounded cap line segment, base coords."""
    x1, y1 = p1[0] * SS, p1[1] * SS
    x2, y2 = p2[0] * SS, p2[1] * SS
    r = width * SS / 2.0
    x0 = int(min(x1, x2) - r - 2)
    xe = int(max(x1, x2) + r + 3)
    y0 = int(min(y1, y2) - r - 2)
    ye = int(max(y1, y2) + r + 3)
    vx, vy = x2 - x1, y2 - y1
    l2 = vx * vx + vy * vy
    for py in range(max(0, y0), min(H, ye)):
        cy = py + 0.5
        for px in range(max(0, x0), min(W, xe)):
            cx = px + 0.5
            if l2 <= 1e-6:
                d = math.hypot(cx - x1, cy - y1)
            else:
                t = max(0.0, min(1.0, ((cx - x1) * vx + (cy - y1) * vy) / l2))
                qx, qy = x1 + t * vx, y1 + t * vy
                d = math.hypot(cx - qx, cy - qy)
            if d <= r:
                put_pixel(buf, px, py, *color)


def draw_polyline(buf, pts, width, color):
    for i in range(len(pts) - 1):
        draw_thick_segment(buf, pts[i], pts[i + 1], width, color)
    # round joins
    for p in pts[1:-1]:
        draw_thick_segment(buf, p, p, width, color)


def write_png(path, width, height, rgba):
    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    raw = bytearray()
    stride = width * 4
    for y in range(height):
        raw.append(0)
        raw.extend(rgba[y * stride:(y + 1) * stride])
    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def main(out_dir):
    os.makedirs(out_dir, exist_ok=True)
    buf = bytearray(W * H * 4)

    # 1. Background rounded square with diagonal blue gradient
    bg_x, bg_y, bg_w, bg_h, bg_r = 64, 64, 896, 896, 210

    def bg_color(cx, cy, sx, sy, sw, sh):
        t = ((cx - sx) / sw * 0.45 + (cy - sy) / sh * 0.55)
        t = max(0.0, min(1.0, t))
        # #4F7DFF -> #1B44C4
        r = int(79 + (27 - 79) * t)
        g = int(125 + (68 - 125) * t)
        b = int(255 + (196 - 255) * t)
        return (r, g, b, 255)

    draw_rounded_rect(buf, bg_x, bg_y, bg_w, bg_h, bg_r, bg_color)

    # subtle top sheen
    def sheen(cx, cy, sx, sy, sw, sh):
        t = max(0.0, min(1.0, 1.0 - (cy - sy) / (sh * 0.55)))
        return (255, 255, 255, int(20 * t * t))

    draw_rounded_rect(buf, bg_x + 10, bg_y + 10, bg_w - 20, bg_h - 20, bg_r - 10, sheen)

    white = (255, 255, 255, 255)
    shadow = (10, 24, 80, 48)
    line_shadow = (10, 24, 80, 38)
    connector = (255, 255, 255, 245)

    # Geometry (1024 base coordinates)
    node_a = (185, 205, 305, 140, 36)       # start / process
    diamond_c = (695, 470)                  # center
    diamond_hw, diamond_hh = 170, 125
    node_b = (185, 680, 305, 140, 36)       # result

    # shadows
    draw_rounded_rect(buf, node_a[0], node_a[1] + 16, node_a[2], node_a[3], node_a[4], shadow)
    draw_polygon(buf, [
        (diamond_c[0], diamond_c[1] - diamond_hh + 16),
        (diamond_c[0] + diamond_hw, diamond_c[1] + 16),
        (diamond_c[0], diamond_c[1] + diamond_hh + 16),
        (diamond_c[0] - diamond_hw, diamond_c[1] + 16),
    ], shadow)
    draw_rounded_rect(buf, node_b[0], node_b[1] + 16, node_b[2], node_b[3], node_b[4], shadow)

    # connectors (orthogonal flowchart style)
    line_w = 28
    draw_polyline(buf, [(337, 345), (337, 470), (492, 470)], line_w + 2, line_shadow)
    draw_polyline(buf, [(695, 595), (695, 750), (522, 750)], line_w + 2, line_shadow)
    draw_polyline(buf, [(337, 345), (337, 470), (492, 470)], line_w, connector)
    draw_polyline(buf, [(695, 595), (695, 750), (522, 750)], line_w, connector)

    # arrowheads
    draw_polygon(buf, [(505, 470), (462, 442), (462, 498)], (255, 255, 255, 250))
    draw_polygon(buf, [(500, 750), (543, 722), (543, 778)], (255, 255, 255, 250))

    # nodes
    node_fill = (255, 255, 255, 252)
    draw_rounded_rect(buf, *node_a, node_fill)
    draw_polygon(buf, [
        (diamond_c[0], diamond_c[1] - diamond_hh),
        (diamond_c[0] + diamond_hw, diamond_c[1]),
        (diamond_c[0], diamond_c[1] + diamond_hh),
        (diamond_c[0] - diamond_hw, diamond_c[1]),
    ], node_fill)
    draw_rounded_rect(buf, *node_b, node_fill)

    # small blue accent bars inside rounded nodes / diamond to hint "fields"
    accent = (54, 104, 216, 255)
    for (x, y) in [(240, 262), (240, 300)]:
        draw_rounded_rect(buf, x, y, 150 if y == 262 else 105, 14, 7, accent)
    for (x, y) in [(240, 737), (240, 775)]:
        draw_rounded_rect(buf, x, y, 150 if y == 737 else 105, 14, 7, accent)
    # small dot in diamond
    draw_polygon(buf, [
        (diamond_c[0], 470 - 26), (diamond_c[0] + 32, 470),
        (diamond_c[0], 470 + 26), (diamond_c[0] - 32, 470),
    ], accent)

    # downsample SS x SS
    out = bytearray(BASE * BASE * 4)
    inv = 1.0 / (SS * SS)
    for y in range(BASE):
        for x in range(BASE):
            r = g = b = a = 0.0
            for dy in range(SS):
                for dx in range(SS):
                    idx = ((y * SS + dy) * W + (x * SS + dx)) * 4
                    pa = buf[idx + 3] / 255.0
                    r += buf[idx] * pa
                    g += buf[idx + 1] * pa
                    b += buf[idx + 2] * pa
                    a += pa
            o = (y * BASE + x) * 4
            if a > 0:
                out[o] = int(round(r / a))
                out[o + 1] = int(round(g / a))
                out[o + 2] = int(round(b / a))
                out[o + 3] = int(round(a * inv * 255))
            else:
                out[o] = out[o + 1] = out[o + 2] = out[o + 3] = 0

    png_path = os.path.join(out_dir, "flowgraph-1024.png")
    write_png(png_path, BASE, BASE, out)
    print("wrote", png_path)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "resources/icons/app")
