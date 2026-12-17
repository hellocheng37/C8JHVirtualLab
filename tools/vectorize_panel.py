"""Regenerate Front_Panel.svg from the original board photograph.

The generator uses Pillow, NumPy and VTracer 1.0.0. The desktop build uses
the generated SVG directly.
"""
from io import BytesIO
from pathlib import Path
import xml.etree.ElementTree as xml

import numpy as np
from PIL import Image
import vtracer


PROJECT = Path(__file__).resolve().parents[1]
ASSETS = PROJECT / "assets" / "board"
SVG_NS = "http://www.w3.org/2000/svg"
WIDTH, HEIGHT = 1500, 1070
PCB = (12, 6, 1481, 1059)
TRACE_SCALE = 2


def registered_image():
    with Image.open(ASSETS / "Front_Panel.jpg") as original:
        rotated = original.transpose(Image.Transpose.ROTATE_90)

    # Match the four outer silkscreen corners in the rotated photograph.
    photo_corners = [(105, 76), (1267, 107), (1330, 950), (36, 962)]
    panel_corners = [(34, 47), (1466, 47), (1466, 1023), (34, 1023)]
    matrix, values = [], []
    for (x, y), (u, v) in zip(panel_corners, photo_corners, strict=True):
        x *= TRACE_SCALE
        y *= TRACE_SCALE
        u *= rotated.width / 1340
        v *= rotated.height / 1005
        matrix.extend(([x, y, 1, 0, 0, 0, -u*x, -u*y], [0, 0, 0, x, y, 1, -v*x, -v*y]))
        values.extend((u, v))

    mapping = np.linalg.solve(matrix, values)
    registered = rotated.transform(
        (WIDTH * TRACE_SCALE, HEIGHT * TRACE_SCALE),
        Image.Transform.PERSPECTIVE,
        mapping,
        Image.Resampling.BICUBIC,
    )
    return registered.crop(tuple(coordinate * TRACE_SCALE for coordinate in PCB))


def svg_tag(name):
    return f"{{{SVG_NS}}}{name}"


def write_panel(trace, destination):
    xml.register_namespace("", SVG_NS)
    document = xml.Element(svg_tag("svg"), {
        "width": str(WIDTH), "height": str(HEIGHT), "viewBox": f"0 0 {WIDTH} {HEIGHT}",
        "role": "img", "aria-labelledby": "title description",
    })
    xml.SubElement(document, svg_tag("title"), {"id": "title"}).text = "DVCC-C8JH 实物面板"
    xml.SubElement(document, svg_tag("desc"), {"id": "description"}).text = (
        "按启东 DVCC-C8JH 实验箱实物照片校准描摹的完整矢量图。"
    )
    definitions = xml.SubElement(document, svg_tag("defs"))
    aluminum = xml.SubElement(definitions, svg_tag("linearGradient"), {
        "id": "aluminum", "x1": "0", "y1": "0", "x2": "0", "y2": "1",
    })
    for offset, color in [(0, "#e6e0cd"), (.02, "#aaa38d"), (.5, "#cbc4a9"),
                          (.98, "#a0977d"), (1, "#ded6bb")]:
        xml.SubElement(aluminum, svg_tag("stop"), {"offset": str(offset), "stop-color": color})

    enclosure = xml.SubElement(document, svg_tag("g"), {"id": "enclosure"})
    xml.SubElement(enclosure, svg_tag("rect"), {
        "x": "1", "y": "1", "width": "1498", "height": "1068", "rx": "7",
        "stroke": "#252520", "stroke-width": "2", "fill": "url(#aluminum)",
    })
    xml.SubElement(enclosure, svg_tag("rect"), {
        "x": "10.5", "y": "4.5", "width": "1472", "height": "1056",
        "stroke": "#655d48", "stroke-width": "2", "fill": "#15356a",
    })

    pcb = xml.SubElement(document, svg_tag("g"), {
        "id": "pcb", "transform": f"translate({PCB[0]} {PCB[1]}) scale({1 / TRACE_SCALE})",
    })
    traced = xml.fromstring(trace)
    paths = list(traced.iter(svg_tag("path")))
    if not paths or any(node.tag == svg_tag("image") for node in traced.iter()):
        raise ValueError("Expected a trace composed of SVG paths")
    # Keep sibling lists short for SVG renderers that walk them during styling.
    paths_per_group = 256
    for start in range(0, len(paths), paths_per_group):
        layer = xml.SubElement(pcb, svg_tag("g"))
        layer.extend(paths[start:start + paths_per_group])
    xml.indent(document, space="  ")
    xml.ElementTree(document).write(destination, encoding="utf-8", xml_declaration=True)
    print(f"{destination} ({len(paths):,} paths)")


def main():
    encoded = BytesIO()
    registered_image().save(encoded, format="PNG")
    settings = vtracer.Config(
        filter_speckle=3, color_precision=7, layer_difference=18,
        corner_threshold=65, length_threshold=3.25, path_precision=2, optimize=1,
    )
    trace = settings.convert_bytes(encoded.getvalue(), format="png")
    write_panel(trace, ASSETS / "Front_Panel.svg")


if __name__ == "__main__":
    main()
