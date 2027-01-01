"""Generate the annotated pinout & architecture callout card + WeasyPrint PDF engineering report
for Chill Vandu Rev 2.0 (Navelect Electronics).
"""
import json, html
from pathlib import Path
import weasyprint
import matplotlib as mpl
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch

ROOT = Path(__file__).resolve().parents[2]
DATA = json.loads((ROOT / "docs" / "scripts" / "board_data.json").read_text())
PLOTS = ROOT / "docs" / "assets" / "plots"
RENDERS = ROOT / "docs" / "assets" / "renders"
IMAGES = ROOT / "docs" / "images"
PDF_OUT = ROOT / "docs" / "Chill_Vandu_Rev2_Engineering_Report.pdf"

def make_pinout_card():
    """High-res visual pinout & quick-reference card combining real board renders."""
    out_path = RENDERS / "pinout_quickref_card.png"
    bg, panel, border = "#0B1117", "#111A24", "#2A3B4C"
    txt, muted = "#E6EDF3", "#8B9EB0"
    cyan, emerald, amber, rose, violet = "#38BDF8", "#34D399", "#FBBF24", "#FB7185", "#A78BFA"

    fig = plt.figure(figsize=(14.4, 8.2), facecolor=bg)
    ax_bg = fig.add_axes([0, 0, 1, 1], facecolor=bg)
    ax_bg.set_xlim(0, 1)
    ax_bg.set_ylim(0, 1)
    ax_bg.set_autoscale_on(False)
    ax_bg.axis("off")

    # Header bar
    ax_bg.text(0.03, 0.945, "CHILL VANDU REV 2.0  —  HARDWARE PINOUT & QUICK REFERENCE",
               fontsize=19, fontweight="bold", color=txt, va="center", transform=ax_bg.transAxes)
    ax_bg.text(0.03, 0.903, "Navelect Electronics  •  RP2040 LQFN-56  •  40.73 × 47.89 mm  •  2-Layer 1.6 mm FR-4  •  Unified 3-Mode Firmware",
               fontsize=10.4, color=cyan, va="center", transform=ax_bg.transAxes)
    ax_bg.plot([0.03, 0.97], [0.876, 0.876], color=emerald, lw=2.0, transform=ax_bg.transAxes)

    # Embed Front & Back real 3D renders
    front_path = RENDERS / "hero_front_studio.png"
    back_path = RENDERS / "hero_back_studio.png"
    front_img = plt.imread(str(front_path if front_path.exists() else IMAGES / "ddd.png"))
    back_img = plt.imread(str(back_path if back_path.exists() else IMAGES / "chill_vandu.png"))

    ax_f = fig.add_axes([0.03, 0.37, 0.455, 0.47])
    ax_f.imshow(front_img)
    ax_f.axis("off")
    ax_f.set_title("TOP / FRONT  (USB-A, ESD, LDO, BOOT, RUN, SWD, I²C)", fontsize=10.0, fontweight="bold", color=amber, pad=6)

    ax_b = fig.add_axes([0.515, 0.37, 0.455, 0.47])
    ax_b.imshow(back_img)
    ax_b.axis("off")
    ax_b.set_title("BOTTOM / BACK  (RP2040, W25Q128, microSD, Mode 1–3, LEDs)", fontsize=10.0, fontweight="bold", color=emerald, pad=6)

    # Bottom structured reference cards (4 columns)
    cards = [
        ("MODE BUTTONS (Active-LOW)", rose, [
            ("SW2  •  Mode 1", "GPIO20  (Red LED)"),
            ("SW4  •  Mode 2", "GPIO19  (Blue LED)"),
            ("SW3  •  Mode 3", "GPIO18  (Green / Editor)"),
            ("SW1  •  RUN", "Pin 26  (Reset)"),
            ("BOOTSEL1", "QSPI_SS via 1 kΩ R1"),
        ]),
        ("STATUS LEDs (Active-LOW)", cyan, [
            ("LEDRED1 (0603)", "GPIO26  •  R3 = 330 Ω"),
            ("LEDBLUE1 (0603)", "GPIO25  •  R4 = 100 Ω"),
            ("LEDGREEN1 (0805!)", "GPIO24  •  R5 = 100 Ω"),
            ("Cold Boot", "Safe Idle (no auto-fire)"),
            ("Arm Action", "Short press + 1.5 s hold"),
        ]),
        ("STORAGE & USB", emerald, [
            ("QSPI Flash (U1)", "GPIO0–5  (16 MiB W25Q128)"),
            ("SD_CD / SCK", "GPIO9 (CD) / GPIO10 (SCK)"),
            ("SD_CMD / D0", "GPIO11 (MOSI) / GPIO12 (MISO)"),
            ("SD_D1 / D2 / D3", "GPIO13 / 14 / 15 (CS)"),
            ("USB D+ / D−", "Pins 47 / 46 (R11/R12 27 Ω)"),
        ]),
        ("I²C HEADER J1 & SWD PADS", amber, [
            ("J1 Pin 1 / 2", "GND  /  3V3 (500 mA LDO)"),
            ("J1 Pin 3 (SDA)", "GPIO16  (R17 = 4.7 kΩ PU)"),
            ("J1 Pin 4 (SCL)", "GPIO17  (R16 = 4.7 kΩ PU)"),
            ("TPSWD1 (Left!*)", "Pin 25 (SWDIO — *typo!)"),
            ("TPSWCLK1 / GND", "Pin 24 (SWCLK) / GND"),
        ]),
    ]
    x_positions = [0.028, 0.268, 0.508, 0.748]
    cw = 0.224
    for x0, (title, col, rows) in zip(x_positions, cards):
        rect = FancyBboxPatch((x0, 0.065), cw, 0.265, boxstyle="round,pad=0.004,rounding_size=0.012",
                              facecolor=panel, edgecolor=col, lw=1.6, transform=ax_bg.transAxes)
        ax_bg.add_patch(rect)
        ax_bg.text(x0 + 0.012, 0.305, title, fontsize=9.1, fontweight="bold", color=col, va="center", transform=ax_bg.transAxes)
        ax_bg.plot([x0 + 0.01, x0 + cw - 0.01], [0.283, 0.283], color=border, lw=1.0, transform=ax_bg.transAxes)
        for i, (k, v) in enumerate(rows):
            yy = 0.252 - i * 0.040
            ax_bg.text(x0 + 0.012, yy, k, fontsize=7.9, fontweight="bold", color=txt, va="center", fontfamily="DejaVu Sans Mono", transform=ax_bg.transAxes)
            ax_bg.text(x0 + 0.012, yy - 0.017, v, fontsize=7.4, color=muted, va="center", transform=ax_bg.transAxes)

    ax_bg.text(0.03, 0.025, "*Rev 2.0 Errata: Leftmost SWD test pad (TPSWD1 / SWDIO) is silkscreen-labeled 'SWCLK_TP' on F.SilkS. LEDGREEN1 is 0805 while Red/Blue are 0603. JLCPCB Batch W2026122018443598 (chill_vandu_Y9).",
               fontsize=7.7, color=rose, style="italic", va="center", transform=ax_bg.transAxes)
    fig.savefig(out_path, dpi=220, facecolor=bg)
    plt.close(fig)
    print(f"saved {out_path}")

def build_pdf():
    def img_uri(p: Path) -> str:
        return p.resolve().as_uri()

    c, r = DATA["compact_rev1"], DATA["rev2"]
    nl = r["net_lengths_mm"]
    fw = DATA["firmware"]

    bom_html_rows = ""
    for row in DATA["bom"]:
        lcsc = row.get("LCSC Part #", "") or "—"
        des = row.get("Designator") or row.get("\ufeffDesignator") or ""
        bom_html_rows += f"""
        <tr>
          <td class="mono">{html.escape(des)}</td>
          <td>{html.escape(row.get('Value',''))}</td>
          <td class="mono small">{html.escape(row.get('Footprint',''))}</td>
          <td class="center">{html.escape(row.get('Quantity',''))}</td>
          <td class="mono">{html.escape(lcsc)}</td>
        </tr>"""

    dual_hero = RENDERS / "hero_dual_studio.png"
    hero_path = dual_hero if dual_hero.exists() else (IMAGES / "chill_vandu.png")
    front_hero = RENDERS / "hero_front_studio.png"
    back_hero = RENDERS / "hero_back_studio.png"

    html_doc = f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>Chill Vandu Rev 2.0 — Engineering & Hardware Report</title>
<style>
  @page {{
    size: A4;
    margin: 14mm 14mm 16mm 14mm;
    @bottom-left {{
      content: "Navelect Electronics  •  Chill Vandu Rev 2.0 Engineering Report";
      font-family: "DejaVu Sans", sans-serif;
      font-size: 7.5pt;
      color: #64748B;
    }}
    @bottom-right {{
      content: "Page " counter(page) " of " counter(pages);
      font-family: "DejaVu Sans", sans-serif;
      font-size: 7.5pt;
      color: #64748B;
    }}
  }}
  @page :first {{
    margin: 0;
    @bottom-left {{ content: none; }}
    @bottom-right {{ content: none; }}
  }}
  * {{ box-sizing: border-box; }}
  body {{
    font-family: "DejaVu Sans", sans-serif;
    font-size: 9.2pt;
    line-height: 1.48;
    color: #1E293B;
    margin: 0;
  }}
  .cover {{
    width: 210mm;
    height: 297mm;
    background: linear-gradient(155deg, #071018 0%, #0E1B28 58%, #09131C 100%);
    color: #E6EDF3;
    padding: 20mm 18mm 18mm 18mm;
    display: flex;
    flex-direction: column;
    justify-content: space-between;
    page-break-after: always;
  }}
  .cover-badge {{
    display: inline-block;
    border: 1px solid #34D399;
    color: #34D399;
    font-size: 8pt;
    font-weight: bold;
    letter-spacing: 1.6px;
    padding: 4px 11px;
    border-radius: 3px;
    text-transform: uppercase;
  }}
  .cover h1 {{
    font-size: 32pt;
    line-height: 1.1;
    margin: 14px 0 10px 0;
    color: #F8FAFC;
    letter-spacing: -0.5px;
  }}
  .cover h2 {{
    font-size: 13pt;
    font-weight: normal;
    color: #38BDF8;
    margin: 0 0 16px 0;
  }}
  .cover-hero {{
    width: 100%;
    border-radius: 8px;
    border: 1px solid #24384B;
    margin: 10px 0 16px 0;
  }}
  .cover-grid {{
    display: table;
    width: 100%;
    border-collapse: separate;
    border-spacing: 8px 0;
    margin: 0 -8px;
  }}
  .cover-kpi {{
    display: table-cell;
    width: 25%;
    background: rgba(17, 26, 36, 0.92);
    border: 1px solid #24384B;
    border-top: 3px solid #38BDF8;
    border-radius: 5px;
    padding: 9px 10px;
  }}
  .cover-kpi.em {{ border-top-color: #34D399; }}
  .cover-kpi.am {{ border-top-color: #FBBF24; }}
  .cover-kpi.ro {{ border-top-color: #FB7185; }}
  .kpi-num {{ font-size: 13.5pt; font-weight: bold; color: #F8FAFC; }}
  .kpi-lbl {{ font-size: 7.3pt; color: #94A3B8; text-transform: uppercase; letter-spacing: 0.6px; margin-top: 2px; }}
  .cover-meta {{
    font-size: 8.2pt;
    color: #94A3B8;
    border-top: 1px solid #24384B;
    padding-top: 10px;
    display: flex;
    justify-content: space-between;
  }}
  h2.sec {{
    font-size: 14.5pt;
    color: #0F172A;
    border-bottom: 2px solid #0EA5E9;
    padding-bottom: 3px;
    margin: 14px 0 9px 0;
    page-break-after: avoid;
  }}
  h3.sub {{
    font-size: 10.6pt;
    color: #0F766E;
    margin: 11px 0 5px 0;
    page-break-after: avoid;
  }}
  p {{ margin: 0 0 7px 0; }}
  .page-break {{ page-break-before: always; }}
  .fig {{
    margin: 5px 0 7px 0;
    text-align: center;
    page-break-inside: avoid;
  }}
  .fig img {{
    max-width: 100%;
    max-height: 62mm;
    width: auto;
    height: auto;
    border-radius: 5px;
    border: 1px solid #CBD5E1;
  }}
  .fig.tall img {{
    max-height: 82mm;
  }}
  .fig.compact img {{
    max-height: 57mm;
  }}
  .fig-cap {{
    font-size: 7.9pt;
    color: #475569;
    margin-top: 3px;
    font-style: italic;
    text-align: left;
  }}
  .dual {{
    display: table;
    width: 100%;
    border-collapse: separate;
    border-spacing: 8px 0;
    margin: 6px -8px 10px -8px;
  }}
  .dual-cell {{
    display: table-cell;
    width: 50%;
    vertical-align: top;
  }}
  .dual-cell img {{
    width: 100%;
    max-height: 44mm;
    object-fit: cover;
    border-radius: 5px;
    border: 1px solid #CBD5E1;
  }}
  table.data {{
    width: 100%;
    border-collapse: collapse;
    font-size: 7.9pt;
    margin: 6px 0 10px 0;
  }}
  table.data th {{
    background: #0F172A;
    color: #F8FAFC;
    text-align: left;
    padding: 5px 6px;
    font-weight: bold;
    border: 1px solid #0F172A;
  }}
  table.data td {{
    padding: 3.6px 6px;
    border: 1px solid #CBD5E1;
    vertical-align: top;
  }}
  table.data tr:nth-child(even) td {{ background: #F8FAFC; }}
  .mono {{ font-family: "DejaVu Sans Mono", monospace; font-size: 7.4pt; }}
  .small {{ font-size: 6.8pt; }}
  .center {{ text-align: center; }}
  .callout {{
    background: #F0FDF4;
    border-left: 4px solid #10B981;
    padding: 8px 11px;
    margin: 8px 0 10px 0;
    border-radius: 0 4px 4px 0;
    font-size: 8.6pt;
    page-break-inside: avoid;
  }}
  .callout.warn {{
    background: #FFF1F2;
    border-left-color: #E11D48;
  }}
  .callout.info {{
    background: #F0F9FF;
    border-left-color: #0284C7;
  }}
  code {{
    font-family: "DejaVu Sans Mono", monospace;
    background: #E2E8F0;
    padding: 1px 4px;
    border-radius: 3px;
    font-size: 8pt;
  }}
</style>
</head>
<body>

<!-- ═══ COVER PAGE ═══ -->
<div class="cover">
  <div>
    <span class="cover-badge">Navelect Electronics  •  Hardware &amp; Firmware Dossier</span>
    <h1>Chill Vandu<br>Rev 2.0</h1>
    <h2>RP2040 Custom USB-A Interface &amp; Multi-Mode Security-Testing Platform</h2>
    <img class="cover-hero" src="{img_uri(hero_path)}" alt="Chill Vandu Rev 2.0 Hero Render">
    <div class="cover-grid">
      <div class="cover-kpi">
        <div class="kpi-num">40.7 × 47.9 mm</div>
        <div class="kpi-lbl">2-Layer 1.6 mm FR-4</div>
      </div>
      <div class="cover-kpi em">
        <div class="kpi-num">0.026 mm</div>
        <div class="kpi-lbl">Total USB D+/D− Skew</div>
      </div>
      <div class="cover-kpi am">
        <div class="kpi-num">500 mA LDO</div>
        <div class="kpi-lbl">LW5433A23E 3.3 V Rail</div>
      </div>
      <div class="cover-kpi ro">
        <div class="kpi-num">107.4 KiB</div>
        <div class="kpi-lbl">Unified C Firmware (0.66%)</div>
      </div>
    </div>
  </div>
  <div class="cover-meta">
    <span><strong>Author:</strong> Navelect Electronics</span>
    <span><strong>JLCPCB Batch:</strong> W2026122018443598 (<code>chill_vandu_Y9</code>)</span>
    <span><strong>Commit:</strong> <code>{DATA['commit']}</code></span>
    <span><strong>Tools:</strong> KiCad 10 • Ngspice-47 • Pico SDK 2.3.1</span>
  </div>
</div>

<!-- ═══ PAGE 2: EXECUTIVE SUMMARY & ARCHITECTURE ═══ -->
<h2 class="sec">1. Executive Summary &amp; Hardware Architecture</h2>
<p>
  <strong>Chill Vandu Rev 2.0</strong> is an open-hardware, dual-sided RP2040 USB-A interface board designed for
  authorized security demonstrations, education, and USB HID/MSC testing. Designed in KiCad 10 for JLCPCB
  Standard PCBA, Rev 2.0 replaces the earlier dense Rev 1 draft (<code>compact</code> branch, 42.01 × 22.02 mm,
  USB-C concept) with a clean, manufacturable <strong>40.73 × 47.89 mm</strong> 2-layer layout featuring a direct
  through-hole USB-A male plug, upgraded 500 mA LDO, matched USB differential pair over a local GND island,
  16 MiB QSPI flash, microSD slot, three physical mode buttons, three active-low status LEDs, I²C OLED header,
  and SWD debug pads.
</p>

<div class="callout info">
  <strong>Authorized-Use Safety Architecture:</strong> The board boots into <strong>Safe Idle</strong> on every power cycle
  with no auto-firing payloads. Hardware buttons stuck at boot are ignored until released. Triggering Mode 1 or Mode 2
  requires a <em>short press</em> to select followed by a <em>1.5 s long press</em> to arm, while Mode 3 (Editor) forces
  HID silent and exposes the configuration drive over USB Mass Storage.
</div>

<div class="dual">
  <div class="dual-cell">
    <img src="{img_uri(front_hero if front_hero.exists() else IMAGES / 'ddd.png')}" alt="Front Studio Render">
    <div class="fig-cap">Figure 1a: Top side (F.Cu / F.SilkS) — USB2 AM90, ESD D1, 27 Ω R11/R12, LDO U2, BOOT/RUN, SWD pads, I²C J1, QR code &amp; custom dragon silkscreen.</div>
  </div>
  <div class="dual-cell">
    <img src="{img_uri(back_hero if back_hero.exists() else IMAGES / 'chill_vandu.png')}" alt="Back Studio Render">
    <div class="fig-cap">Figure 1b: Bottom side (B.Cu / B.SilkS) — RP2040 U3, W25Q128 U1, 12 MHz X1, microSD Card1, Mode 1–3 buttons, RGB status LEDs &amp; Navelect branding.</div>
  </div>
</div>

<h3 class="sub">1.1 Stackup &amp; Layer Utilization</h3>
<table class="data">
  <thead><tr><th>Layer / Parameter</th><th>Material / Spec</th><th>Copper / Thickness</th><th>Role &amp; Area</th></tr></thead>
  <tbody>
    <tr><td><code>F.Mask</code> / <code>B.Mask</code></td><td>Green solder mask</td><td>0.010 mm (each side)</td><td>Pad opening clearance 0.005 mm</td></tr>
    <tr><td><code>F.Cu</code> (Top)</td><td>1 oz Electrodeposited Cu</td><td>0.035 mm</td><td>3.3 V plane + GND island under USB (1,639.5 mm², 84.1% filled)</td></tr>
    <tr><td><code>dielectric 1</code></td><td>FR-4 Core</td><td>1.510 mm</td><td>εr = 4.5, tan δ = 0.02 (total board 1.60 mm)</td></tr>
    <tr><td><code>B.Cu</code> (Bottom)</td><td>1 oz Electrodeposited Cu</td><td>0.035 mm</td><td>Full GND reference plane (1,614.3 mm², 82.8% filled)</td></tr>
  </tbody>
</table>

<h3 class="sub">1.2 Pinout &amp; Quick-Reference Card</h3>
<div class="fig tall">
  <img src="{img_uri(RENDERS / 'pinout_quickref_card.png')}" alt="Pinout Card">
  <div class="fig-cap">Figure 2: Verified Rev 2.0 GPIO mapping, button/LED states, expansion header J1, and SWD pad reference (matching <code>Firmwere/board/chill_vandu_rev2.h</code>).</div>
</div>

<!-- ═══ PAGE 3: SIGNAL INTEGRITY & NGSPICE SIMULATIONS ═══ -->
<div class="page-break"></div>
<h2 class="sec">2. Signal Integrity &amp; Ngspice-47 Simulations</h2>
<p>
  All electrical curves below come directly from <strong>ngspice-47</strong> netlists stored in <code>docs/sim/</code>
  paired with exact trace lengths extracted from <code>chill_vandu.kicad_pcb</code>. No values are synthetic or estimated
  by hand outside the stated component parasitic models.
</p>

<div class="fig">
  <img src="{img_uri(PLOTS / '01_usb_bus_matching.png')}" alt="USB Bus Matching">
  <div class="fig-cap">Figure 3: Exact copper track lengths across the USB differential pair (connector-side Δ = 0.0002 mm, end-to-end Δ = 0.0264 mm / 0.18 ps), W25Q128 QSPI bus, and microSD bus.</div>
</div>

<div class="fig">
  <img src="{img_uri(PLOTS / '03_ngspice_usb_termination.png')}" alt="USB Termination">
  <div class="fig-cap">Figure 4: Real ngspice-47 transient step response of USB Full-Speed (12 Mbps) driver through Z₀ = 45 Ω single-ended line (90 Ω diff) with USBLC6-2SC6 C_esd = 3.5 pF. Adding R11/R12 = 27 Ω brings total source impedance to ~39 Ω (Γs ≈ −0.071), slashing overshoot from 59.5% down to 7.6% while preserving a crisp 2.65 ns 10–90% edge.</div>
</div>

<div class="fig">
  <img src="{img_uri(PLOTS / '02_ngspice_pdn_impedance.png')}" alt="PDN Impedance">
  <div class="fig-cap">Figure 5: Real ngspice-47 AC PDN impedance sweep (1 kHz–500 MHz) comparing a lone 10 µF MLCC against the full Chill Vandu Rev 2.0 3.3 V decoupling network (C2 = 10 µF, C5/C7 = 2×1 µF, plus 10×100 nF distributed at RP2040, Flash, and microSD). Target impedance is 330 mΩ (5% ripple at 500 mA burst).</div>
</div>

<!-- ═══ PAGE 4: POWER, THERMAL & PCB EVOLUTION ═══ -->
<div class="page-break"></div>
<h2 class="sec">3. Power Budget, LED Margin &amp; PCB Evolution</h2>

<div class="fig compact">
  <img src="{img_uri(PLOTS / '04_power_ldo_leds.png')}" alt="Power and LEDs">
  <div class="fig-cap">Figure 6: Left — LW5433A23E SOT-23-5 dissipation across load current showing the 2.5× current headroom gain over the legacy 200 mA XC6206 for microSD write bursts. Right — Real ngspice-47 DC sweep of all three active-low LED channels across 3.0–3.6 V, including the worst-case GaP green Vf curve at 100 Ω.</div>
</div>

<div class="fig compact">
  <img src="{img_uri(PLOTS / '05_pcb_metrics_rev1_vs_rev2.png')}" alt="PCB Metrics">
  <div class="fig-cap">Figure 7: Exact comparison between the earlier compact draft (<code>compact</code> branch: 42.01 × 22.02 mm, unfinished pours) and the fabricated Rev 2.0 board (<code>main</code> branch: 40.73 × 47.89 mm, 537.0 mm routed copper, 61 plated through vias).</div>
</div>

<h3 class="sub">3.1 Unified Multi-Mode Firmware &amp; Flash Map</h3>
<p>
  Built in C with <strong>Pico SDK 2.3.1</strong>, <strong>TinyUSB 0.18</strong>, and <strong>FatFs R0.15</strong>,
  the single unified firmware image compiles to <strong>109,964 bytes</strong> (<code>107.4 KiB</code>, just 0.66% of
  the 16 MiB W25Q128 flash), leaving ~11.89 MiB for future expansion above the 4.00 MiB fallback FAT volume at
  <code>0x00C00000</code>. Note: <code>PICO_RP2040_USB_DEVICE_ENUMERATION_FIX=0</code> is mandatory because the E5
  workaround commandeers GPIO15, which is wired to microSD chip-select on Rev 2.0.
</p>
<div class="fig compact">
  <img src="{img_uri(PLOTS / '06_firmware_flash_map.png')}" alt="Flash Map">
  <div class="fig-cap">Figure 8: W25Q128JVSIQTR 16 MiB QSPI flash partition layout and nominal interface bandwidth hierarchy (USB FS vs PIO SPI SD vs QSPI XIP).</div>
</div>

<!-- ═══ PAGE 5: BOM & ERRATA ═══ -->
<div class="page-break"></div>
<h2 class="sec">4. Bill of Materials (JLCPCB / LCSC Rev 2.0)</h2>
<p>
  Exact production BOM from <code>kicad_design/chill_vandu/production/bom.csv</code> (54 populated/through-hole designators
  across 23 line items, plus 5 graphic-only <code>G***</code> footprints ignored during assembly).
</p>
<table class="data">
  <thead><tr><th style="width:31%;">Designators</th><th style="width:17%;">Value / MPN</th><th style="width:34%;">Footprint</th><th style="width:6%;text-align:center;">Qty</th><th style="width:12%;">LCSC #</th></tr></thead>
  <tbody>{bom_html_rows}</tbody>
</table>

<div class="page-break"></div>
<h2 class="sec">5. Hardware Errata, Verification &amp; Bring-Up Checklist</h2>
<div class="callout warn">
  <strong>Rev 2.0 Known Errata (fix in Rev 2.1):</strong>
  <ol style="margin:4px 0 0 18px;padding:0;">
    <li><strong>SWD Silkscreen Typo:</strong> On <code>F.SilkS</code>, both leftmost (<code>TPSWD1</code> / SWDIO) and middle (<code>TPSWCLK1</code> / SWCLK) pads read <code>SWCLK_TP</code>.</li>
    <li><strong>LED Package Mismatch:</strong> <code>LEDGREEN1</code> (<code>C2297</code>) is <strong>0805</strong> whereas <code>LEDRED1</code> and <code>LEDBLUE1</code> are <strong>0603</strong>. Confirm orientation and brightness on first articles; if emerald green Vf is ~2.1 V (GaP instead of InGaN), peak current reaches ~10.2 mA @ 3.3 V (still under RP2040 12 mA max).</li>
    <li><strong>Pull-Ups:</strong> No external pull-ups on GPIO9 (<code>SD_CD</code>) or GPIO18/19/20 (mode buttons); firmware enables internal pull-ups.</li>
    <li><strong>All-Severity DRC Notes:</strong> Saved error-level <code>DRC.rpt</code> is <strong>0 errors / 0 unconnected / 0 footprint errors</strong>. Full all-severity scan flagged 66 warnings (6× 0.5 mm silk text height, 3× silk-over-copper, 2× silk-edge clearance, 9× dangling GND/3V3 stitching vias) and 3 excluded courtyard errors (<code>U3</code> malformed courtyard, SWD pad courtyards).</li>
    <li><strong>USB VID/PID:</strong> Development placeholder <code>0x1209:0x5A10</code> — assign a unique PID before public distribution.</li>
  </ol>
</div>

<div class="callout">
  <strong>First-Article Bring-Up Sequence (JLCPCB Batch <code>W2026122018443598</code>):</strong>
  <ol style="margin:4px 0 0 18px;padding:0;">
    <li>Visual microscope inspection: check RP2040 LQFN-56 solder fillets, LEDGREEN1 0805 polarity, and USB-A AM90 shield joints.</li>
    <li>Unpowered continuity: verify no short between <code>VBUS</code>–<code>GND</code> and <code>3V3</code>–<code>GND</code>.</li>
    <li>Current-limited 5 V USB power-up: confirm <code>3V3</code> measures 3.30 ± 0.10 V and LDO stays cool (&lt; 45 °C idle).</li>
    <li>Hold <code>BOOTSEL1</code> during plug-in → verify <code>RPI-RP2</code> mounts → flash <code>chill_vandu_firmware.uf2</code> (220,160 B).</li>
    <li>Confirm cold boot lands in <strong>Safe Idle</strong>, test <code>SW3</code> (Mode 3 Green Editor MSC mount), <code>SW2</code> (Mode 1), <code>SW4</code> (Mode 2), and microSD read/write reliability.</li>
  </ol>
</div>

<h3 class="sub">Companion Assets Generated in <code>docs/</code></h3>
<table class="data">
  <thead><tr><th>Asset Path</th><th>Description</th></tr></thead>
  <tbody>
    <tr><td class="mono">docs/assets/renders/hero_{'{front,back,dual}'}_studio.png</td><td>Blender 5.2.6 LTS Cycles studio renders from KiCad GLB export</td></tr>
    <tr><td class="mono">docs/assets/renders/pinout_quickref_card.png</td><td>High-res dual-side annotated pinout &amp; errata reference card</td></tr>
    <tr><td class="mono">docs/assets/plots/01..06_*.{'{png,svg}'}</td><td>6 technical plots (PCB length matching, Ngspice-47 PDN/USB/LED, thermal, flash map)</td></tr>
    <tr><td class="mono">docs/assets/videos/USBSignalFlow.mp4</td><td>Manim CE 0.22.1 1080p animation of USB signal chain &amp; termination</td></tr>
    <tr><td class="mono">docs/assets/videos/ArchitectureAndModes.mp4</td><td>Manim CE 0.22.1 1080p animation of power tree, storage &amp; 3-mode state machine</td></tr>
    <tr><td class="mono">docs/sim/*.cir / *.dat</td><td>Reproducible ngspice-47 netlists and raw simulation datasets</td></tr>
  </tbody>
</table>

</body>
</html>
"""
    html_path = ROOT / "docs" / "scripts" / "report.html"
    html_path.write_text(html_doc, encoding="utf-8")
    weasyprint.HTML(str(html_path), base_url=str(ROOT / "docs")).write_pdf(str(PDF_OUT))
    print(f"PDF written: {PDF_OUT} ({PDF_OUT.stat().st_size / 1024:.1f} KiB)")

if __name__ == "__main__":
    import sys
    if "--card-only" in sys.argv:
        make_pinout_card()
    else:
        make_pinout_card()
        build_pdf()
