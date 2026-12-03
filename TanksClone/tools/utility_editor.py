"""Editor for a utility decision table (Resources/configs/balance/ai/*_utility.json).

Left: actions and their considerations (edit bias, input, curve, min, max, weight, gate).
Right: curve graph of the selected consideration, test inputs as sliders and the live scores of every action.
Usage: python tools/utility_editor.py [path.json]
"""
import json
import sys
import tkinter as tk
from tkinter import filedialog, messagebox, ttk
from pathlib import Path

AI_DIR = Path(__file__).resolve().parent.parent / "Resources/configs/balance/ai"
DEFAULT = AI_DIR / "player_bot_utility.json"
CURVES = ["linear", "inverse", "square", "step"]


def evaluate(c, value):
    rng = c.get("max", 1.0) - c.get("min", 0.0)
    n = 0.0 if rng == 0 else min(1.0, max(0.0, (value - c.get("min", 0.0)) / rng))
    curve = c.get("curve", "linear")
    if curve == "inverse":
        return 1.0 - n
    if curve == "square":
        return n * n
    if curve == "step":
        return 1.0 if n > 0 else 0.0
    return n


def score(action, inputs):
    total, allowed = action.get("bias", 0.0), True
    for c in action.get("considerations", []):
        share = evaluate(c, inputs.get(c["input"], 0.0))
        if c.get("gate") and share <= 0:
            allowed = False
        total += c.get("weight", 1.0) * share
    return total, allowed


class Editor(tk.Tk):
    def __init__(self, path):
        super().__init__()
        self.title("Utility table")
        self.path = Path(path)
        self.catalog = {}
        self.load(self.path)
        self.inputs = {}
        self.sliders = {}
        self.fields = {}
        self.sel = None
        self.build()
        self.refresh_tree()

    def load(self, path):
        """Reads a table; a file that is not a utility table (no 'actions') is refused with a message."""
        data = json.loads(path.read_text(encoding="utf-8"))
        if "actions" not in data:
            messagebox.showwarning("Utility table", f"{path.name} has no 'actions' list, it is not a utility table.\nTables:" + ", ".join(sorted(p.name for p in AI_DIR.glob("*_utility.json")) + sorted(p.name for p in AI_DIR.glob("*_move.json"))))
            return
        self.path, self.data = path, data
        try:
            self.catalog = json.loads((AI_DIR / "utility_catalog.json").read_text(encoding="utf-8")).get(path.name, {})
        except OSError:
            self.catalog = {}
        self.title(f"Utility table - {path.name}")
        if hasattr(self, "tree"):
            self.sel = None

    def known(self, kind):
        return sorted(self.catalog.get(kind, {}))

    def build(self):
        bar = tk.Frame(self)
        bar.pack(fill="x")
        for text, cmd in [("Open", self.open), ("Save", self.save), ("+ action", self.add_action), ("+ consideration", self.add_consideration), ("Delete", self.delete)]:
            tk.Button(bar, text=text, command=cmd).pack(side="left")
        body = tk.Frame(self)
        body.pack(fill="both", expand=True)
        left = tk.Frame(body)
        left.pack(side="left", fill="y")
        self.tree = ttk.Treeview(left, show="tree", height=18)
        self.tree.pack(fill="y")
        self.tree.bind("<<TreeviewSelect>>", self.on_select)
        form = tk.Frame(left)
        form.pack(fill="x")
        for i, name in enumerate(["id", "bias", "input", "curve", "min", "max", "weight", "gate"]):
            tk.Label(form, text=name).grid(row=i, column=0, sticky="w")
            var = tk.StringVar()
            var.trace_add("write", lambda *_a, n=name: self.on_field(n))
            if name == "curve":
                widget = ttk.Combobox(form, textvariable=var, values=CURVES, width=10)
            elif name in ("id", "input"):
                widget = ttk.Combobox(form, textvariable=var, width=20)
                self.combos = getattr(self, "combos", {})
                self.combos[name] = widget
            else:
                widget = tk.Entry(form, textvariable=var, width=14)
            widget.grid(row=i, column=1)
            self.fields[name] = var
        right = tk.Frame(body)
        right.pack(side="left", fill="both", expand=True)
        self.canvas = tk.Canvas(right, width=320, height=200, bg="white")
        self.canvas.pack()
        self.sliderbox = tk.Frame(right)
        self.sliderbox.pack(fill="x")
        self.note = tk.Label(right, justify="left", fg="#a00", wraplength=300, anchor="w")
        self.note.pack(fill="x")
        self.result = tk.Label(right, justify="left", font=("Consolas", 10), anchor="w")
        self.result.pack(fill="x")

    def refresh_tree(self):
        self.tree.delete(*self.tree.get_children())
        for ai, action in enumerate(self.data["actions"]):
            node = self.tree.insert("", "end", iid=f"a{ai}", text=f'{action["id"]} (bias {action.get("bias", 0)})', open=True)
            for ci, c in enumerate(action.get("considerations", [])):
                self.tree.insert(node, "end", iid=f"a{ai}c{ci}", text=f'{c["input"]} {c.get("curve", "linear")} w{c.get("weight", 1)}')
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
            row = tk.Frame(self.sliderbox)
            row.pack(fill="x")
            tk.Label(row, text=name, width=16, anchor="w").pack(side="left")
            tk.Scale(row, from_=0, to=hi * 1.5, resolution=hi / 100, orient="horizontal", variable=var, length=220).pack(side="left")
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
        ai = int(iid[1:].split("c")[0])
        ci = int(iid.split("c")[1]) if "c" in iid else None
        return ai, ci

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
            values.update({"input": c["input"], "curve": c.get("curve", "linear"), "min": c.get("min", 0), "max": c.get("max", 1), "weight": c.get("weight", 1), "gate": c.get("gate", False)})
        self.combos["id"]["values"] = self.known("actions")
        self.combos["input"]["values"] = self.known("inputs")
        for name, var in self.fields.items():
            var.set(str(values.get(name, "")))
        self.loading = False
        self.update_view()

    def on_field(self, name):
        if getattr(self, "loading", False) or not self.sel or self.sel[0] is None:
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
        self.update_view()

    @staticmethod
    def number(text, fallback):
        try:
            return float(text)
        except ValueError:
            return fallback

    def update_view(self):
        self.canvas.delete("all")
        ai, ci = self.sel if self.sel else (None, None)
        if ai is not None and ci is not None:
            c = self.data["actions"][ai]["considerations"][ci]
            lo, hi = c.get("min", 0), c.get("max", 1)
            span = (hi - lo) or 1
            pts = []
            for i in range(0, 101):
                v = lo - span * 0.2 + span * 1.4 * i / 100
                pts += [20 + 280 * i / 100, 180 - 160 * evaluate(c, v)]
            self.canvas.create_rectangle(20, 20, 300, 180, outline="#bbb")
            self.canvas.create_line(*pts, fill="#06c", width=2)
            x = 20 + 280 * (self.inputs.get(c["input"], 0) - (lo - span * 0.2)) / (span * 1.4)
            self.canvas.create_line(x, 20, x, 180, fill="#c40", dash=(3, 2))
            self.canvas.create_text(20, 190, text=f"{lo - span * 0.2:.1f}", anchor="w")
            self.canvas.create_text(300, 190, text=f"{hi + span * 0.2:.1f}", anchor="e")
        text = self.describe(ai, ci)
        self.note.config(text=text, fg="#a00" if text.startswith(("The game does not")) else "#555")
        rows = sorted(((score(a, self.inputs), a["id"]) for a in self.data["actions"]), key=lambda r: -r[0][0] if r[0][1] else 1e9)
        lines = []
        for rank, ((total, allowed), name) in enumerate(rows):
            lines.append(f'{"> " if rank == 0 and allowed else "  "}{name:<16}{total:6.2f}{"" if allowed else "  (gated out)"}')
        self.result.config(text="\n".join(lines))

    def describe(self, ai, ci):
        """What the game does with the selected name, or a warning when the game does not know it."""
        if ai is None or not self.catalog:
            return ""
        action = self.data["actions"][ai]
        if ci is None:
            return self.catalog["actions"].get(action["id"]) or f'The game does not know the action "{action["id"]}": it will never be used.'
        name = action["considerations"][ci]["input"]
        return self.catalog["inputs"].get(name) or f'The game does not provide the input "{name}": it always reads 0.'

    def add_action(self):
        self.data["actions"].append({"id": "new_action", "bias": 0.0, "considerations": []})
        self.refresh_tree()

    def add_consideration(self):
        ai, _ = self.selected()
        if ai is not None:
            self.data["actions"][ai].setdefault("considerations", []).append({"input": "input_name", "curve": "linear", "min": 0, "max": 1, "weight": 1})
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
        self.refresh_tree()

    def open(self):
        name = filedialog.askopenfilename(initialdir=self.path.parent, filetypes=[("JSON", "*.json")])
        if name:
            self.load(Path(name))
            self.refresh_tree()

    def save(self):
        self.path.write_text(json.dumps(self.data, indent="\t") + "\n", encoding="utf-8")
        self.title(f"Utility table - saved {self.path.name}")


if __name__ == "__main__":
    Editor(sys.argv[1] if len(sys.argv) > 1 else DEFAULT).mainloop()
