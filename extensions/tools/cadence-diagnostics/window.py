# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Standalone Tk interface for the offline cadence measurements."""
import colorsys
import csv
from fractions import Fraction
import json
import os
from pathlib import Path
from queue import Empty, SimpleQueue
import signal
import subprocess
import sys
import tempfile
from threading import Thread
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

BASE = Path(__file__).resolve().parent
sys.path.insert(0, str(BASE))

from local_only import restrict_sockets


ERRORS = {
    "offline_isolation": "Die lokale Prozessisolierung konnte nicht eingerichtet werden.",
    "unreadable_video": "Die Datei konnte nicht als eigenständige Videodatei gelesen werden.",
    "timeout": "Das Lesen der Videodatei hat zu lange gedauert.",
    "native_timing": "Eindeutige native Präsentationszeitpunkte konnten nicht ermittelt werden.",
    "invalid_options": "Die Analyse-Einstellungen sind ungültig.",
    "start_after_end": "Der Startzeitpunkt liegt am oder hinter dem Videoende.",
    "duration_unknown": "Verteilte Stichproben erfordern eine bekannte Videodauer. Wähle eine Stichprobe.",
    "too_few_frames": "Ab dem gewählten Startzeitpunkt sind weniger als zwei Bilder verfügbar.",
    "source_changed": "Die Quelldatei wurde während der Analyse verändert.",
    "analysis_failed": "Die Analyse konnte nicht abgeschlossen werden.",
}
VERDICTS = {"confirmed": "Bestätigt", "contradicted": "Widerlegt", "unverifiable": "Unentscheidbar"}
REASONS = {
    "protected_hold": "Rand des Messfensters oder geschützte Standbildfolge",
    "scene_boundary_context": "Nähe zu einem Szenenwechsel",
    "native_match_with_motion_on_both_sides": "Natives Bild identisch, Bewegung auf beiden Seiten",
    "small_residual_between_distinct_motion_steps": "Kleiner Bildunterschied zwischen deutlichen Bewegungsschritten",
    "local_multiscale_similarity_with_motion_context": "Lokale Ähnlichkeit bei mehreren Auflösungen und Bewegung im Umfeld",
    "distinct_moving_original": "Eigenständiges Bild mit Bewegung",
    "weak_spatial_or_motion_evidence": "Ähnlichkeit oder Bewegungskontext nicht ausreichend",
}
COLUMNS = {
    "frame": "Frame", "pts_seconds": "Zeit [s]", "luma_difference": "Luminanz Δ",
    "luma_difference_normalized": "Normiert", "motion_mean": "Bewegung Ø", "motion_max": "Bewegung max.",
    "ssim": "SSIM", "neighbor_difference_ratio": "Nachbarverhältnis", "legacy_verdict": "Bisherige Entscheidung",
}


def phase_color(phase):
    rgb = colorsys.hsv_to_rgb((phase * .61803398875) % 1, .77, .77)
    return "#" + "".join(f"{round(channel * 255):02x}" for channel in rgb)


def save_new(destination, write):
    # Publish a complete report and refuse every existing destination, including hard links.
    destination = Path(destination)
    with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", newline="", prefix=".cadence-",
                                     dir=destination.parent, delete=False) as staged:
        try:
            write(staged)
            staged.flush()
            os.link(staged.name, destination)
        finally:
            os.unlink(staged.name)


class Window:
    def __init__(self, root, bundle):
        self.root, self.bundle = root, bundle
        self.source = self.report = self.pending = self.child = None
        self.events = SimpleQueue()
        self.cancelling = self.closing = False
        root.title("NanoTank Kadenzdiagnose")
        root.geometry("1000x730")
        root.minsize(720, 585)
        root.protocol("WM_DELETE_WINDOW", self.close)

        main = ttk.Frame(root, padding=16)
        main.pack(fill="both", expand=True)
        main.columnconfigure(0, weight=1)
        main.rowconfigure(4, weight=3)
        main.rowconfigure(6, weight=2)
        source = ttk.Frame(main)
        source.grid(row=0, column=0, sticky="ew")
        self.pick = ttk.Button(source, text="Videodatei auswählen…", command=self.choose_source)
        self.pick.pack(side="left")
        self.source_text = ttk.Label(source, text="Keine Datei ausgewählt")
        self.source_text.pack(side="left", padx=12)

        options = ttk.Frame(main)
        options.grid(row=1, column=0, sticky="ew", pady=(12, 8))
        self.start = tk.StringVar(value="0")
        self.frames = tk.StringVar(value="240")
        self.samples = tk.StringVar(value="1")
        self.period = tk.StringVar(value="")
        self.inputs = []
        for column, (title, var, choices, width) in enumerate((
            ("Start [Sekunden]", self.start, (), 12),
            ("Frames je Stichprobe", self.frames, ("60", "120", "240", "600", "1200"), 9),
            ("Stichproben", self.samples, ("1", "2", "3", "4", "5"), 8),
            ("Periode [leer = automatisch]", self.period, ("", "2", "3", "5", "6"), 10),
        )):
            ttk.Label(options, text=title).grid(row=0, column=column, sticky="w", padx=(0, 14))
            field = (ttk.Combobox(options, textvariable=var, values=choices, width=width) if choices
                     else ttk.Entry(options, textvariable=var, width=width))
            field.grid(row=1, column=column, sticky="w", padx=(0, 14), pady=(3, 0))
            self.inputs.append(field)

        actions = ttk.Frame(main)
        actions.grid(row=2, column=0, sticky="ew", pady=(0, 8))
        self.run_button = ttk.Button(actions, text="Analyse starten", command=self.run, state="disabled")
        self.run_button.pack(side="left")
        self.cancel_button = ttk.Button(actions, text="Abbrechen", command=self.cancel, state="disabled")
        self.cancel_button.pack(side="left", padx=6)
        self.status = ttk.Label(actions, text="Die Videodatei wird lokal und lesend geöffnet.")
        self.status.pack(side="left", padx=7)

        summary = ttk.Frame(main)
        summary.grid(row=3, column=0, sticky="ew")
        self.sample_choice = ttk.Combobox(summary, state="disabled", width=5, values=[])
        self.sample_choice.pack(side="right", padx=(4, 0))
        self.sample_choice.bind("<<ComboboxSelected>>", self.show_sample)
        ttk.Label(summary, text="Stichprobe").pack(side="right")
        self.summary = ttk.Label(summary, text="", wraplength=570)
        self.summary.pack(side="left", pady=(2, 4))
        self.chart = tk.Canvas(main, background="#f7f8fb", highlightthickness=1,
                               highlightbackground="#d2d7e0", height=215)
        self.chart.grid(row=4, column=0, sticky="nsew", pady=(0, 4))
        self.chart.bind("<Configure>", self.draw)
        self.legend = ttk.Frame(main)
        self.legend.grid(row=5, column=0, sticky="ew", pady=(0, 6))

        rows = ttk.Frame(main)
        rows.grid(row=6, column=0, sticky="nsew")
        rows.rowconfigure(0, weight=1)
        rows.columnconfigure(0, weight=1)
        self.table = ttk.Treeview(rows, columns=tuple(COLUMNS), show="headings", height=6)
        self.table.grid(row=0, column=0, sticky="nsew")
        scroll = ttk.Scrollbar(rows, command=self.table.yview)
        scroll.grid(row=0, column=1, sticky="ns")
        self.table.configure(yscrollcommand=scroll.set)
        for key, title in COLUMNS.items():
            self.table.heading(key, text=title)
            self.table.column(key, width=65 if key == "frame" else 90, minwidth=47, anchor="e")
        self.table.column("legacy_verdict", width=135)
        self.table.bind("<<TreeviewSelect>>", self.show_reason)
        self.reason = ttk.Label(main, text="")
        self.reason.grid(row=7, column=0, sticky="ew", pady=(4, 0))

        exports = ttk.Frame(main)
        exports.grid(row=8, column=0, sticky="ew", pady=(10, 0))
        self.export_buttons = []
        for title, action in (
            ("Bericht einsehen…", self.preview),
            ("JSON speichern…", lambda: self.save("json")),
            ("CSV speichern…", lambda: self.save("csv")),
        ):
            button = ttk.Button(exports, text=title, command=action, state="disabled")
            button.pack(side="left", padx=(0, 7))
            self.export_buttons.append(button)
        root.after(100, self.poll)

    def choose_source(self):
        path = filedialog.askopenfilename(parent=self.root, title="Videodatei auswählen")
        if path:
            self.source = path
            self.source_text.configure(text="Datei ausgewählt")
            self.clear_result()
            self.run_button.configure(state="normal")

    def clear_result(self):
        self.report = self.pending = None
        self.table.delete(*self.table.get_children())
        self.summary.configure(text="")
        for entry in self.legend.winfo_children():
            entry.destroy()
        self.reason.configure(text="")
        self.sample_choice.set("")
        self.sample_choice.configure(state="disabled", values=[])
        for button in self.export_buttons:
            button.configure(state="disabled")
        self.draw()

    def run(self):
        if self.child is not None or not self.source:
            return
        try:
            start = Fraction(self.start.get().strip().replace(",", ".") or "0")
            frames, samples = int(self.frames.get()), int(self.samples.get())
            period = int(self.period.get()) if self.period.get().strip() else None
            if start < 0 or not 2 <= frames <= 1200 or not 1 <= samples <= 5 or (
                    period is not None and not 2 <= period <= 30):
                raise ValueError
        except (ValueError, ZeroDivisionError):
            messagebox.showerror("Einstellungen", "Start ≥ 0, 2–1200 Frames, 1–5 Stichproben, Periode 2–30.",
                                 parent=self.root)
            return
        settings = dict(source=self.source, start=str(start), frames=frames, samples=samples, period=period)
        self.clear_result()
        try:
            child = subprocess.Popen([sys.executable, "-IB", str(BASE/"measure.py"), str(self.bundle)],
                                     stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                                     start_new_session=True)
        except OSError:
            self.status.configure(text=ERRORS["analysis_failed"])
            return
        self.child = child
        self.set_active(True)
        self.status.configure(text="Videodatei wird gelesen …")
        Thread(target=self.read_worker, args=(child, settings), daemon=True).start()

    def read_worker(self, child, settings):
        try:
            with child.stdin:
                child.stdin.write(json.dumps(settings).encode())
            with child.stdout:
                for line in child.stdout:
                    self.events.put(json.loads(line))
        except (OSError, ValueError):
            pass
        finally:
            self.events.put(dict(event="finished", code=child.wait()))

    def set_active(self, active):
        for widget in (*self.inputs, self.pick, self.run_button):
            widget.configure(state="disabled" if active else "normal")
        self.cancel_button.configure(state="normal" if active else "disabled")

    def poll(self):
        try:
            while True:
                event = self.events.get_nowait()
                kind = event["event"]
                if kind == "finished":
                    self.finish(event["code"])
                    if self.closing:
                        return
                elif self.cancelling:
                    continue
                elif kind == "progress":
                    action = "wird gelesen" if event["stage"] == "decode" else "wird vermessen"
                    self.status.configure(text=f"Stichprobe {event['sample']}/{event['requested_samples']} {action} …")
                elif kind == "result":
                    self.pending = event["report"]
                elif kind == "error":
                    self.status.configure(text=ERRORS.get(event["code"], ERRORS["analysis_failed"]))
        except Empty:
            pass
        self.root.after(100, self.poll)

    def finish(self, code):
        if self.cancelling:
            self.signal_worker(self.child, signal.SIGKILL)
        self.child = None
        if self.closing:
            self.root.destroy()
            return
        self.set_active(False)
        if self.cancelling:
            self.cancelling = False
            self.status.configure(text="Analyse abgebrochen.")
            return
        if code != 0 or not self.pending:
            if "…" in self.status.cget("text"):
                self.status.configure(text=ERRORS["analysis_failed"])
            return
        self.report = self.pending
        self.pending = None
        samples = self.report["samples"]
        requested = self.report["settings"]["requested_samples"]
        detail = f"{len(samples)} von {requested} Stichproben" if requested > 1 else "Eine Stichprobe"
        self.status.configure(text=f"Analyse fertig. {detail}, {sum(len(s['pairs']) for s in samples)} Bildpaare.")
        self.sample_choice.configure(values=list(range(1, len(samples) + 1)), state="readonly")
        self.sample_choice.current(0)
        for button in self.export_buttons:
            button.configure(state="normal")
        self.show_sample()

    def cancel(self):
        if self.child is None or self.cancelling:
            return
        self.cancelling = True
        self.cancel_button.configure(state="disabled")
        self.status.configure(text="Analyse wird abgebrochen …")
        child = self.child
        self.signal_worker(child, signal.SIGTERM)
        self.root.after(1300, lambda: self.signal_worker(child, signal.SIGKILL))

    def signal_worker(self, child, sig):
        if self.child is child:
            try:
                os.killpg(child.pid, sig)
            except ProcessLookupError:
                pass

    def close(self):
        self.closing = True
        if self.child is None:
            self.root.destroy()
        else:
            self.cancel()

    def current_sample(self):
        if not self.report or self.sample_choice.current() < 0:
            return None
        return self.report["samples"][self.sample_choice.current()]

    def show_sample(self, _event=None):
        sample = self.current_sample()
        if not sample:
            return
        stream = self.report["stream"]
        timing = {
            "vfr_indicated": "Hinweis auf VFR", "cfr_compatible_in_samples": "CFR-kompatible Stichproben",
            "undetermined": "Bildratenmodus unbestimmt",
        }[stream["timing"]]
        hints = self.report["shared_hints"]
        periodic = hints["periodic_hints"]
        alternating = hints["alternating_gap_hints"]
        count = len(self.report["samples"])

        def support(row):
            return f" ({row['samples_with_hint']}/{count} Stichproben)" if count > 1 else ""

        hint = "Kein eindeutiger Periodenhinweis"
        if periodic:
            hint = f"Periodenhinweis {periodic[0]['period']}" + support(periodic[0])
        if alternating:
            hint += " · Wechselabstände " + "/".join(map(str, alternating[0]["gaps"])) + support(alternating[0])
        self.summary.configure(text=f"{stream['width']} × {stream['height']} · {stream['codec'] or 'Codec unbekannt'}"
                                    f" · {timing}\n{hint}")
        self.table.delete(*self.table.get_children())
        for row in sample["pairs"]:
            values = [VERDICTS[row[key]] if key == "legacy_verdict" else self.format_value(row[key])
                      for key in COLUMNS]
            self.table.insert("", "end", iid=str(row["frame"]), values=values)
        self.reason.configure(text="")
        period = self.report["settings"]["manual_period"]
        for entry in self.legend.winfo_children():
            entry.destroy()
        if period:
            ttk.Label(self.legend, text="Phase").grid(row=0, column=0, padx=(0, 8))
            for phase in range(period):
                label = ttk.Label(self.legend, text=f"● {phase}", foreground=phase_color(phase))
                label.grid(row=phase // 16, column=1 + phase % 16, padx=(0, 4))
        else:
            ttk.Label(self.legend, text="Jeder Punkt vergleicht ein Bild mit seinem Vorgänger.").pack(side="left")
        self.draw()

    @staticmethod
    def format_value(value):
        if value is None:
            return "—"
        return f"{value:.5g}" if isinstance(value, float) else str(value)

    def show_reason(self, _event):
        sample = self.current_sample()
        selected = self.table.selection()
        if sample and selected:
            row = sample["pairs"][int(selected[0]) - 1]
            reason = REASONS[row["legacy_reason"]]
            self.reason.configure(text=f"Bisherige Begründung  {reason}")

    def draw(self, _event=None):
        chart = self.chart
        chart.delete("all")
        sample = self.current_sample()
        width, height = chart.winfo_width(), chart.winfo_height()
        if not sample or width < 100 or height < 75:
            if width >= 100:
                chart.create_text(width / 2, height / 2, text="Das Diagramm erscheint nach der Analyse.",
                                  fill="#435065")
            return
        period = self.report["settings"]["manual_period"]
        pairs = sample["pairs"]
        data = [row["luma_difference_normalized"] for row in pairs]
        left, top, right, bottom = 65, 24, width - 18, height - 31
        ceiling = max(max(data), .00001)
        chart.create_text(left, 4, text="Normierter Luminanzunterschied", anchor="nw", fill="#202c3c")
        for tick in range(5):
            y = bottom - tick * (bottom - top) / 4
            chart.create_line(left, y, right, y, fill="#d2d7e0")
            chart.create_text(left - 7, y, text=f"{tick * ceiling / 4:.5g}", anchor="e", fill="#435065")
        for tick in range(min(7, len(data))):
            i = round(tick * (len(data) - 1) / max(1, min(7, len(data)) - 1))
            x = left + i * (right - left) / max(1, len(data) - 1)
            chart.create_text(x, bottom + 12, text=str(pairs[i]["frame"]), fill="#435065")
        chart.create_text(right, height - 4, text="Frameindex", anchor="se", fill="#435065")
        points = [(left + i * (right - left) / max(1, len(data) - 1),
                   bottom - (bottom - top) * value / ceiling) for i, value in enumerate(data)]
        if len(points) > 1:
            chart.create_line(*[coord for point in points for coord in point], fill="#516b87")
        if period or len(points) <= 120:
            for (x, y), row in zip(points, pairs):
                color = phase_color(row["frame"] % period) if period else "#235c91"
                chart.create_oval(x-2, y-2, x+2, y+2, fill=color, outline="")

    def preview(self):
        if not self.report:
            return
        window = tk.Toplevel(self.root)
        window.title("Anonymisierter JSON-Bericht")
        window.geometry("810x590")
        content = ttk.Frame(window, padding=10)
        content.pack(fill="both", expand=True)
        text = tk.Text(content, wrap="none")
        scroll = ttk.Scrollbar(content, command=text.yview)
        scroll.pack(side="right", fill="y")
        text.pack(fill="both", expand=True)
        text.configure(yscrollcommand=scroll.set)
        text.insert("1.0", json.dumps(self.report, indent=2, allow_nan=False))
        text.configure(state="disabled")

    def save(self, extension):
        if not self.report:
            return
        path = filedialog.asksaveasfilename(parent=self.root, title=f"{extension.upper()}-Bericht speichern",
                                            initialfile=f"kadenzdiagnose.{extension}",
                                            defaultextension=f".{extension}",
                                            filetypes=[(extension.upper(), f"*.{extension}")])
        if path:
            try:
                save_new(path, self.write_json if extension == "json" else self.write_csv)
                self.status.configure(text=f"{extension.upper()}-Bericht gespeichert.")
            except FileExistsError:
                messagebox.showerror("Bericht speichern", "Die Zieldatei existiert bereits.", parent=self.root)
            except OSError:
                messagebox.showerror("Bericht speichern", "Der Bericht konnte nicht gespeichert werden.",
                                     parent=self.root)

    def write_json(self, stream):
        json.dump(self.report, stream, indent=2, allow_nan=False)
        stream.write("\n")

    def write_csv(self, stream):
        fields = ["sample", *self.report["samples"][0]["pairs"][0]]
        writer = csv.DictWriter(stream, fieldnames=fields)
        writer.writeheader()
        for sample in self.report["samples"]:
            writer.writerows(dict(sample=sample["sample"], **row) for row in sample["pairs"])


def main():
    try:
        restrict_sockets(allow_local=True)
    except OSError:
        print(ERRORS["offline_isolation"], file=sys.stderr)
        return 2
    root = tk.Tk(className="NanoTankKadenzdiagnose")
    window = Window(root, Path(sys.argv[1]))
    for sig in (signal.SIGINT, signal.SIGTERM):
        signal.signal(sig, lambda *_: root.after(0, window.close))
    root.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
