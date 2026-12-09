"""Builds a local HTML review page of every decor sprite: python tools/decor_review.py  ->  reference_assets/decor_review/index.html

Per tileset: every frame of the decor config on that tileset's ground, raw or grounded (the game's row-k grounding drawn in Python,
an approximation of DecorLayer.cpp), zoom, pink-fringe and floating badges, keep/drop and per-object grounding fields.
"Export" downloads decor_shadow_overrides.json; put it at reference_assets/decor_shadow_overrides.json and run decor_config.py.
"""
import json
import os
import sys

import cv2
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import decor_shadow_tool as tool  # noqa: E402

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
OUT = os.path.join(ROOT, "decor_review")
TILESETS = ["field", "dirt", "desert", "snow", "city"]
FIELDS = [("sink", "sink"), ("contact_scale", "contact opacity"), ("contact_lift", "contact offset"),
          ("cast_scale", "cast opacity"), ("cast_shift", "cast offset x"), ("cast_lift", "cast offset y")]


def pink_score(path):
    image = cv2.imread(path, cv2.IMREAD_UNCHANGED)
    if image is None or image.shape[2] != 4:
        return None
    alpha = image[..., 3]
    solid = cv2.erode((alpha > 200).astype(np.uint8), np.ones((3, 3), np.uint8)).astype(bool)
    edge = (alpha > 40) & ~solid
    if edge.sum() < 20 or solid.sum() < 20:
        return None
    b, g, r = (image[..., i].astype(np.int16) for i in range(3))
    pink = (r - g > 12) & (b - g > 4) & (b > r * 0.55)
    return round(float(pink[edge].mean()), 3), round(float(pink[solid].mean()), 3)


def seam_score(sprite, canvas, ground, sink):
    """Share of the sprite's lowest columns that have darkened ground right under them: low means a bright gap, the object floats."""
    h, w = sprite.shape[:2]
    margin = 120
    top = int(margin + h - h * sink) - h
    alpha = sprite[..., 3] > 128
    lum = lambda a: a[..., :3].astype(np.float32) @ np.array([0.299, 0.587, 0.114], np.float32)
    hits = total = 0
    for column in range(0, w, 3):
        rows = np.nonzero(alpha[:, column])[0]
        if rows.size == 0 or rows[-1] < h * 0.55:
            continue
        y = top + rows[-1] + 4
        x = margin + column
        if y >= canvas.shape[0] or x >= canvas.shape[1]:
            continue
        base = lum(ground[y:y + 1, x:x + 1])[0, 0]
        dark = (base - lum(canvas[y:y + 1, x:x + 1])[0, 0]) / max(base, 1.0)
        total += 1
        hits += dark > 0.08
    return round(hits / total, 2) if total else None


def main():
    os.makedirs(OUT, exist_ok=True)
    config = json.load(open(tool.CONFIG, encoding="utf-8"))["decor"]
    overrides = json.load(open(tool.OVERRIDES, encoding="utf-8")) if os.path.exists(tool.OVERRIDES) else {}
    dropped = set(overrides.get("_drop", []))
    data = {}
    pink_cache = {}
    for tileset in TILESETS:
        ground_path = os.path.join(tool.ART, "tilesets", tileset, "ground_1.png")
        ground = tool.load_rgba(ground_path)[..., :3]
        ground_copy = os.path.join(OUT, "ground_%s.png" % tileset)
        cv2.imwrite(ground_copy, cv2.cvtColor(ground, cv2.COLOR_RGB2BGR))
        grounding = config[tileset]["grounding"]
        cards = []
        for item in config[tileset]["items"]:
            frame = item["frame"]
            raw = tool.sprite_path(frame)
            if not os.path.exists(raw):
                continue
            size = cv2.imread(raw, cv2.IMREAD_UNCHANGED).shape
            card = {"frame": frame, "group": item["group"], "name": item.get("name", ""), "raw": os.path.relpath(raw, OUT).replace("\\", "/"),
                    "w": size[1], "h": size[0], "keep": frame not in dropped, "params": {key: item.get(key, 0) for key, _ in FIELDS}}
            if frame not in pink_cache:
                pink_cache[frame] = pink_score(raw)
            card["pink"] = pink_cache[frame]
            if item["group"] == "big":
                tool.PREVIEW_WIDTH = size[1]
                image = tool.render(frame, tileset, grounding, item, ground)
                flat = "g_%s_%s.png" % (tileset, frame.replace("/", "_"))
                image.save(os.path.join(OUT, flat))
                card["grounded"] = flat
                card["margin"] = 120
                sprite = tool.load_rgba(raw)
                canvas = np.asarray(image).astype(np.float32)
                base = cv2.resize(np.tile(ground, (4, 4, 1)), (canvas.shape[1], canvas.shape[0])).astype(np.float32)
                card["seam"] = seam_score(sprite, canvas, base, item.get("sink", 0.0))
                for suffix in ("_sh", "_sc"):
                    shadow = raw[:-4] + suffix + ".png"
                    if os.path.exists(shadow):
                        cards.append({"frame": frame + suffix, "group": "shadow", "name": item.get("name", ""), "raw": os.path.relpath(shadow, OUT).replace("\\", "/"),
                                      "w": size[1], "h": size[0], "keep": True, "params": {}, "pink": None})
            cards.append(card)
        data[tileset] = cards
    page = PAGE.replace("/*DATA*/", json.dumps({"tilesets": data, "fields": FIELDS, "overrides": overrides}))
    with open(os.path.join(OUT, "index.html"), "w", encoding="utf-8") as handle:
        handle.write(page)
    print("wrote", os.path.join(OUT, "index.html"))


PAGE = r"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Decor review</title>
<style>
:root{--ink:#121c24;--bench:#1a2832;--bench2:#223441;--line:#34495a;--paper:#e9edef;--mute:#93a6b3;--signal:#ffb52e;--pink:#ee4f8d;--ok:#79c98a;--zoom:1}
*{box-sizing:border-box}
html{background:var(--ink);color:var(--paper);font:15px/1.45 "Segoe UI",system-ui,sans-serif}
body{margin:0;display:grid;grid-template-columns:272px 1fr;min-height:100vh}
h1,h2,h3,.num{font-family:Bahnschrift,"Segoe UI Semibold","Arial Narrow",sans-serif;font-weight:600;letter-spacing:.01em}
aside{position:sticky;top:0;height:100vh;padding:24px 20px;background:var(--bench);border-right:1px solid var(--line);display:flex;flex-direction:column;gap:22px;overflow:auto}
aside h1{font-size:26px;margin:0;line-height:1.1}
aside p{margin:6px 0 0;color:var(--mute);font-size:13.5px}
fieldset{border:0;margin:0;padding:0;display:grid;gap:6px}
legend{color:var(--mute);font-size:13px;margin-bottom:6px;padding:0}
.seg{display:flex;border:1px solid var(--line);border-radius:3px;overflow:hidden}
.seg button{flex:1;background:none;color:var(--paper);border:0;padding:8px 6px;font:inherit;cursor:pointer;border-right:1px solid var(--line)}
.seg button:last-child{border-right:0}
.seg button[aria-pressed=true]{background:var(--signal);color:#1b1300;font-weight:600}
.tabs{display:grid;gap:4px}
.tabs button{display:flex;justify-content:space-between;align-items:center;background:none;color:var(--paper);border:1px solid transparent;border-left:3px solid var(--line);padding:9px 12px;font:inherit;cursor:pointer;text-align:left}
.tabs button[aria-pressed=true]{background:var(--bench2);border-left-color:var(--signal)}
.tabs .num{color:var(--mute);font-size:13px}
label.check{display:flex;gap:8px;align-items:center;cursor:pointer}
.export{margin-top:auto;background:var(--paper);color:var(--ink);border:0;padding:12px;font:inherit;font-weight:600;cursor:pointer;border-radius:3px}
.export:hover{background:#fff}
button:focus-visible,input:focus-visible,summary:focus-visible{outline:2px solid var(--signal);outline-offset:2px}
main{padding:28px 32px 80px;min-width:0}
main>header{display:flex;align-items:baseline;gap:18px;flex-wrap:wrap;margin-bottom:6px}
main h2{font-size:30px;margin:0}
.summary{color:var(--mute)}
section{margin-top:34px}
section h3{font-size:17px;margin:0 0 12px;padding-bottom:8px;border-bottom:1px solid var(--line);display:flex;gap:10px;align-items:baseline}
section h3 span{color:var(--mute);font-weight:400;font-size:14px;font-family:"Segoe UI",sans-serif}
.grid{display:flex;flex-wrap:wrap;gap:14px;align-items:flex-start}
.card{background:var(--bench);border:1px solid var(--line);width:max-content;max-width:100%}
.card.drop{opacity:.45}
.stage{display:grid;place-items:center;padding:10px;background-size:128px;overflow:hidden;image-rendering:auto}
.stage img{display:block;width:calc(var(--w) * .5px * var(--zoom));height:auto;max-width:none}
body.raw .stage img.g{display:none}
body:not(.raw) .stage img.r{display:none}
body:not(.raw) .stage.has-g img.r{display:none}
.stage.nog img.g{display:none}
body:not(.raw) .stage.nog img.r{display:block}
.cap{padding:8px 10px 10px;display:grid;gap:6px;min-width:160px}
.cap b{font-weight:600;font-size:14px}
.cap code{color:var(--mute);font-size:12px;word-break:break-all}
.badges{display:flex;gap:6px;flex-wrap:wrap}
.badge{font-size:12px;padding:2px 7px;border-radius:2px;border:1px solid var(--line);color:var(--mute)}
.badge.pink{background:var(--pink);border-color:var(--pink);color:#2a0215;font-weight:600}
.badge.float{background:var(--signal);border-color:var(--signal);color:#241700;font-weight:600}
.badge.ok{color:var(--ok);border-color:#2f5a3a}
details{border-top:1px solid var(--line);padding-top:6px}
summary{cursor:pointer;color:var(--mute);font-size:13px}
.fields{display:grid;grid-template-columns:1fr 76px;gap:4px 8px;margin-top:8px;align-items:center;font-size:13px}
.fields input{width:100%;background:var(--ink);color:var(--paper);border:1px solid var(--line);padding:3px 6px;font:inherit;border-radius:2px}
.empty{color:var(--mute);padding:40px 0}
@media (max-width:820px){body{grid-template-columns:1fr}aside{position:static;height:auto}}
@media (prefers-reduced-motion:no-preference){.card{transition:opacity .15s}}
</style></head>
<body class="">
<aside>
 <div><h1>Decor review</h1><p>Every decor sprite on its own ground. Grounded view draws the game's shadow settings.</p></div>
 <fieldset><legend>Tileset</legend><div class="tabs" id="tabs"></div></fieldset>
 <fieldset><legend>View</legend><div class="seg" id="mode"><button data-v="grounded" aria-pressed="true">Grounded</button><button data-v="raw" aria-pressed="false">Raw</button></div></fieldset>
 <fieldset><legend>Zoom</legend><div class="seg" id="zoom"><button data-v="1" aria-pressed="true">1x</button><button data-v="2" aria-pressed="false">2x</button><button data-v="4" aria-pressed="false">4x</button></div></fieldset>
 <fieldset><legend>Show</legend><label class="check"><input type="checkbox" id="flagged"> Only sprites with a flag</label></fieldset>
 <button class="export" id="export">Export decor_shadow_overrides.json</button>
</aside>
<main><header><h2 id="title"></h2><span class="summary" id="summary"></span></header><div id="content"></div></main>
<script>
const DATA=/*DATA*/;
const state={tileset:new URLSearchParams(location.search).get('t')||Object.keys(DATA.tilesets)[0],flagged:false};
const edits=JSON.parse(JSON.stringify(DATA.overrides||{}));
const drops=new Set(DATA.overrides._drop||[]);
const GROUPS=[["big","Big objects"],["ground","Ground details"],["feet","Wall-foot details"],["patch","Patches"],["prep","Prepared ground"],["shadow","Baked shadow frames"]];
const $=(s)=>document.querySelector(s);
const flagsOf=(c)=>{const f=[];if(c.pink&&c.pink[0]>0.12&&c.pink[1]<0.06)f.push(["pink","Pink rim "+c.pink[0].toFixed(2)]);if(c.seam!=null&&c.seam<0.6)f.push(["float","Floating, seam "+Math.round(c.seam*100)+"%"]);return f};
function render(){
  const cards=DATA.tilesets[state.tileset];
  $("#title").textContent=state.tileset[0].toUpperCase()+state.tileset.slice(1);
  const flaggedCount=cards.filter(c=>flagsOf(c).length).length;
  $("#summary").textContent=cards.length+" sprites, "+flaggedCount+" flagged, "+cards.filter(c=>drops.has(c.frame)).length+" marked drop";
  const root=$("#content");root.innerHTML="";
  let shown=0;
  for(const [group,label] of GROUPS){
    const list=cards.filter(c=>c.group===group&&(!state.flagged||flagsOf(c).length));
    if(!list.length)continue;shown+=list.length;
    const sec=document.createElement("section");sec.innerHTML=`<h3>${label}<span>${list.length}</span></h3><div class="grid"></div>`;
    const grid=sec.querySelector(".grid");
    for(const c of list)grid.appendChild(card(c));
    root.appendChild(sec);
  }
  if(!shown)root.innerHTML='<p class="empty">No sprite has a flag in this tileset. Switch off the flag filter to see all of them.</p>';
  document.querySelectorAll("#tabs button").forEach(b=>b.setAttribute("aria-pressed",b.dataset.v===state.tileset));
}
function card(c){
  const el=document.createElement("article");el.className="card"+(drops.has(c.frame)?" drop":"");
  const flags=flagsOf(c);
  const hasG=!!c.grounded;
  el.innerHTML=`<div class="stage ${hasG?"has-g":"nog"}" style="background-image:url(ground_${state.tileset}.png);--w:${c.w}">
   <img class="r" src="${c.raw}" alt="${c.frame}" style="--w:${c.w}">${hasG?`<img class="g" src="${c.grounded}" alt="${c.frame} grounded" style="--w:${c.w+240}">`:""}</div>
   <div class="cap"><b>${c.name||c.frame.split("/").pop()}</b><code>${c.frame}</code>
   <div class="badges">${flags.map(f=>`<span class="badge ${f[0]}">${f[1]}</span>`).join("")}${!flags.length&&(c.pink||c.seam!=null)?'<span class="badge ok">No flags</span>':""}</div>
   ${c.group!=="shadow"?`<label class="check"><input type="checkbox" class="keep" ${drops.has(c.frame)?"":"checked"}> Keep in game</label>`:""}
   ${c.group==="big"&&c.name?`<details><summary>Grounding for ${c.name}</summary><div class="fields">${DATA.fields.map(([k,l])=>`<label for="${k}-${c.frame}">${l}</label><input id="${k}-${c.frame}" type="number" step="0.01" data-k="${k}" value="${((edits[c.name]||{})[k]??c.params[k])}">`).join("")}</div></details>`:""}
   </div>`;
  const keep=el.querySelector(".keep");
  if(keep)keep.onchange=()=>{keep.checked?drops.delete(c.frame):drops.add(c.frame);el.classList.toggle("drop",!keep.checked);$("#summary").textContent=$("#summary").textContent.replace(/\d+ marked drop/,drops.size+" marked drop")};
  el.querySelectorAll(".fields input").forEach(i=>i.onchange=()=>{(edits[c.name]=edits[c.name]||Object.assign({},c.params))[i.dataset.k]=parseFloat(i.value)||0});
  return el;
}
function seg(id,fn){document.querySelectorAll(id+" button").forEach(b=>b.onclick=()=>{document.querySelectorAll(id+" button").forEach(x=>x.setAttribute("aria-pressed",x===b));fn(b.dataset.v)})}
seg("#mode",v=>document.body.classList.toggle("raw",v==="raw"));
seg("#zoom",v=>document.documentElement.style.setProperty("--zoom",v));
$("#flagged").onchange=e=>{state.flagged=e.target.checked;render()};
const tabs=$("#tabs");
for(const t of Object.keys(DATA.tilesets)){const b=document.createElement("button");b.dataset.v=t;b.innerHTML=`<span>${t}</span><span class="num">${DATA.tilesets[t].filter(c=>flagsOf(c).length).length} flagged</span>`;b.onclick=()=>{state.tileset=t;render()};tabs.appendChild(b)}
$("#export").onclick=()=>{const out=Object.assign({},edits);out._drop=[...drops].sort();const a=document.createElement("a");a.href=URL.createObjectURL(new Blob([JSON.stringify(out,null,"\t")],{type:"application/json"}));a.download="decor_shadow_overrides.json";a.click()};
render();
</script></body></html>
"""

if __name__ == "__main__":
    main()
