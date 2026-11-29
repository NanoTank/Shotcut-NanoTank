# Copyright (C) 2026 NanoTank.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Write an offline overview and a paginated review gallery."""
from base64 import b64encode
from html import escape
import json

STYLE = """
<meta charset="utf-8"><meta name="viewport" content="width=device-width">
<style>
body{max-width:1100px;margin:auto;padding:1rem;font:16px system-ui;color:#182536}
a{color:#075c99}canvas{width:100%;height:255px;border:1px solid #a8b5bf}
table{border-collapse:collapse;width:100%}td,th{border-bottom:1px solid #ddd;text-align:left;padding:.4rem}
article{margin:1rem 0;border-left:4px solid #aaa;padding:.5rem 1rem;background:#f3f6f8}
article.visual{border-color:#008067}article.predicted{border-color:#906100}article.conflict{border-color:#bf2352}
figure{display:inline-block;margin:.3rem}img{max-width:100%;display:block}figcaption{font-size:.85rem}
</style>
"""
PAGE_SIZE = 40
COLORS = dict(visual="#008067", predicted="#946200", conflict="#bf2352", cut="#5949b9",
              ambiguous="#888888", likely="#668744")


def render(directory, summary, rows, thumbnails):
    relevant = [i for i, row in enumerate(rows) if row["classification"] in COLORS or
                row["possible_blend"] or row["timing"] not in {"nominal", "unknown"} or
                row["freeze"] and (i == 0 or not rows[i-1]["freeze"])]
    pages = {i: page // PAGE_SIZE + 1 for page, i in enumerate(relevant)}
    with (directory / "previews.pack").open("rb") as pack:
        for offset in range(0, len(relevant), PAGE_SIZE):
            page = offset // PAGE_SIZE + 1
            parts = [STYLE, "<title>Cadence frame review</title>",
                     '<p><a href="index.html">Overview</a> · ',
                     f"Page {page} / {(len(relevant) + PAGE_SIZE - 1) // PAGE_SIZE}"]
            if offset:
                parts.append(f' · <a href="review-{page-1}.html">Previous</a>')
            if offset + PAGE_SIZE < len(relevant):
                parts.append(f' · <a href="review-{page+1}.html">Next</a>')
            parts.append("</p>")
            for i in relevant[offset:offset + PAGE_SIZE]:
                r = rows[i]
                parts.append(f'<article id="f{i}" class="{r["classification"]}">'
                             f'<strong>Frame {i} · {r["timestamp"]} s · {r["classification"]}</strong>'
                             f'<p>{escape(r["reason"])}. Motion {r["motion"]} px · direction {r["direction"]}°'
                             f' · local difference {r["local_difference"]} · timing {r["timing"]}'
                             f' · blend residual {r["blend_residual"]} · cadence {r["section"]}</p>')
                for k in range(max(0, i - 1), min(len(rows), i + 2)):
                    start, length = thumbnails[k]
                    pack.seek(start)
                    data = b64encode(pack.read(length)).decode()
                    parts.append(f'<figure><img alt="Frame {k}" src="data:image/jpeg;base64,{data}">'
                                 f'<figcaption>Frame {k}</figcaption></figure>')
                parts.append("</article>")
            (directory / f"review-{page}.html").write_text("".join(parts), encoding="utf-8")
    data = [[r["frame"], r["timestamp"], r["motion"]] for r in rows]
    markers = [[i, pages[i], rows[i]["classification"]] for i in relevant]
    bands = [[s["start"], s["end"]] for s in summary["sections"]]
    table = "".join(
        f'<tr><td>{s["id"]}</td><td>{s["start"]}–{s["end"]}</td><td>{s["period"]}</td>'
        f'<td>{s["phases"]}</td><td>{s["evidence"]}</td><td>{s.get("estimated_original_fps", "—")}</td></tr>'
        for s in summary["sections"])
    plot = """
<canvas id="motion" width="1100" height="255" aria-label="Motion by source timestamp"></canvas>
<p><label>First frame <input id="first" type="number" min="0" value="0"></label>
<label>Last frame <input id="last" type="number" min="0"></label>
<span id="range"></span></p>
<p id="hover" aria-live="polite">Select a marker to review adjacent frames.</p>
<script>
const c = document.querySelector('canvas'), ctx = c.getContext('2d');
const first = document.querySelector('#first'), last = document.querySelector('#last');
last.value = frames.length - 1;
let plotted = [];
function draw() {
  const lo = Math.min(frames.length - 1, Math.max(0, Math.trunc(Number(first.value))));
  const hi = Math.min(frames.length - 1, Math.max(lo, Math.trunc(Number(last.value))));
  const time = frames[lo][1] !== null && frames[hi][1] > frames[lo][1];
  const start = time ? frames[lo][1] : lo, end = time ? frames[hi][1] : hi;
  const x = i => 16 + (c.width-32) * ((time ? frames[i][1] ?? start : i)-start) / Math.max(.00001,end-start);
  let peak = 1;
  for (let i=lo;i<=hi;i++) peak = Math.max(peak,frames[i][2]);
  document.querySelector('#range').textContent = time ?
    `${start.toFixed(3)}–${end.toFixed(3)} s · 0–${peak.toFixed(2)} analysis px/frame` :
    `Frames ${lo}–${hi} · 0–${peak.toFixed(2)} analysis px/frame`;
  ctx.clearRect(0,0,c.width,c.height);
  ctx.fillStyle = '#dbe9f5';
  for (const [a,b] of bands) if (b>=lo && a<=hi)
    ctx.fillRect(x(Math.max(lo,a)),0,Math.max(1,x(Math.min(hi,b))-x(Math.max(lo,a))),c.height);
  ctx.strokeStyle='#243f56';
  ctx.beginPath();
  for (let i=lo;i<=hi;i++) {
    const y=c.height-14-(c.height-36)*frames[i][2]/peak;
    if(i===lo) ctx.moveTo(x(i),y); else ctx.lineTo(x(i),y);
  }
  ctx.stroke();
  plotted = [];
  for(const [i,page,kind] of markers) if(i>=lo && i<=hi) {
    const mark=[x(i),page,i,kind];
    plotted.push(mark);
    ctx.fillStyle=colors[kind] || '#677889';
    ctx.fillRect(mark[0]-1,0,3,kind==='conflict'?23:14);
  }
}
function nearest(e) {
  const rect=c.getBoundingClientRect(), target=(e.clientX-rect.left)*c.width/rect.width;
  let best=null, d=8;
  for(const mark of plotted) if(Math.abs(target-mark[0])<d) {best=mark; d=Math.abs(target-mark[0]);}
  return best;
}
c.addEventListener('mousemove', e => {
  const m=nearest(e);
  if(m) document.querySelector('#hover').textContent=`Frame ${m[2]} · ${m[3]}`;
});
c.addEventListener('click', e => {const m=nearest(e); if(m) location.href=`review-${m[1]}.html#f${m[2]}`;});
first.addEventListener('input',draw); last.addEventListener('input',draw); draw();
</script>
"""
    legend = " · ".join(f'<span style="color:{value}">{label}</span>' for label, value in COLORS.items())
    gallery = '<a href="review-1.html">Frame gallery</a> · ' if relevant else ""
    scripts = f"<script>const frames={json.dumps(data)},markers={json.dumps(markers)},"
    scripts += f"bands={json.dumps(bands)},colors={json.dumps(COLORS)};</script>"
    html = (STYLE + '<title>Adaptive cadence</title><h1>Cadence analysis</h1>'
            f'<p>{escape(summary["source"])} · {summary["frames"]} source frames · {summary["source_rate"]} fps</p>'
            f'<p>{summary["visual"]} visually confirmed · {summary["predicted"]} predicted · {summary["conclusion"]}</p>'
            f'<p>{gallery}<a href="frames.csv">Frame metrics</a> · <a href="summary.json">Summary JSON</a></p>'
            f'<p>{legend} · blue bands show fitted cadence</p>' + scripts + plot +
            '<h2>Cadence sections</h2><table><tr><th>ID</th><th>Frames</th><th>Period</th><th>Phases</th>'
            '<th>Evidence</th><th>Estimated original fps</th></tr>' + table + '</table>')
    (directory / "index.html").write_text(html, encoding="utf-8")
