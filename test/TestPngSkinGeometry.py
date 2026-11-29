"""Descriptor arithmetic checks; DirectWrite measurement and native hit testing require Windows UI QA."""
import math
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


def descriptor(name):
    source = (ROOT / "WeaselUI/PngSkin.cpp").read_text(encoding="utf-8-sig")
    body = source.split("weasel::" + name + "() {", 1)[1].split("return descriptor;", 1)[0]
    body = re.sub(r"//[^\n]*", "", body)
    asset_data = re.findall(r'L"([^"]+\.png)",\s*(\d+),\s*(\d+)', body)
    tail = body.split("}}},", 1)[1].split("};", 1)[0]
    values = [float(n.rstrip("f")) for n in re.findall(r"[\d.]+f?", tail)]
    keys = ("width", "anchor", "overlap", "edge", "floor", "inset", "padding",
            "outer", "center", "highlight_cap", "highlight_center", "passes", "extent",
            "trim_right", "trim_top", "maximum_scale_y")
    return dict(zip(keys, values)), [(n, int(w), int(h)) for n, w, h in asset_data]


class PngGeometryTests(unittest.TestCase):
    def test_tipsy_contract(self):
        d, assets = descriptor("TipsyDescriptor")
        self.assertEqual(list(d.values()), [280, 640, 1, 51, .14, 70, 4, 8, 64, 78, 1, 24, 16384])
        self.assertEqual([(w, h) for _, w, h in assets],
                         [(2172, 724), (340, 352), (1260, 352), (292, 352), (365, 155)])

    def test_sleepy_layout_envelope(self):
        d, a = descriptor("SleepyDescriptor")
        cases = 0
        # Representative single/wrapped rows, font heights, user minima and widths.
        # This models bounds after text measurement, not DirectWrite itself.
        for dpi in (1, 1.25, 1.5, 1.75, 2, 2.5, 3):
            for count in (1, 2, 5, 9, 10):
                for rows in (1, count):
                    for text_height in (16, 24, 40):
                        for preedit in (0, 28):
                            for minimum in (0, 120):
                                scale = d["floor"] * dpi
                                for _ in range(int(d["passes"])):
                                    mx = math.ceil(a[1][1] * scale + d["padding"] * dpi)
                                    my = math.ceil(d["inset"] * scale + d["padding"] * dpi)
                                    h = max(math.ceil(a[1][2] * d["floor"] * dpi),
                                            rows * text_height * dpi + preedit * dpi + 2 * my,
                                            minimum * dpi)
                                    next_scale = h / a[1][2]
                                    if (math.ceil(a[1][1] * next_scale + d["padding"] * dpi) <= mx
                                            and math.ceil(d["inset"] * next_scale + d["padding"] * dpi) <= my):
                                        break
                                    scale = max(scale, next_scale)
                                else:
                                    self.fail("Representative layout did not converge")
                                for requested in (0, 240 * dpi, 600 * dpi):
                                    w = max(requested, math.ceil((d["width"] + 2 * d["outer"]) * dpi),
                                            2 * mx + math.ceil(d["center"] * dpi))
                                    s = h / a[1][2]
                                    left = math.floor((a[1][1] - d["trim_right"]) * s + .5)
                                    right = math.floor(w - a[3][1] * s + .5)
                                    self.assertLess(left, right)
                                    self.assertGreaterEqual(mx, left)
                                    self.assertLessEqual(w - mx, right)
                                    cs = d["width"] * dpi / a[0][1]
                                    reserve = max(0, math.ceil(d["anchor"] * cs * d.get("maximum_scale_y", 1) - d["edge"] * s - d["overlap"] * dpi))
                                    top = reserve + d["edge"] * s - d["anchor"] * cs + d["overlap"] * dpi
                                    self.assertGreaterEqual(top, -1e-8)
                                    extent = max(reserve + h, top + a[0][2] * cs)
                                    self.assertLess(extent, d["extent"])
                                    self.assertAlmostEqual(top + d["anchor"] * cs,
                                                           reserve + d["edge"] * s + d["overlap"] * dpi)
                                    # Candidate rectangles receive one common translation;
                                    # their sizes, relative spacing and hit centers are preserved.
                                    y = my + preedit * dpi
                                    self.assertGreaterEqual(y, d["inset"] * s)
                                    self.assertLessEqual(y + rows * text_height * dpi, h - my)
                                    for i in range(count):
                                        x = mx + (w - 2 * mx) * i / count
                                        width = (w - 2 * mx) / count
                                        before = (x, y, x + width, y + text_height * dpi)
                                        after = (x, y + reserve, x + width, y + text_height * dpi + reserve)
                                        self.assertAlmostEqual(after[2] - after[0], before[2] - before[0])
                                        self.assertAlmostEqual(after[3] - after[1], before[3] - before[1])
                                        self.assertGreaterEqual(after[1], reserve)
                                    cases += 1
        print("Validated", cases, "descriptor layout scenarios")

    def test_animation_envelope(self):
        d, assets = descriptor("SleepyDescriptor")
        for dpi in (1, 1.25, 1.5, 2, 3):
            for panel_height in (41, 50, 80, 180):
                scale = panel_height * dpi / 164
                cs = d["width"] * dpi / 720
                reserve = max(0, math.ceil(d["anchor"] * cs * d.get("maximum_scale_y", 1) - d["edge"] * scale - d["overlap"] * dpi))
                anchor = reserve + d["edge"] * scale + d["overlap"] * dpi
                for breathing in (1, 1.0175, 1.035):
                    # Breathing affects only idle (visible y=21..211).
                    top = anchor + (21 - d["anchor"]) * cs * breathing
                    bottom = anchor + (211 - d["anchor"]) * cs * breathing
                    self.assertGreaterEqual(top, 0)
                    self.assertLessEqual(bottom, reserve + panel_height * dpi)
                # Registered stretch y=20..214, including initial breath easing.
                for breathing in (1, 1.035):
                    self.assertGreaterEqual(anchor + (20 - d["anchor"]) * cs * breathing, 0)
                    self.assertLessEqual(anchor + (214 - d["anchor"]) * cs * breathing,
                                         reserve + panel_height * dpi)

    def test_enlarged_breathing_and_hover_geometry(self):
        d, assets = descriptor("SleepyDescriptor")
        self.assertEqual(d["width"], 250)
        self.assertEqual(d["maximum_scale_y"], 1.035)
        amplitude = float(re.search(r"breathingAmplitude = ([0-9.]+)f",
            (ROOT / "WeaselUI/SleepyCatAnimation.h").read_text()).group(1))
        self.assertAlmostEqual(1 + amplitude, d["maximum_scale_y"])
        # Frame height/spacing parameters stay as approved; only character width/envelope changed.
        self.assertEqual([d[k] for k in ("anchor", "overlap", "edge", "floor", "inset", "padding", "outer")],
                         [211, 5, 5, .25, 32, 3, 6])
        for dpi in (1, 1.25, 1.5, 2, 3):
            for panel_height in (41, 50, 80, 180):
                s = panel_height * dpi / 164
                cs = 250 * dpi / 720
                reserve = max(0, math.ceil(211 * cs * 1.035 - 5 * s - 5 * dpi))
                panel_top = reserve
                anchor = panel_top + 5 * s + 5 * dpi
                fixed_window_bottom = max(panel_top + panel_height * dpi,
                    math.ceil(anchor + (240 - 211) * cs * 1.035))
                for phase in range(121):
                    breath = 1 + amplitude * math.sin(math.pi * phase / 120) ** 2
                    left = 6 * dpi
                    top = anchor - 211 * cs * breath
                    width = 720 * cs
                    height = 240 * cs * breath
                    self.assertGreaterEqual(top, -1e-8)  # Full canvas fits, including transparent padding.
                    self.assertLessEqual(top + height, fixed_window_bottom + 1e-8)
                    self.assertAlmostEqual(width / (height / breath), 3)  # Original rest aspect ratio.
                    self.assertAlmostEqual(top + 211 * cs * breath, anchor)
                    # Renderer and hover use the identical inverse character rectangle.
                    for source_x, source_y in ((150, 145), (235, 194), (625, 199)):
                        screen_x = left + source_x * cs
                        screen_y = top + source_y * cs * breath
                        self.assertAlmostEqual((screen_x - left) * 720 / width, source_x)
                        self.assertAlmostEqual((screen_y - top) * 240 / height, source_y)
                    # Reserve/window/panel position are calculated once, never from current breath.
                    self.assertEqual(panel_top, reserve)

    def test_highlight_and_memory(self):
        d, assets = descriptor("SleepyDescriptor")
        static = sum(w * h * 4 for _, w, h in assets)
        self.assertEqual(static, 1647056)
        self.assertLess(static + 16347780, 32 * 1024 * 1024)
        animation_cpu = static + 16347780 + 4 * 720 * 240 * 4
        self.assertEqual(animation_cpu, 20759636)
        self.assertLess(animation_cpu, 32 * 1024 * 1024)
        self.assertEqual(3 * 720 * 240 * 4, 2073600)
        for width in (1, 8, 20, 100, 600):
            for height in (8, 24, 60):
                s = min(height / assets[4][2],
                        width / (2 * d["highlight_cap"] + d["highlight_center"]))
                self.assertLessEqual(2 * d["highlight_cap"] * s, width)
                self.assertLessEqual(assets[4][2] * s, height)


if __name__ == "__main__":
    unittest.main()