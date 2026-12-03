"""Editor for the utility decision tables (Resources/configs/balance/ai/*.json).

Left: file picker, actions and their considerations. Middle: fields and the curve of the selected consideration.
Right: test inputs (sliders) and a live bar chart of every action's score; the winner is highlighted.
Usage: python tools/utility_editor.py [path.json]     Ctrl+S saves.
"""
import json
import math
import sys
import tkinter as tk
from pathlib import Path
from tkinter import messagebox, ttk

AI_DIR = Path(__file__).resolve().parent.parent / "Resources/configs/balance/ai"
DEFAULT = AI_DIR / "player_bot_utility.json"
CURVES = ["linear", "inverse", "square", "step", "logistic"]

# Drafting-table palette: olive-drab panels, brass for the winner, rust for problems.
INK, PANEL, RAISED, LINE = "#1b1f18", "#242a20", "#2f3629", "#444d3a"
TEXT, DIM = "#dfe2d0", "#9aa388"
BRASS, OLIVE, RUST = "#d4a944", "#7c8a52", "#d9623b"
UI = ("Segoe UI", 10)
MONO = ("Consolas", 10)


def evaluate(c, value):
    rng = c.get("max", 1.0) - c.get("min", 0.0)
    n = 0.0 if rng == 0 else min(1.0, max(0.0, (value - c.get("min", 0.0)) / rng))
    curve = c.get("curve", "linear")
    share = n
    if curve == "inverse":
        share = 1.0 - n
    elif curve == "square":
        share = n * n
    elif curve == "step":
        share = 1.0 if n > 0 else 0.0
    elif curve == "logistic":
        share = 1.0 / (1.0 + math.exp(-c.get("slope", 10.0) * (n - c.get("mid", 0.5))))
    exponent = c.get("exponent", 1.0)
    return share if exponent == 1.0 else share ** exponent


def score(action, inputs):
    total, allowed = action.get("bias", 0.0), True
    for c in action.get("considerations", []):
        share = evaluate(c, inputs.get(c["input"], 0.0))
        if c.get("gate") and share <= 0:
            allowed = False
        if action.get("combine") == "multiply":
            total *= min(1.0, max(0.0, 1.0 - c.get("weight", 1.0) * (1.0 - share)))
        else:
            total += c.get("weight", 1.0) * share
    return total, allowed


def table_files():
    """Every JSON in the AI folder that is a utility table."""
    found = []
    for p in sorted(AI_DIR.glob("*.json")):
        try:
            if "actions" in json.loads(p.read_text(encoding="utf-8")):
                found.append(p)
        except (OSError, ValueError):
            pass
    return found


class Editor(tk.Tk):
    def __init__(self, path):
        super().__init__()
        self.configure(bg=INK)
        self.geometry("1180x640")
        self.inputs, self.fields, self.combos = {}, {}, {}
        self.sel, self.loading, self.dirty = None, False, False
        self.data, self.catalog, self.path = {"actions": []}, {}, Path(path)
        self.style_widgets()
        self.build()
        self.load(self.path)
        self.bind("<Control-s>", lambda _e: self.save())

    def style_widgets(self):
        s = ttk.Style(self)
        s.theme_use("clam")
        s.configure(".", background=PANEL, foreground=TEXT, fieldbackground=RAISED, font=UI, bordercolor=LINE, lightcolor=PANEL, darkcolor=PANEL)
        s.configure("Treeview", background=PANEL, fieldbackground=PANEL, foreground=TEXT, rowheight=24, borderwidth=0)
        s.map("Treeview", background=[("selected", OLIVE)], foreground=[("selected", INK)])
        s.configure("TButton", background=RAISED, padding=(10, 4))
        s.map("TButton", background=[("active", LINE)])
        s.configure("Accent.TButton", background=BRASS, foreground=INK)
        s.map("Accent.TButton", background=[("active", "#e6c065")])
        s.map("TCombobox", fieldbackground=[("readonly", RAISED)], foreground=[("readonly", TEXT)], selectbackground=[("readonly", RAISED)], selectforeground=[("readonly", TEXT)])
        s.configure("TCombobox", arrowcolor=TEXT, selectbackground=RAISED, selectforeground=TEXT)
        s.configure("Horizontal.TScale", background=PANEL, troughcolor=RAISED)
        self.option_add("*TCombobox*Listbox.background", RAISED)
        self.option_add("*TCombobox*Listbox.foreground", TEXT)

    def build(self):
        bar = tk.Frame(self, bg=INK)
        bar.pack(fill="x", padx=10, pady=8)
        self.filebox = ttk.Combobox(bar, state="readonly", width=26, values=[p.name for p in table_files()])
        self.filebox.pack(side="left")
        self.filebox.bind("<<ComboboxSelected>>", lambda _e: self.switch(AI_DIR / self.filebox.get()))
        for text, cmd in [("+ Action", self.add_action), ("+ Consideration", self.add_consideration), ("Delete", self.delete)]:
            ttk.Button(bar, text=text, command=cmd).pack(side="left", padx=(8, 0))
        self.savebtn = ttk.Button(bar, text="Save", style="Accent.TButton", command=self.save)
        self.savebtn.pack(side="right")
        self.status = tk.Label(bar, bg=INK, fg=DIM, font=UI)
        self.status.pack(side="right", padx=10)

        body = tk.Frame(self, bg=INK)
        body.pack(fill="both", expand=True, padx=10, pady=(0, 10))
        left = tk.Frame(body, bg=PANEL)
        left.pack(side="left", fill="y")
        scroll = ttk.Scrollbar(left, orient="vertical")
        scroll.pack(side="right", fill="y", pady=6)
        self.tree = ttk.Treeview(left, show="tree", yscrollcommand=scroll.set)
        scroll.config(command=self.tree.yview)
        self.tree.column("#0", width=290)
        self.tree.pack(fill="both", expand=True, padx=6, pady=6)
        self.tree.bind("<<TreeviewSelect>>", self.on_select)

        mid = tk.Frame(body, bg=PANEL)
        mid.pack(side="left", fill="both", padx=8)
        form = tk.Frame(mid, bg=PANEL)
        form.pack(fill="x", padx=10, pady=10)
        for i, name in enumerate(["id", "bias", "input", "curve", "min", "max", "weight", "gate"]):
            tk.Label(form, text=name, bg=PANEL, fg=DIM, font=UI, width=7, anchor="w").grid(row=i, column=0, pady=2)
            var = tk.StringVar()
            var.trace_add("write", lambda *_a, n=name: self.on_field(n))
            if name == "curve":
                widget = ttk.Combobox(form, textvariable=var, values=CURVES, width=22)
            elif name in ("id", "input"):
                widget = ttk.Combobox(form, textvariable=var, width=22)
                self.combos[name] = widget
            elif name == "gate":
                widget = ttk.Combobox(form, textvariable=var, values=["false", "true"], width=22)
            else:
                widget = ttk.Entry(form, textvariable=var, width=24)
            widget.grid(row=i, column=1, pady=2)
            self.fields[name] = var
        self.note = tk.Label(mid, bg=PANEL, fg=DIM, font=UI, justify="left", wraplength=300, anchor="w")
        self.note.pack(fill="x", padx=10)
        self.canvas = tk.Canvas(mid, width=320, height=210, bg=INK, highlightthickness=0)
        self.canvas.pack(padx=10, pady=10)

        right = tk.Frame(body, bg=PANEL)
        right.pack(side="left", fill="both", expand=True)
        tk.Label(right, text="Test inputs", bg=PANEL, fg=BRASS, font=("Segoe UI Semibold", 11)).pack(anchor="w", padx=10, pady=(8, 0))
        holder = tk.Frame(right, bg=PANEL)
        holder.pack(fill="x", padx=10)
        sscroll = ttk.Scrollbar(holder, orient="vertical")
        sscroll.pack(side="right", fill="y")
        slidercanvas = tk.Canvas(holder, bg=PANEL, highlightthickness=0, height=250, yscrollcommand=sscroll.set)
        slidercanvas.pack(side="left", fill="x", expand=True)
        sscroll.config(command=slidercanvas.yview)
        self.sliderbox = tk.Frame(slidercanvas, bg=PANEL)
        slidercanvas.create_window(0, 0, window=self.sliderbox, anchor="nw")
        self.sliderbox.bind("<Configure>", lambda _e: slidercanvas.config(scrollregion=slidercanvas.bbox("all")))
        slidercanvas.bind("<Enter>", lambda _e: slidercanvas.bind_all("<MouseWheel>", lambda e: slidercanvas.yview_scroll(-1 * (e.delta // 120), "units")))
        slidercanvas.bind("<Leave>", lambda _e: slidercanvas.unbind_all("<MouseWheel>"))
        tk.Label(right, text="Scores", bg=PANEL, fg=BRASS, font=("Segoe UI Semibold", 11)).pack(anchor="w", padx=10, pady=(10, 0))
        self.bars = tk.Canvas(right, bg=PANEL, highlightthickness=0, height=200)
        self.bars.pack(fill="both", expand=True, padx=10, pady=(0, 8))

    def switch(self, path):
        if self.dirty and not messagebox.askyesno("Unsaved changes", "Discard unsaved changes?"):
            self.filebox.set(self.path.name)
            return
        self.load(path)

    def load(self, path):
        data = json.loads(path.read_text(encoding="utf-8"))
        self.path, self.data, self.sel, self.dirty = path, data, None, False
        try:
            self.catalog = json.loads((AI_DIR / "utility_catalog.json").read_text(encoding="utf-8")).get(path.name, {})
        except OSError:
            self.catalog = {}
        self.filebox.set(path.name)
        self.title(f"Utility table - {path.name}")
        self.mark(False)
        self.refresh_tree()

    def mark(self, dirty):
        self.dirty = dirty
        self.status.config(text="Unsaved changes" if dirty else "Saved", fg=BRASS if dirty else DIM)

    def known(self, kind):
        return sorted(self.catalog.get(kind, {}))

    def refresh_tree(self):
        self.tree.delete(*self.tree.get_children())
        for ai, action in enumerate(self.data["actions"]):
            node = self.tree.insert("", "end", iid=f"a{ai}", text=f'{action["id"]}   bias {action.get("bias", 0)}', open=True)
            for ci, c in enumerate(action.get("considerations", [])):
                gate = "gate " if c.get("gate") else ""
                self.tree.insert(node, "end", iid=f"a{ai}c{ci}", text=f'{gate}{c["input"]}  {c.get("curve", "linear")} x{c.get("weight", 1)}')
        self.rebuild_sliders()
        self.update_view()

    def rebuild_sliders(self):
        names = sorted({c["input"] for a in self.data["actions"] for c in a.get("considerations", [])})
        for w in self.sliderbox.winfo_children():
            w.destroy()
        for name in names:
            hi = max([c.get("max", 1.0) for a in self.data["actions"] for c in a.get("considerations", []) if c["input"] == name] + [1.0])
            var = tk.DoubleVar(value=self.inputs.get(name, 0.0))
            var.trace_add("write", lambda *_a, n=name, v=var: self.on_slider(n, v))
            row = tk.Frame(self.sliderbox, bg=PANEL)
            row.pack(fill="x", pady=1)
            known = name in self.catalog.get("inputs", {}) or not self.catalog
            tk.Label(row, text=name, width=16, anchor="w", bg=PANEL, fg=TEXT if known else RUST, font=UI).pack(side="left")
            ttk.Scale(row, from_=0, to=hi * 1.5, orient="horizontal", variable=var, length=200).pack(side="left")
            self.inputs.setdefault(name, 0.0)

    def on_slider(self, name, var):
        try:
            self.inputs[name] = var.get()
        except tk.TclError:
            return
        self.update_view()

    def selected(self):
        sel = self.tree.selection()
        if not sel:
            return None, None
        iid = sel[0]
        return int(iid[1:].split("c")[0]), (int(iid.split("c")[1]) if "c" in iid else None)

    def on_select(self, _event=None):
        ai, ci = self.selected()
        self.sel = (ai, ci)
        if ai is None:
            return
        self.loading = True
        action = self.data["actions"][ai]
        values = {"id": action["id"], "bias": action.get("bias", 0)}
        if ci is not None:
            c = action["considerations"][ci]
            values.update({"input": c["input"], "curve": c.get("curve", "linear"), "min": c.get("min", 0), "max": c.get("max", 1), "weight": c.get("weight", 1), "gate": str(c.get("gate", False)).lower()})
        self.combos["id"]["values"] = self.known("actions")
        self.combos["input"]["values"] = self.known("inputs")
        for name, var in self.fields.items():
            var.set(str(values.get(name, "")))
        self.loading = False
        self.update_view()

    def on_field(self, name):
        if self.loading or not self.sel or self.sel[0] is None:
            return
        ai, ci = self.sel
        text = self.fields[name].get()
        target = self.data["actions"][ai]
        if name in ("id", "bias"):
            target[name] = text if name == "id" else self.number(text, target.get("bias", 0))
        elif ci is not None:
            c = target["considerations"][ci]
            if name in ("input", "curve"):
                c[name] = text
            elif name == "gate":
                c["gate"] = text.lower() in ("true", "1", "yes")
            else:
                c[name] = self.number(text, c.get(name, 0))
        self.mark(True)
        self.update_view()

    @staticmethod
    def number(text, fallback):
        try:
            return float(text)
        except ValueError:
            return fallback

    def update_view(self):
        self.draw_curve()
        self.draw_scores()

    def draw_curve(self):
        cv = self.canvas
        cv.delete("all")
        ai, ci = self.sel if self.sel else (None, None)
        if ai is not None and ci is not None:
            c = self.data["actions"][ai]["considerations"][ci]
            lo, hi = c.get("min", 0), c.get("max", 1)
            span = (hi - lo) or 1
            left, right = lo - span * 0.2, hi + span * 0.2
            pts = []
            for i in range(101):
                pts += [24 + 280 * i / 100, 180 - 150 * evaluate(c, left + (right - left) * i / 100)]
            cv.create_rectangle(24, 30, 304, 180, outline=LINE)
            cv.create_line(*pts, fill=BRASS, width=2)
            x = 24 + 280 * (self.inputs.get(c["input"], 0) - left) / (right - left)
            x = min(304, max(24, x))
            cv.create_line(x, 30, x, 180, fill=RUST, dash=(3, 2))
            cv.create_text(24, 194, text=f"{left:.1f}", anchor="w", fill=DIM, font=UI)
            cv.create_text(304, 194, text=f"{right:.1f}", anchor="e", fill=DIM, font=UI)
            cv.create_text(24, 14, text=f'{c["input"]}  ->  {c.get("curve", "linear")}', anchor="w", fill=TEXT, font=UI)
        else:
            cv.create_text(160, 105, text="Select a consideration\nto see its curve", fill=DIM, font=UI, justify="center")
        text = self.describe(ai, ci)
        self.note.config(text=text, fg=RUST if text.startswith("The game does not") else DIM)

    def draw_scores(self):
        cv = self.bars
        cv.delete("all")
        rows = sorted(((score(a, self.inputs), a["id"]) for a in self.data["actions"]), key=lambda r: -r[0][0] if r[0][1] else 1e9)
        top = max([r[0][0] for r in rows if r[0][1]] + [1.0])
        width = max(cv.winfo_width(), 300)
        for rank, ((total, allowed), name) in enumerate(rows):
            y = 6 + rank * 30
            winner = rank == 0 and allowed
            cv.create_text(0, y + 10, text=name, anchor="w", fill=BRASS if winner else (TEXT if allowed else DIM), font=("Segoe UI Semibold", 10) if winner else UI)
            cv.create_rectangle(130, y + 2, width - 70, y + 18, fill=RAISED, outline="")
            if allowed:
                cv.create_rectangle(130, y + 2, 130 + (width - 200) * max(0.0, total) / top, y + 18, fill=BRASS if winner else OLIVE, outline="")
            cv.create_text(width - 62, y + 10, text=f"{total:.2f}" if allowed else "gated", anchor="w", fill=TEXT if allowed else RUST, font=MONO)

    def describe(self, ai, ci):
        if ai is None or not self.catalog:
            return ""
        action = self.data["actions"][ai]
        if ci is None:
            return self.catalog["actions"].get(action["id"]) or f'The game does not know the action "{action["id"]}": it will never be used.'
        name = action["considerations"][ci]["input"]
        return self.catalog["inputs"].get(name) or f'The game does not provide the input "{name}": it always reads 0.'

    def add_action(self):
        self.data["actions"].append({"id": "new_action", "bias": 0.0, "considerations": []})
        self.mark(True)
        self.refresh_tree()

    def add_consideration(self):
        ai, _ = self.selected()
        if ai is not None:
            self.data["actions"][ai].setdefault("considerations", []).append({"input": "input_name", "curve": "linear", "min": 0, "max": 1, "weight": 1})
            self.mark(True)
            self.refresh_tree()

    def delete(self):
        ai, ci = self.selected()
        if ai is None:
            return
        if ci is None:
            del self.data["actions"][ai]
        else:
            del self.data["actions"][ai]["considerations"][ci]
        self.sel = None
        self.mark(True)
        self.refresh_tree()

    def save(self):
        self.path.write_text(json.dumps(self.data, indent="\t") + "\n", encoding="utf-8")
        self.mark(False)


if __name__ == "__main__":
    Editor(sys.argv[1] if len(sys.argv) > 1 else DEFAULT).mainloop()
