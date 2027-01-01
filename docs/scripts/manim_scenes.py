"""Manim CE 0.22.1 engineering animations for Chill Vandu Rev 2.0.

Scenes:
  1. USBSignalFlow        -- USB-A -> USBLC6 ESD -> 27 ohm -> RP2040 signal integrity
  2. ArchitectureAndModes -- Hardware power/storage stack & unified 3-mode state machine

Render with:
  manim -qh --format mp4 docs/scripts/manim_scenes.py USBSignalFlow ArchitectureAndModes
"""
from manim import *
import numpy as np
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SIM_DIR = ROOT / "docs" / "sim"

BG      = "#0B1117"
PANEL   = "#111A24"
BORDER  = "#2A3B4C"
CYAN    = "#38BDF8"
EMERALD = "#34D399"
AMBER   = "#FBBF24"
ROSE    = "#FB7185"
VIOLET  = "#A78BFA"
TEXT_C  = "#E6EDF3"
MUTED   = "#8B9EB0"

config.background_color = BG
config.pixel_width = 1920
config.pixel_height = 1080
config.frame_rate = 30

def load_usb_sim():
    lines = [ln.strip() for ln in (SIM_DIR / "usb_termination.dat").read_text().splitlines() if ln.strip()]
    arr = np.array([[float(x) for x in ln.split()] for ln in lines[1:]])
    return arr[:, 0] * 1e9, arr[:, 1], arr[:, 2]  # t_ns, v0, v27

def make_block(title, subtitle, color, width=2.45, height=1.25):
    box = RoundedRectangle(
        width=width, height=height, corner_radius=0.14,
        fill_color=PANEL, fill_opacity=0.96, stroke_color=color, stroke_width=2.6
    )
    t = Text(title, font_size=22, color=color, weight=BOLD)
    s = Text(subtitle, font_size=14.5, color=MUTED, line_spacing=1.1)
    grp = VGroup(t, s).arrange(DOWN, buff=0.10)
    grp.move_to(box.get_center())
    if grp.width > width - 0.25:
        grp.scale_to_fit_width(width - 0.25)
    return VGroup(box, grp)


class USBSignalFlow(Scene):
    def construct(self):
        # ── Title Card ───────────────────────────────────────────────────────
        badge = Text("NAVELECT ELECTRONICS  •  REV 2.0", font_size=18, color=CYAN, weight=BOLD)
        title = Text("USB Full-Speed Signal Integrity Path", font_size=46, color=TEXT_C, weight=BOLD)
        sub = Text("Matched Differential Pair  •  USBLC6-2SC6 ESD  •  27 Ω Series Termination", font_size=22, color=MUTED)
        line = Line(LEFT * 3.8, RIGHT * 3.8, color=EMERALD, stroke_width=3)
        intro = VGroup(badge, title, line, sub).arrange(DOWN, buff=0.28)
        self.play(FadeIn(intro, shift=UP * 0.2), run_time=1.0)
        self.wait(1.0)
        self.play(FadeOut(intro, shift=UP * 0.2), run_time=0.6)

        # ── Header ───────────────────────────────────────────────────────────
        hdr = Text("Chill Vandu Rev 2.0  —  USB D+/D− Signal Chain", font_size=26, color=TEXT_C, weight=BOLD).to_edge(UP, buff=0.35)
        self.play(FadeIn(hdr, shift=DOWN * 0.1), run_time=0.4)

        # ── Signal Chain Blocks ──────────────────────────────────────────────
        b_usb = make_block("USB2 (AM90)", "USB-A Male\n5 V VBUS • D+ / D−\nC404965", AMBER, width=2.25, height=1.35)
        b_esd = make_block("D1 (USBLC6)", "ESD Array\nC_esd ≈ 3.5 pF\nC7519", ROSE, width=2.25, height=1.35)
        b_res = make_block("R11 / R12", "27 Ω Series\n±1% 0603\nZ_drv+R ≈ 39 Ω", EMERALD, width=2.25, height=1.35)
        b_mcu = make_block("U3 (RP2040)", "Pins 47 (D+) / 46 (D−)\nUSB 1.1 FS (12 Mbps)\nC2040", CYAN, width=2.55, height=1.35)

        chain = VGroup(b_usb, b_esd, b_res, b_mcu).arrange(RIGHT, buff=0.95).shift(UP * 1.50)

        # Ground reference island under USB differential pair
        gnd_island = DashedVMobject(
            RoundedRectangle(width=12.6, height=2.25, corner_radius=0.2, stroke_color=EMERALD, stroke_width=1.6),
            num_dashes=48, dashed_ratio=0.55
        ).move_to(chain.get_center() + UP * 0.04)
        gnd_lbl = Text("F.Cu Local GND Reference Island  (13.0 × 6.2 mm under USB Diff Pair)", font_size=13, color=EMERALD)
        gnd_lbl.next_to(gnd_island, DOWN, buff=0.08)

        # Differential trace lines between blocks
        dp_segs, dn_segs = VGroup(), VGroup()
        seg_specs = [
            (b_usb, b_esd, "Δ=0.0002\n2.89/2.89"),
            (b_esd, b_res, "Δ=0.0105\n1.97/1.96"),
            (b_res, b_mcu, "Δ=0.0371\n4.40/4.44"),
        ]
        delta_labels = VGroup()
        for left_b, right_b, lbl_txt in seg_specs:
            p1 = left_b.get_right() + UP * 0.16
            p2 = right_b.get_left() + UP * 0.16
            n1 = left_b.get_right() + DOWN * 0.16
            n2 = right_b.get_left() + DOWN * 0.16
            dp_segs.add(Line(p1, p2, color=CYAN, stroke_width=3.2))
            dn_segs.add(Line(n1, n2, color=VIOLET, stroke_width=3.2))
            mid = (p1 + p2) * 0.5 + UP * 0.42
            dl = Text(lbl_txt, font_size=10.5, color=EMERALD, line_spacing=1.08).move_to(mid)
            delta_labels.add(dl)

        dp_tag = Text("D+", font_size=13, color=CYAN, weight=BOLD).next_to(dp_segs[0], LEFT, buff=0.04).shift(UP * 0.22 + RIGHT * 0.35)
        dn_tag = Text("D−", font_size=13, color=VIOLET, weight=BOLD).next_to(dn_segs[0], LEFT, buff=0.04).shift(DOWN * 0.22 + RIGHT * 0.35)

        self.play(LaggedStart(*[FadeIn(b, shift=UP * 0.15) for b in chain], lag_ratio=0.18), run_time=1.3)
        self.play(Create(dp_segs), Create(dn_segs), FadeIn(delta_labels), FadeIn(dp_tag), FadeIn(dn_tag), run_time=1.0)
        self.play(Create(gnd_island), FadeIn(gnd_lbl), run_time=0.8)

        # Animated differential packet dots travelling left -> right
        dp_path = VMobject().set_points_as_corners([
            b_usb.get_right() + UP * 0.16,
            b_mcu.get_left() + UP * 0.16,
        ])
        dn_path = VMobject().set_points_as_corners([
            b_usb.get_right() + DOWN * 0.16,
            b_mcu.get_left() + DOWN * 0.16,
        ])
        for _ in range(2):
            d_pos = Dot(color=CYAN, radius=0.09).move_to(dp_path.get_start())
            d_neg = Dot(color=VIOLET, radius=0.09).move_to(dn_path.get_start())
            glow_p = Dot(color=CYAN, radius=0.18, fill_opacity=0.25).move_to(dp_path.get_start())
            glow_n = Dot(color=VIOLET, radius=0.18, fill_opacity=0.25).move_to(dn_path.get_start())
            self.play(
                MoveAlongPath(d_pos, dp_path),
                MoveAlongPath(glow_p, dp_path),
                MoveAlongPath(d_neg, dn_path),
                MoveAlongPath(glow_n, dn_path),
                run_time=1.1, rate_func=linear
            )
            self.remove(d_pos, d_neg, glow_p, glow_n)

        # ── Real Ngspice-47 Step Response Plot Panel ─────────────────────────
        t_ns, v0, v27 = load_usb_sim()
        mask = t_ns <= 36
        t_s, v0_s, v27_s = t_ns[mask], v0[mask], v27[mask]

        axes = Axes(
            x_range=[0, 36, 6], y_range=[-0.4, 5.6, 1.0],
            x_length=6.8, y_length=2.35,
            axis_config={"color": BORDER, "include_numbers": False, "include_ticks": True},
            tips=False
        ).shift(DOWN * 2.15 + LEFT * 2.55)
        x_ticks = VGroup(*[Text(str(v), font_size=12, color=MUTED).next_to(axes.c2p(v, 0), DOWN, buff=0.18) for v in [0, 6, 12, 18, 24, 30, 36]])
        y_ticks = VGroup(*[Text(str(v), font_size=12, color=MUTED).next_to(axes.c2p(0, v), LEFT, buff=0.14) for v in [0, 1, 2, 3, 4, 5]])
        ax_lbl_x = Text("Time (ns)", font_size=14, color=MUTED).next_to(x_ticks, DOWN, buff=0.10)
        ax_lbl_y = Text("V(rx) [V]", font_size=14, color=MUTED).rotate(PI/2).next_to(y_ticks, LEFT, buff=0.12)
        ax_title = Text("Ngspice-47 Transient: 0 Ω vs 27 Ω Series Termination", font_size=17, color=TEXT_C, weight=BOLD).next_to(axes, UP, buff=0.16)

        ref_line = DashedLine(axes.c2p(0, 3.3), axes.c2p(36, 3.3), color=MUTED, stroke_width=1.3)
        curve_0  = axes.plot_line_graph(t_s[::4], v0_s[::4], add_vertex_dots=False, line_color=ROSE, stroke_width=2.8)
        curve_27 = axes.plot_line_graph(t_s[::4], v27_s[::4], add_vertex_dots=False, line_color=EMERALD, stroke_width=3.2)

        # Metrics summary card (right of plot)
        pk0 = float(v0_s.max())
        pk27 = float(v27_s.max())
        os0 = (pk0 - 3.3) / 3.3 * 100
        os27 = (pk27 - 3.3) / 3.3 * 100
        total_dp = 2.8946 + 1.9722 + 4.4025
        total_dn = 2.8944 + 1.9617 + 4.4396
        tot_delta = abs(total_dp - total_dn)
        skew_ps = tot_delta * 6.7

        card = RoundedRectangle(width=4.9, height=2.65, corner_radius=0.14,
                                fill_color=PANEL, fill_opacity=0.95, stroke_color=BORDER, stroke_width=2.0)
        card.move_to(RIGHT * 3.7 + DOWN * 1.95)
        card_items = VGroup(
            Text("Measured + Simulated Summary", font_size=17, color=CYAN, weight=BOLD),
            Text(f"Total D+ / D− : {total_dp:.3f} / {total_dn:.3f} mm", font_size=15, color=TEXT_C),
            Text(f"Total Skew Δ : {tot_delta:.4f} mm  ({skew_ps:.2f} ps)", font_size=15, color=EMERALD, weight=BOLD),
            Text(f"0 Ω Peak (ring) : {pk0:.2f} V  (+{os0:.1f}%)", font_size=15, color=ROSE),
            Text(f"27 Ω Peak (fitted) : {pk27:.2f} V  (+{os27:.1f}%)", font_size=15, color=EMERALD),
            Text("Γs = (Zs − Z0) / (Zs + Z0) = (39 − 45) / (39 + 45) ≈ −0.071", font_size=14, color=AMBER, weight=BOLD),
        ).arrange(DOWN, buff=0.14, aligned_edge=LEFT).move_to(card.get_center())
        if card_items.width > 4.45:
            card_items.scale_to_fit_width(4.45)

        self.play(Create(axes), FadeIn(x_ticks), FadeIn(y_ticks), FadeIn(ax_lbl_x), FadeIn(ax_lbl_y), FadeIn(ax_title), Create(ref_line), run_time=0.8)
        self.play(Create(curve_0), run_time=1.3)
        self.play(Create(curve_27), run_time=1.3)
        self.play(FadeIn(card), LaggedStart(*[FadeIn(it, shift=RIGHT * 0.1) for it in card_items], lag_ratio=0.15), run_time=1.4)
        self.wait(2.2)
        self.play(*[FadeOut(m) for m in self.mobjects], run_time=0.6)


class ArchitectureAndModes(Scene):
    def construct(self):
        # ── Title Card ───────────────────────────────────────────────────────
        badge = Text("CHILL VANDU REV 2.0  •  SYSTEM ARCHITECTURE", font_size=18, color=EMERALD, weight=BOLD)
        title = Text("Power Tree, Storage & Unified 3-Mode Firmware", font_size=42, color=TEXT_C, weight=BOLD)
        sub = Text("RP2040 @ 133 MHz  •  16 MB QSPI  •  microSD  •  Pico SDK + TinyUSB + FatFs", font_size=21, color=MUTED)
        line = Line(LEFT * 4.2, RIGHT * 4.2, color=CYAN, stroke_width=3)
        intro = VGroup(badge, title, line, sub).arrange(DOWN, buff=0.28)
        self.play(FadeIn(intro, shift=UP * 0.2), run_time=0.9)
        self.wait(0.9)
        self.play(FadeOut(intro, shift=UP * 0.2), run_time=0.5)

        hdr = Text("Chill Vandu Rev 2.0  —  Hardware & Unified Firmware Flow", font_size=25, color=TEXT_C, weight=BOLD).to_edge(UP, buff=0.32)
        self.play(FadeIn(hdr), run_time=0.35)

        # ── Left Column: Power Tree ──────────────────────────────────────────
        b_vbus = make_block("5 V VBUS", "USB-A AM90\nC4 1 µF • C14 10 µF", AMBER, width=2.55, height=1.08)
        b_ldo  = make_block("LW5433A23E", "3.3 V / 500 mA LDO\nUp from 200 mA Rev 1", EMERALD, width=2.55, height=1.08)
        b_pdn  = make_block("3.3 V Decoupling", "C2 10 µF • C5/C7 1 µF\n10× 100 nF MLCCs", CYAN, width=2.55, height=1.08)
        pwr_col = VGroup(b_vbus, b_ldo, b_pdn).arrange(DOWN, buff=0.58).move_to(LEFT * 4.75 + DOWN * 0.55)
        pwr_arr = VGroup(
            Arrow(b_vbus.get_bottom(), b_ldo.get_top(), buff=0.06, color=AMBER, stroke_width=3),
            Arrow(b_ldo.get_bottom(), b_pdn.get_top(), buff=0.06, color=EMERALD, stroke_width=3),
        )

        # ── Center: RP2040 MCU ───────────────────────────────────────────────
        mcu_box = RoundedRectangle(width=3.3, height=3.1, corner_radius=0.18,
                                   fill_color=PANEL, fill_opacity=0.98, stroke_color=CYAN, stroke_width=3.2)
        mcu_txt = VGroup(
            Text("RP2040 (U3)", font_size=26, color=CYAN, weight=BOLD),
            Text("Dual Cortex-M0+ @ 133 MHz", font_size=14, color=TEXT_C),
            Text("264 KB SRAM  •  1.1 V Core", font_size=13.5, color=MUTED),
            Line(LEFT * 1.2, RIGHT * 1.2, color=BORDER, stroke_width=1.5),
            Text("BOOT: Safe Idle (Always)", font_size=13.5, color=EMERALD, weight=BOLD),
            Text("TinyUSB Composite:", font_size=13, color=MUTED),
            Text("HID + CDC  (+ MSC gated)", font_size=13, color=AMBER),
            Text("12 MHz X1  •  SWD Pads", font_size=12.5, color=MUTED),
        ).arrange(DOWN, buff=0.13).move_to(mcu_box.get_center())
        mcu = VGroup(mcu_box, mcu_txt).move_to(LEFT * 0.35 + DOWN * 0.05)

        # Bottom storage row under MCU
        b_flash = make_block("W25Q128 (U1)", "16 MB QSPI NOR\n107 KiB FW • 4 MiB cfg", VIOLET, width=2.7, height=1.04)
        b_sd    = make_block("microSD (Card1)", "PIO SPI / 4-bit wired\nGPIO9–15 • /chill_vandu/", CYAN, width=2.7, height=1.04)
        sto_row = VGroup(b_flash, b_sd).arrange(RIGHT, buff=0.55).move_to(LEFT * 0.35 + DOWN * 2.75)

        # Connections Power -> MCU -> Storage
        a_pdn_mcu = Arrow(b_pdn.get_right(), mcu.get_left() + DOWN * 0.85, buff=0.08, color=CYAN, stroke_width=3)
        a_mcu_fl  = DoubleArrow(mcu.get_bottom() + LEFT * 0.9, b_flash.get_top(), buff=0.06, color=VIOLET, stroke_width=2.6, tip_length=0.16)
        a_mcu_sd  = DoubleArrow(mcu.get_bottom() + RIGHT * 0.9, b_sd.get_top(), buff=0.06, color=CYAN, stroke_width=2.6, tip_length=0.16)

        self.play(LaggedStart(*[FadeIn(b, shift=RIGHT * 0.15) for b in pwr_col], lag_ratio=0.15), Create(pwr_arr), run_time=1.0)
        self.play(FadeIn(mcu, scale=0.92), Create(a_pdn_mcu), run_time=0.8)
        self.play(FadeIn(b_flash, shift=UP * 0.12), FadeIn(b_sd, shift=UP * 0.12), Create(a_mcu_fl), Create(a_mcu_sd), run_time=0.9)

        # ── Right Column: 3 Modes State Machine ──────────────────────────────
        b_m1 = make_block("MODE 1  •  SW2", "GPIO20  →  Red LED\nHID Text Demo (Safe)", ROSE, width=3.15, height=0.98)
        b_m2 = make_block("MODE 2  •  SW4", "GPIO19  →  Blue LED\nURL / Authorized Backup", CYAN, width=3.15, height=0.98)
        b_m3 = make_block("MODE 3  •  SW3", "GPIO18  →  Green LED\nMSC Editor (HID Silent)", EMERALD, width=3.15, height=0.98)
        b_i2c = make_block("I²C Header (J1)", "GPIO16/17 • 4.7 kΩ PU\nOptional SSD1306 OLED", AMBER, width=3.15, height=0.92)
        mode_col = VGroup(b_m1, b_m2, b_m3, b_i2c).arrange(DOWN, buff=0.28).move_to(RIGHT * 4.55 + DOWN * 0.62)

        a_m1 = Arrow(mcu.get_right() + UP * 0.95, b_m1.get_left(), buff=0.08, color=ROSE, stroke_width=2.6)
        a_m2 = Arrow(mcu.get_right() + UP * 0.15, b_m2.get_left(), buff=0.08, color=CYAN, stroke_width=2.6)
        a_m3 = Arrow(mcu.get_right() + DOWN * 0.55, b_m3.get_left(), buff=0.08, color=EMERALD, stroke_width=2.6)
        a_i2 = Arrow(mcu.get_right() + DOWN * 1.15, b_i2c.get_left(), buff=0.08, color=AMBER, stroke_width=2.4)

        self.play(LaggedStart(FadeIn(b_m1), FadeIn(b_m2), FadeIn(b_m3), FadeIn(b_i2c), lag_ratio=0.14),
                  Create(a_m1), Create(a_m2), Create(a_m3), Create(a_i2), run_time=1.2)

        # Highlight state-machine activation sequence
        arm_banner = RoundedRectangle(width=12.6, height=0.62, corner_radius=0.12,
                                      fill_color="#0F1D2C", fill_opacity=0.96, stroke_color=EMERALD, stroke_width=1.8)
        arm_txt = Text("Cold Boot → Safe Idle  |  Short Press: Select  |  Long Press (1.5 s): Arm & Execute  |  Any Press: Cancel",
                       font_size=14.5, color=TEXT_C, weight=BOLD).move_to(arm_banner)
        if arm_txt.width > 12.1:
            arm_txt.scale_to_fit_width(12.1)
        banner = VGroup(arm_banner, arm_txt).move_to(UP * 2.68)
        self.play(FadeIn(banner, shift=DOWN * 0.12), run_time=0.6)

        for target_box, col, desc in [
            (b_m1[0], ROSE,    "Mode 1 Armed: HID Types mode1.txt (Non-Destructive)"),
            (b_m2[0], CYAN,    "Mode 2 Armed: Browser URL / Authorized Allowlist Backup"),
            (b_m3[0], EMERALD, "Mode 3 Editor: MSC Mounted • HID Silent • Live Config Edit"),
        ]:
            pulse = target_box.copy().set_stroke(col, width=7, opacity=0.9).scale(1.04)
            new_t = Text(desc, font_size=16, color=col, weight=BOLD).move_to(arm_banner)
            self.play(FadeIn(pulse), Transform(arm_txt, new_t), run_time=0.55)
            self.wait(0.85)
            self.play(FadeOut(pulse), run_time=0.35)

        self.wait(1.0)
        self.play(*[FadeOut(m) for m in self.mobjects], run_time=0.6)
