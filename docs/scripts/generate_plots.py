"""Generate publication-grade engineering plots for Chill Vandu Rev 2.0.

Uses real geometry metrics from board_data.json and real ngspice-47 simulation
outputs from docs/sim/*.dat.
"""
import json
from pathlib import Path
import numpy as np
import matplotlib as mpl
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, Patch
from matplotlib.ticker import FuncFormatter

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "docs" / "assets" / "plots"
SIM = ROOT / "docs" / "sim"
DATA = json.loads((ROOT / "docs" / "scripts" / "board_data.json").read_text())

OUT.mkdir(parents=True, exist_ok=True)

# ── Aesthetic Theme (Navelect Dark Technical Slate) ──────────────────────────
BG       = "#0B1117"
PANEL    = "#111A24"
GRID     = "#1E2D3D"
TEXT     = "#E6EDF3"
MUTED    = "#8B9EB0"
CYAN     = "#38BDF8"
EMERALD  = "#34D399"
AMBER    = "#FBBF24"
ROSE     = "#FB7185"
VIOLET   = "#A78BFA"
ORANGE   = "#FB923C"

mpl.rcParams.update({
    "figure.facecolor": BG,
    "axes.facecolor": PANEL,
    "axes.edgecolor": "#2A3B4C",
    "axes.labelcolor": TEXT,
    "axes.titlecolor": TEXT,
    "axes.titlesize": 12.5,
    "axes.titleweight": "bold",
    "axes.labelsize": 10.5,
    "xtick.color": MUTED,
    "ytick.color": MUTED,
    "xtick.labelsize": 9,
    "ytick.labelsize": 9,
    "text.color": TEXT,
    "grid.color": GRID,
    "grid.linewidth": 0.7,
    "grid.alpha": 0.85,
    "legend.facecolor": "#0F1722",
    "legend.edgecolor": "#2A3B4C",
    "legend.labelcolor": TEXT,
    "legend.fontsize": 8.8,
    "font.family": "DejaVu Sans",
    "savefig.facecolor": BG,
    "savefig.edgecolor": BG,
    "savefig.dpi": 240,
    "savefig.bbox": "tight",
})

def load_ngspice_dat(path: Path):
    """Parse ngspice wrdata output (set wr_vecnames, set wr_singlescale)."""
    lines = [ln.strip() for ln in path.read_text().splitlines() if ln.strip()]
    header = lines[0].split()
    rows = np.array([[float(x) for x in ln.split()] for ln in lines[1:]])
    return header, rows

def save_fig(fig, name: str):
    fig.savefig(OUT / f"{name}.png", dpi=240)
    fig.savefig(OUT / f"{name}.svg")
    plt.close(fig)
    print(f"saved {name}.png + .svg")

def add_footer(fig, note: str):
    fig.text(0.012, 0.008, note, fontsize=7.5, color=MUTED, style="italic")

# ── PLOT 1: USB Diff-Pair, QSPI & SDIO Trace Length Matching ─────────────────
def plot_bus_matching():
    nl = DATA["rev2"]["net_lengths_mm"]
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(13.2, 5.4), gridspec_kw={"width_ratios": [1.05, 1.25]})
    fig.subplots_adjust(wspace=0.28, top=0.82, bottom=0.17, left=0.07, right=0.97)

    # Panel A: USB Differential Pair Segments
    labels = ["USB Conn → ESD\n(/USB_DP / DN)", "ESD → R11/R12\n(D1–R series)", "R11/R12 → RP2040\n(/RP_USB_DP / DN)", "Total D+ / D−\n(End-to-End)"]
    dp = [nl["/USB_DP"], nl["Net-(D1-Pad6)"], nl["/RP_USB_DP"],
          nl["/USB_DP"] + nl["Net-(D1-Pad6)"] + nl["/RP_USB_DP"]]
    dn = [nl["/USB_DN"], nl["Net-(D1-Pad4)"], nl["/RP_USB_DN"],
          nl["/USB_DN"] + nl["Net-(D1-Pad4)"] + nl["/RP_USB_DN"]]

    x = np.arange(len(labels))
    w = 0.34
    b1 = ax1.bar(x - w/2, dp, w, color=CYAN, label="D+ Path", edgecolor="none", zorder=3)
    b2 = ax1.bar(x + w/2, dn, w, color=VIOLET, label="D− Path", edgecolor="none", zorder=3)
    ax1.grid(axis="y", zorder=0)
    ax1.set_xticks(x)
    ax1.set_xticklabels(labels, fontsize=8.5)
    ax1.set_ylabel("Measured PCB Track Length (mm)")
    ax1.set_title("USB Full-Speed Differential Pair Matching")
    ax1.set_ylim(0, 11.6)
    ax1.legend(loc="upper left")

    for i, (p, n) in enumerate(zip(dp, dn)):
        delta = abs(p - n)
        delay_ps = delta * 6.7  # FR-4 microstrip ~6.7 ps/mm (v_p ≈ 1.49e8 m/s)
        ax1.text(i, max(p, n) + 0.32, f"Δ = {delta:.4f} mm\n({delay_ps:.2f} ps)",
                 ha="center", va="bottom", fontsize=7.6, color=EMERALD if delta < 0.05 else AMBER,
                 fontweight="bold")
        ax1.text(i - w/2, p - 0.55 if p > 1.5 else p + 0.1, f"{p:.2f}", ha="center", va="center",
                 fontsize=6.9, color="#04101A", fontweight="bold")
        ax1.text(i + w/2, n - 0.55 if n > 1.5 else n + 0.1, f"{n:.2f}", ha="center", va="center",
                 fontsize=6.9, color="#0B041A", fontweight="bold")

    # Panel B: QSPI Flash & SDIO Bus Lengths
    bus_items = [
        ("QSPI_SD0", nl["/QSPI_SD0"], EMERALD),
        ("QSPI_SCLK", nl["/QSPI_SCLK"], EMERALD),
        ("QSPI_SD3", nl["/QSPI_SD3"], EMERALD),
        ("QSPI_SD1", nl["/QSPI_SD1"], EMERALD),
        ("QSPI_SD2", nl["/QSPI_SD2"], EMERALD),
        ("QSPI_SS", nl["/QSPI_SS"], "#10B981"),
        ("SD_CMD", nl["/SD_CMD"], CYAN),
        ("SD_CLK", nl["/SD_CLK"], CYAN),
        ("SD_D0", nl["/SD_D0"], CYAN),
        ("SD_CD", nl["/SD_CD"], "#0284C7"),
        ("SD_D1", nl["/SD_D1"], CYAN),
        ("SD_D3", nl["/SD_D3"], CYAN),
        ("SD_D2", nl["/SD_D2"], CYAN),
    ]
    y = np.arange(len(bus_items))
    names = [i[0] for i in bus_items]
    vals = [i[1] for i in bus_items]
    cols = [i[2] for i in bus_items]

    ax2.barh(y, vals, color=cols, height=0.66, zorder=3)
    ax2.grid(axis="x", zorder=0)
    ax2.set_yticks(y)
    ax2.set_yticklabels(names, fontsize=8.6, fontfamily="DejaVu Sans Mono")
    ax2.set_xlabel("Track Length (mm)")
    ax2.set_title("QSPI Flash (U1) & microSD Bus (Card1) Lengths")
    ax2.set_xlim(0, 23.0)
    for idx, val in enumerate(vals):
        ax2.text(val + 0.35, idx, f"{val:.2f} mm  ({val*6.7:.0f} ps)", va="center", fontsize=7.6, color=TEXT)
    ax2.set_ylim(-0.8, len(bus_items) + 0.1)
    ax2.legend(handles=[
        Patch(color=EMERALD, label="W25Q128 QSPI (U1) — max skew 77 ps (data/clk)"),
        Patch(color=CYAN, label="microSD 4-bit/SPI (Card1) — max skew 53 ps (data/clk)"),
    ], loc="lower right", bbox_to_anchor=(0.99, 0.01), fontsize=7.6)

    fig.suptitle("Chill Vandu Rev 2.0  |  High-Speed Trace Length & Timing Skew", fontsize=15, fontweight="bold", y=0.95)
    add_footer(fig, "Source: exact copper segment + arc lengths extracted from chill_vandu.kicad_pcb (main). Propagation delay assumes FR-4 microstrip ≈ 6.7 ps/mm (εr = 4.5, εeff ≈ 3.4).")
    save_fig(fig, "01_usb_bus_matching")

# ── PLOT 2: REAL Ngspice PDN Impedance Sweep ─────────────────────────────────
def plot_pdn():
    hdr, rows = load_ngspice_dat(SIM / "pdn_impedance.dat")
    freq = rows[:, 0]
    z_a, z_b, z_c = rows[:, 1], rows[:, 2], rows[:, 3]
    z_tgt = np.full_like(freq, 0.330)  # 5% ripple @ 3.3V (165 mV) / 500 mA LDO rating

    fig, ax = plt.subplots(figsize=(11.8, 5.5))
    fig.subplots_adjust(top=0.83, bottom=0.15, left=0.08, right=0.97)

    ax.loglog(freq, z_a, color=ROSE, lw=1.9, ls="--", alpha=0.9, label="Case A: Single 10 µF bulk MLCC + LDO")
    ax.loglog(freq, z_b, color=AMBER, lw=2.0, ls="-.", alpha=0.92, label="Case B: 10 µF + 2×1 µF (C2, C5, C7) + LDO")
    ax.loglog(freq, z_c, color=EMERALD, lw=2.8, label="Case C: Full Rev 2.0 3V3 Bank (10 µF + 2×1 µF + 10×100 nF)")
    ax.loglog(freq, z_tgt, color=CYAN, lw=1.5, ls=":", label="Target Z = 330 mΩ (5% ripple on 3.3 V @ 500 mA burst)")

    # Shade under-target region
    ax.fill_between(freq, 1e-3, z_tgt, color=CYAN, alpha=0.055, zorder=0)

    # Mark SRF of 100nF bank
    idx_min = np.argmin(z_c)
    f_min, z_min = freq[idx_min], z_c[idx_min]
    ax.scatter([f_min], [z_min], color=EMERALD, s=60, zorder=5, edgecolor="#0B1117", lw=1.2)
    ax.annotate(f"Bank SRF ≈ {f_min/1e6:.1f} MHz\n|Z|min = {z_min*1e3:.1f} mΩ",
                xy=(f_min, z_min), xytext=(f_min * 0.035, 0.0085),
                fontsize=8.6, fontweight="bold", color=EMERALD,
                bbox=dict(boxstyle="round,pad=0.3", fc="#0F1722", ec=EMERALD, lw=0.9),
                arrowprops=dict(arrowstyle="->", color=EMERALD, lw=1.3, connectionstyle="arc3,rad=0.15"))

    # Highlight RP2040/USB harmonic band
    ax.axvspan(12e6, 133e6, color=VIOLET, alpha=0.09, zorder=0)
    ax.text(39e6, 6.5, "RP2040 Clock\n12–133 MHz", ha="center", va="top", fontsize=8.3, color=VIOLET, fontweight="bold")

    ax.set_xlim(1e3, 5e8)
    ax.set_ylim(1.8e-3, 12)
    ax.grid(True, which="both", alpha=0.45)
    ax.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v/1e6:.0f}M" if v >= 1e6 else f"{v/1e3:.0f}k"))
    ax.set_xlabel("Frequency (Hz)")
    ax.set_ylabel("3.3 V PDN Impedance |Z| (Ω)")
    ax.set_title("Simulated 3.3 V Power Distribution Network (PDN) Impedance", pad=10)
    ax.legend(loc="upper left", frameon=True, fontsize=8.2)

    fig.suptitle("Chill Vandu Rev 2.0  |  Ngspice-47 AC Decoupling Analysis", fontsize=15, fontweight="bold", y=0.95)
    add_footer(fig, "Real ngspice-47 AC simulation (docs/sim/pdn_impedance.cir). 0603 MLCC parasitic models: 10 µF (20 mΩ, 1.2 nH), 1 µF (50 mΩ, 1.1 nH), 100 nF (40 mΩ, 1.1 nH + via spread); LW5433A23E Zout = 0.35 Ω + 500 nH loop.")
    save_fig(fig, "02_ngspice_pdn_impedance")

# ── PLOT 3: REAL Ngspice USB Series Termination Transient ────────────────────
def plot_usb_termination():
    hdr, rows = load_ngspice_dat(SIM / "usb_termination.dat")
    t_ns = rows[:, 0] * 1e9
    v0, v27, v45, vsrc = rows[:, 1], rows[:, 2], rows[:, 3], rows[:, 4]

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(13.2, 5.2), gridspec_kw={"width_ratios": [1.55, 0.9]})
    fig.subplots_adjust(wspace=0.24, top=0.82, bottom=0.16, left=0.065, right=0.97)

    ax1.plot(t_ns, vsrc, color=MUTED, lw=1.2, ls=":", label="Ideal Driver Output (3.3 V, tr = 3.5 ns)")
    ax1.plot(t_ns, v0, color=ROSE, lw=2.0, label="R = 0 Ω (Unterminated — Severe Ringing)")
    ax1.plot(t_ns, v27, color=EMERALD, lw=2.6, label="R11/R12 = 27 Ω (Chill Vandu Rev 2.0)")
    ax1.plot(t_ns, v45, color=CYAN, lw=1.9, ls="--", label="R = 45 Ω (Over-Damped Reference)")
    ax1.axhline(3.3, color="#3E5468", lw=0.9, ls="--")
    ax1.axhline(3.6, color=ROSE, lw=0.8, ls="-.", alpha=0.6)
    ax1.text(39.0, 3.63, "3.6 V Abs. Rail Margin", fontsize=7.5, color=ROSE, ha="right")

    pk0 = v0.max()
    pk27 = v27.max()
    ax1.annotate(f"0 Ω Peak: {pk0:.2f} V\n(+{(pk0-3.3)/3.3*100:.1f}% overshoot)",
                 xy=(t_ns[np.argmax(v0)], pk0), xytext=(15.5, 5.05),
                 fontsize=8.2, fontweight="bold", color=ROSE,
                 bbox=dict(boxstyle="round,pad=0.25", fc="#0F1722", ec=ROSE, lw=0.9),
                 arrowprops=dict(arrowstyle="->", color=ROSE, lw=1.2))
    ax1.annotate(f"27 Ω Peak: {pk27:.2f} V\n(+{(pk27-3.3)/3.3*100:.1f}% overshoot)",
                 xy=(t_ns[np.argmax(v27)], pk27), xytext=(15.8, 1.48),
                 fontsize=8.2, fontweight="bold", color=EMERALD,
                 bbox=dict(boxstyle="round,pad=0.25", fc="#0F1722", ec=EMERALD, lw=0.9),
                 arrowprops=dict(arrowstyle="->", color=EMERALD, lw=1.2))

    ax1.set_xlim(0, 40)
    ax1.set_ylim(-0.35, 5.85)
    ax1.grid(True)
    ax1.set_xlabel("Time (ns)")
    ax1.set_ylabel("Receiver Voltage V(rx) (V)")
    ax1.set_title("Single-Ended USB FS Edge Response (Z₀ = 45 Ω, Td = 2.6 ns)")
    ax1.legend(loc="lower right", fontsize=8.0)

    # Panel B: Overshoot & Total Source Impedance Summary
    cases = ["0 Ω\n(12 Ω total)", "27 Ω Fitted\n(39 Ω total)", "45 Ω Ref\n(57 Ω total)"]
    overshoots = [(v0.max() - 3.3)/3.3*100, (v27.max() - 3.3)/3.3*100, (v45.max() - 3.3)/3.3*100]
    undershoots = [abs(v0.min())/3.3*100, abs(v27.min())/3.3*100, abs(v45.min())/3.3*100]
    # 10-90% rise time
    def rise_time(v):
        i10 = np.argmax(v >= 0.33)
        i90 = np.argmax(v >= 2.97)
        return t_ns[i90] - t_ns[i10]
    rtimes = [rise_time(v0), rise_time(v27), rise_time(v45)]

    xb = np.arange(3)
    ax2.bar(xb - 0.19, overshoots, 0.35, color=[ROSE, EMERALD, CYAN], label="Overshoot (%)", zorder=3)
    ax2.bar(xb + 0.19, rtimes, 0.35, color=AMBER, alpha=0.85, label="10–90% Rise Time (ns)", zorder=3)
    ax2.grid(axis="y", zorder=0)
    ax2.set_xticks(xb)
    ax2.set_xticklabels(cases, fontsize=8.6)
    ax2.set_ylabel("Overshoot (%)  /  Rise Time (ns)")
    ax2.set_title("Damping vs Edge Rate Trade-Off")
    ax2.set_ylim(0, max(max(overshoots), max(rtimes)) * 1.25)
    for i in range(3):
        ax2.text(i - 0.19, overshoots[i] + 0.9, f"{overshoots[i]:.1f}%", ha="center", fontsize=8.0, fontweight="bold")
        ax2.text(i + 0.19, rtimes[i] + 0.9, f"{rtimes[i]:.2f} ns", ha="center", fontsize=7.8, color=AMBER, fontweight="bold")
    ax2.legend(loc="upper right", fontsize=8.0)

    fig.suptitle("Chill Vandu Rev 2.0  |  Ngspice-47 USB Series Termination Analysis", fontsize=15, fontweight="bold", y=0.95)
    add_footer(fig, "Real ngspice-47 transient simulation (docs/sim/usb_termination.cir): Ron = 12 Ω, USBLC6-2SC6 C_esd = 3.5 pF, Z0 = 45 Ω single-ended (90 Ω diff), C_load = 8 pF.")
    save_fig(fig, "03_ngspice_usb_termination")

# ── PLOT 4: LDO Thermal Dissipation + REAL Ngspice LED Drive Sweep ──────────
def plot_power_leds():
    hdr, rows = load_ngspice_dat(SIM / "led_drive.dat")
    vdd = rows[:, 0]
    i_r, i_b, i_g, i_yg = rows[:, 1], rows[:, 2], rows[:, 3], rows[:, 4]

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(13.2, 5.2))
    fig.subplots_adjust(wspace=0.25, top=0.82, bottom=0.16, left=0.065, right=0.97)

    # Panel A: LDO Thermal Budget
    i_ma = np.linspace(0, 520, 300)
    i_a = i_ma / 1000.0
    p_nom = (5.0 - 3.3) * i_a
    p_max = (5.25 - 3.3) * i_a  # USB +5% tolerance
    ax1.plot(i_ma, p_nom * 1000, color=EMERALD, lw=2.6, label="Nominal: VBUS = 5.00 V → 3.30 V")
    ax1.fill_between(i_ma, p_nom * 1000, p_max * 1000, color=AMBER, alpha=0.20, label="USB High Corner (+5%: 5.25 V)")
    ax1.axvline(200, color=ROSE, ls="--", lw=1.6, label="Legacy XC6206 Max (200 mA)")
    ax1.axvline(500, color=CYAN, ls="--", lw=1.6, label="LW5433A23E Rated (500 mA)")

    # Operating regime bands
    ax1.axvspan(20, 60, color=EMERALD, alpha=0.08)
    ax1.text(40, 910, "Idle /\nHID", ha="center", va="top", fontsize=7.5, color=EMERALD)
    ax1.axvspan(100, 180, color=AMBER, alpha=0.08)
    ax1.text(140, 910, "microSD\nWrite Burst", ha="center", va="top", fontsize=7.5, color=AMBER)

    ax1.set_xlim(0, 520)
    ax1.set_ylim(0, 1060)
    ax1.grid(True)
    ax1.set_xlabel("3.3 V Rail Load Current (mA)")
    ax1.set_ylabel("LDO Power Dissipation P_D (mW)")
    ax1.set_title("LW5433A23E (SOT-23-5) LDO Dissipation Budget")
    ax1.legend(loc="lower right", fontsize=7.9)

    ax1_r = ax1.twinx()
    ax1_r.set_ylim(25, 25 + 1.06 * 230)  # nominal θ_JA ≈ 230°C/W estimate for SOT-23-5
    ax1_r.set_ylabel("Est. T_j (°C) @ 25 °C Amb., θ_JA≈230 °C/W", color=MUTED, fontsize=8.8)
    ax1_r.tick_params(axis="y", colors=MUTED)
    ax1_r.spines["right"].set_color("#2A3B4C")

    # Panel B: LED Current Sweep (ngspice-47)
    ax2.plot(vdd, i_r, color=ROSE, lw=2.5, label="LEDRED1 (C2286, 330 Ω, GPIO26)")
    ax2.plot(vdd, i_b, color=CYAN, lw=2.5, label="LEDBLUE1 (C2288, 100 Ω, GPIO25)")
    ax2.plot(vdd, i_g, color=EMERALD, lw=2.5, label="LEDGREEN1 InGaN (C2297, 100 Ω, GPIO24)")
    ax2.plot(vdd, i_yg, color=AMBER, lw=2.0, ls="--", label="Worst-case GaP Green Vf≈2.1 V @ 100 Ω")
    ax2.axhline(12.0, color=VIOLET, lw=1.6, ls=":", label="RP2040 Max Pad Drive Setting (12 mA)")
    ax2.axvline(3.3, color="#3E5468", lw=1.0, ls="--")

    # Annotate nominal 3.3 V currents
    i33 = np.argmin(np.abs(vdd - 3.3))
    ax2.scatter([3.3]*4, [i_r[i33], i_b[i33], i_g[i33], i_yg[i33]],
                color=[ROSE, CYAN, EMERALD, AMBER], s=42, zorder=5, edgecolor=BG)
    _lb = dict(boxstyle="round,pad=0.18", fc="#0B1117", ec="none", alpha=0.82)
    ax2.text(3.318, i_b[i33] + 0.62, f"Blue: {i_b[i33]:.1f} mA", fontsize=7.7, color=CYAN, fontweight="bold", bbox=_lb)
    ax2.text(3.350, i_r[i33] - 0.08, f"Red: {i_r[i33]:.1f} mA", fontsize=7.7, color=ROSE, fontweight="bold", bbox=_lb)
    ax2.text(3.318, i_g[i33] - 0.88, f"Green: {i_g[i33]:.1f} mA", fontsize=7.7, color=EMERALD, fontweight="bold", bbox=_lb)
    ax2.text(3.318, i_yg[i33] - 0.78, f"GaP worst-case: {i_yg[i33]:.1f} mA", fontsize=7.7, color=AMBER, fontweight="bold", ha="left", bbox=_lb)

    ax2.set_xlim(3.0, 3.6)
    ax2.set_ylim(0, 14.5)
    ax2.grid(True)
    ax2.set_xlabel("3.3 V Supply Rail Voltage (V)")
    ax2.set_ylabel("LED Sink Current (mA)")
    ax2.set_title("Active-Low LED Drive Current (Ngspice-47 DC Sweep)")
    ax2.legend(loc="upper left", fontsize=7.8)

    fig.suptitle("Chill Vandu Rev 2.0  |  Power Rail Thermal Budget & LED Drive Margin", fontsize=15, fontweight="bold", y=0.95)
    add_footer(fig, "Left: Analytical P_D = (VBUS − 3.3 V)·I_LOAD; T_j axis uses typical SOT-23-5 θ_JA ≈ 230 °C/W (verify thermally on hardware). Right: Real ngspice-47 DC sweep (docs/sim/led_drive.cir) incl. ~22 Ω RP2040 sink Ron.")
    save_fig(fig, "04_power_ldo_leds")

# ── PLOT 5: Compact (Rev 1) vs Rev 2.0 + Routing Breakdown ──────────────────
def plot_pcb_metrics():
    c, r = DATA["compact_rev1"], DATA["rev2"]
    fig, (ax1, ax2, ax3) = plt.subplots(1, 3, figsize=(14.4, 5.2), gridspec_kw={"width_ratios": [1.05, 1.35, 0.9]})
    fig.subplots_adjust(wspace=0.30, top=0.81, bottom=0.17, left=0.055, right=0.975)

    # Panel A: Compact vs Rev 2.0 (normalized with real annotations)
    metrics = ["Board Area\n(mm²)", "Total Track\n(mm)", "Via Count", "Footprints", "Segments"]
    v_c = [c["area_mm2"], c["total_track_mm"], c["total_vias"], c["total_footprints"], c["total_segments"]]
    v_r = [r["area_mm2"], r["total_track_mm"], r["total_vias"], r["total_footprints"], r["total_segments"]]
    # Normalize each bar pair to max = 100% for visual comparison
    n_c = [vc / max(vc, vr) * 100 for vc, vr in zip(v_c, v_r)]
    n_r = [vr / max(vc, vr) * 100 for vc, vr in zip(v_c, v_r)]

    y = np.arange(len(metrics))
    h = 0.34
    ax1.barh(y + h/2, n_c, h, color=MUTED, alpha=0.85, label="compact (Rev 1 draft)", zorder=3)
    ax1.barh(y - h/2, n_r, h, color=CYAN, label="main (Rev 2.0 fab)", zorder=3)
    ax1.set_yticks(y)
    ax1.set_yticklabels(metrics, fontsize=8.5)
    ax1.set_xlim(0, 134)
    ax1.set_xlabel("Relative Scale (%)")
    ax1.set_title("Rev 1 (compact) vs Rev 2.0")
    ax1.grid(axis="x", zorder=0)
    for i in range(len(metrics)):
        ax1.text(n_c[i] + 2, i + h/2, f"{v_c[i]:.0f}", va="center", fontsize=7.6, color=MUTED)
        ax1.text(n_r[i] + 2, i - h/2, f"{v_r[i]:.0f}", va="center", fontsize=7.8, color=CYAN, fontweight="bold")
    ax1.legend(loc="upper center", bbox_to_anchor=(0.48, -0.15), ncol=2, fontsize=7.4, frameon=True)

    # Panel B: Rev 2.0 Track Length by Subsystem (F.Cu vs B.Cu)
    def classify(net):
        if net == "GND": return "GND"
        if net == "/3V3": return "3.3 V Power"
        if net == "/VBUS": return "VBUS 5 V"
        if "VREG" in net: return "1.1 V Core"
        if net.startswith("/SD_"): return "microSD Bus"
        if net.startswith("/QSPI_"): return "QSPI Flash"
        if "USB" in net or net.startswith("Net-(D1"): return "USB Diff Pair"
        if net in ("/SCL", "/SDA"): return "I²C Header"
        if "GPIO18" in net or "GPIO19" in net or "GPIO20" in net or net == "/RUN" or "BOOTSEL" in net: return "Buttons"
        if "GPIO24" in net or "GPIO25" in net or "GPIO26" in net or "LED" in net: return "Status LEDs"
        if "SWCLK" in net or "SWD" in net: return "SWD Debug"
        if "XIN" in net or "XOUT" in net or "OSC" in net: return "12 MHz Crystal"
        return "Other"

    sub_f, sub_b = {}, {}
    for net, ld in r["net_layer_mm"].items():
        grp = classify(net)
        sub_f[grp] = sub_f.get(grp, 0.0) + ld.get("F.Cu", 0.0)
        sub_b[grp] = sub_b.get(grp, 0.0) + ld.get("B.Cu", 0.0)
    groups = sorted(set(sub_f) | set(sub_b), key=lambda g: -(sub_f.get(g, 0) + sub_b.get(g, 0)))
    yf = np.arange(len(groups))
    fv = [sub_f.get(g, 0.0) for g in groups]
    bv = [sub_b.get(g, 0.0) for g in groups]
    ax2.barh(yf, fv, color=AMBER, height=0.65, label=f"F.Cu ({r['layer_track_mm'].get('F.Cu',0):.0f} mm)", zorder=3)
    ax2.barh(yf, bv, left=fv, color=EMERALD, height=0.65, label=f"B.Cu ({r['layer_track_mm'].get('B.Cu',0):.0f} mm)", zorder=3)
    ax2.invert_yaxis()
    ax2.set_yticks(yf)
    ax2.set_yticklabels(groups, fontsize=8.3)
    ax2.set_xlabel("Total Copper Track Length (mm)")
    ax2.set_title("Rev 2.0 Routing by Subsystem & Layer")
    ax2.grid(axis="x", zorder=0)
    ax2.set_xlim(0, 125)
    for i, (f_, b_) in enumerate(zip(fv, bv)):
        tot = f_ + b_
        ax2.text(tot + 1.5, i, f"{tot:.1f} mm", va="center", fontsize=7.4, color=TEXT)
    ax2.legend(loc="lower right", fontsize=7.8)

    # Panel C: Via Drill Sizes
    vsizes = sorted(r["via_sizes"].items(), key=lambda kv: -kv[1])
    vlbls = [k for k, _ in vsizes]
    vcnts = [v for _, v in vsizes]
    colors_v = [CYAN, AMBER, VIOLET]
    wedges, texts, autotexts = ax3.pie(
        vcnts, labels=vlbls, autopct="%1.0f%%", startangle=140,
        pctdistance=0.77, labeldistance=1.12,
        colors=colors_v[:len(vcnts)], wedgeprops=dict(width=0.45, edgecolor=BG, lw=2),
        textprops=dict(color=TEXT, fontsize=8.2)
    )
    for at in autotexts:
        at.set_color("#071018")
        at.set_fontweight("bold")
    ax3.text(0, 0, f"{r['total_vias']}\nVias", ha="center", va="center", fontsize=12, fontweight="bold", color=TEXT)
    ax3.set_title("Via Size Distribution\n(Pad / Drill)")

    fig.suptitle("Chill Vandu Rev 2.0  |  PCB Evolution, Copper Utilization & Via Breakdown", fontsize=15, fontweight="bold", y=0.95)
    add_footer(fig, "Source: exact S-expression parse of compact branch vs main branch chill_vandu.kicad_pcb (excluding copper zone pours).")
    save_fig(fig, "05_pcb_metrics_rev1_vs_rev2")

# ── PLOT 6: 16 MiB QSPI Flash Map & Firmware Footprint ──────────────────────
def plot_flash_map():
    fw = DATA["firmware"]
    bin_kb = fw["bin_bytes"] / 1024.0
    uf2_kb = fw["uf2_bytes"] / 1024.0

    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(12.2, 4.9), gridspec_kw={"height_ratios": [1.15, 1.0]})
    fig.subplots_adjust(hspace=0.58, top=0.80, bottom=0.16, left=0.06, right=0.96)

    # Full 16 MiB bar
    segs = [
        (0.0, 0.11, ROSE, f"Firmware\n{bin_kb:.1f} KiB"),
        (0.11, 11.89, "#1E3A4C", "Available Firmware / App Space  (~11.89 MiB free)"),
        (12.0, 4.0, EMERALD, "Fallback Config FAT Volume\n4.00 MiB @ 0x00C00000"),
    ]
    for start, width, col, lbl in segs:
        ax1.barh([0], [width], left=[start], height=0.62, color=col, edgecolor=BG, lw=1.5, zorder=3)
        if width >= 1.5:
            ax1.text(start + width/2, 0, lbl, ha="center", va="center", fontsize=9.2,
                     fontweight="bold", color="#071018" if col == EMERALD else TEXT)
    ax1.annotate(f"Firmware Binary\n{bin_kb:.1f} KiB (0.66%)\nUF2: {uf2_kb:.1f} KiB",
                 xy=(0.055, 0.31), xytext=(1.6, 0.68),
                 fontsize=8.2, fontweight="bold", color=ROSE,
                 arrowprops=dict(arrowstyle="->", color=ROSE, lw=1.3))
    ax1.set_xlim(0, 16.0)
    ax1.set_ylim(-0.55, 1.05)
    ax1.set_yticks([])
    ax1.set_xticks([0, 2, 4, 6, 8, 10, 12, 14, 16])
    ax1.set_xticklabels([f"{m} MiB\n(0x{m*1024*1024:08X})" for m in [0,2,4,6,8,10,12,14,16]], fontsize=7.5)
    ax1.set_title("W25Q128JVSIQTR (16 MiB) QSPI Flash Partition Map", pad=8)
    for sp in ("top", "right", "left"):
        ax1.spines[sp].set_visible(False)

    # Bottom panel: Key timing / throughput benchmarks (annotated specs)
    items = [
        ("USB FS Raw Bus Rate", 12.0, "Mbps", CYAN),
        ("USB FS Practical Bulk", 8.0, "Mbps (~1 MB/s)", CYAN),
        ("PIO SD Typical Read/Write", 24.0, "Mbps (~3 MB/s typ)", EMERALD),
        ("QSPI Flash XIP Burst (66 MHz)", 264.0, "Mbps (4-bit)", AMBER),
    ]
    yb = np.arange(len(items))
    vals = [it[1] for it in items]
    cols = [it[3] for it in items]
    ax2.barh(yb, vals, color=cols, height=0.58, zorder=3)
    ax2.set_xscale("log")
    ax2.set_xlim(1, 700)
    ax2.set_yticks(yb)
    ax2.set_yticklabels([it[0] for it in items], fontsize=8.8)
    ax2.set_xlabel("Nominal Interface Bandwidth (Mbps, log scale)")
    ax2.set_title("System Interface Bandwidth Hierarchy (RP2040 @ 133 MHz)")
    ax2.grid(axis="x", which="both", alpha=0.45, zorder=0)
    for i, it in enumerate(items):
        ax2.text(it[1] * 1.15, i, f"{it[1]:.0f} {it[2]}", va="center", fontsize=8.0, color=TEXT, fontweight="bold")

    fig.suptitle("Chill Vandu Rev 2.0  |  Memory Map & Interface Bandwidth", fontsize=15, fontweight="bold", y=0.95)
    add_footer(fig, "Firmware sizes read directly from Firmwere/build/chill_vandu_firmware.{bin,uf2}. Bandwidths reflect nominal interface ratings (12 Mbps USB FS, PIO SPI SD, QSPI XIP @ CLKDIV=2).")
    save_fig(fig, "06_firmware_flash_map")

if __name__ == "__main__":
    plot_bus_matching()
    plot_pdn()
    plot_usb_termination()
    plot_power_leds()
    plot_pcb_metrics()
    plot_flash_map()
    print("ALL 6 PLOTS GENERATED.")
