"""The demonstration video gallery (REQ-CHAT-20261206-011, RES-DEMO-015).

Writes dist/demo-videos/index.html: a page that plays every recorded demonstration video
(from dist/demo-videos/index.json, which tools/demo/record_videos.py writes), with its
description from demos/profiles/<id>.json, its thumbnail and its subtitles. A LumaForge
Demo Studio demonstration (lumaforge-<letter>-<id>; REQ-CHAT-20261207-003, RES-LUMA-040) has
no profile: its card is written from examples/lumaforge-demos/<id>/demo.json.

usage: python3 tools/demo/video_gallery.py <repository> <dist/demo-videos> [--voice <text>]
       python3 tools/demo/video_gallery.py <repository> <dist/demo-videos> --site <folder> --video-base <url> --repo-url <url>
         (the published gallery: index.html in <folder> plays the videos from <url>/<id>.mp4 -
          a release's assets - with the thumbnails and the subtitles, SubRip and WebVTT, copied
          into <folder>; docs/demos/DEMO_VIDEOS.md, "Published copies")
"""
import json
import re
import shutil
import subprocess
import sys
from datetime import datetime, timezone
from html import escape
from pathlib import Path

repo = Path(sys.argv[1])
out_dir = Path(sys.argv[2])
opts = dict(zip(sys.argv[3::2], sys.argv[4::2]))
site = Path(opts["--site"]) if "--site" in opts else None
video_base = opts.get("--video-base", "").rstrip("/")
repo_url = opts.get("--repo-url", "").rstrip("/")
VOICE = opts.get("--voice", "The voice is synthetic")
index = json.loads((out_dir / "index.json").read_text())["videos"]


def place(v):
    """A to W first, then the Sculpting Light flagship, then Optics A to H (REQ-CHAT-20261206-009),
    then LumaForge A to I (REQ-CHAT-20261207-003)."""
    name = v["name"]
    return (3 if name.startswith("LumaForge ") else 2 if name.startswith("Optics ") else 1 if ". " not in name else 0, name)


index.sort(key=place)


def badge(name):
    """The card's badge and title: "K" for "K. Architected Matter", "OA" for "Optics A. ...", "LA" for
    "LumaForge A. ...", and the initials of the part before the colon for a demonstration named in full
    ("SL", "Sculpting Light: Eight ...")."""
    head, dot, title = name.partition(". ")
    if not dot:
        return "".join(w[0] for w in name.split(":")[0].split()).upper(), name
    for family in ("Optics ", "LumaForge "):
        if head.startswith(family):
            return family[0] + head[len(family):], title
    return head, title


def definition(v):
    """What the page says about a demonstration, and the file that defines it (from the repository's
    root): a Resonant demonstration's profile, or a LumaForge Demo Studio demonstration's definition
    (its objective as the description, its stated limitations)."""
    profile = repo / "demos" / "profiles" / f"{v['id']}.json"
    luma = re.fullmatch(r"lumaforge-[a-z]-(.+)", v["id"])
    if profile.is_file() or not luma:
        return json.loads(profile.read_text()), f"demos/profiles/{v['id']}.json"
    file = f"examples/lumaforge-demos/{luma.group(1)}/demo.json"
    demo = json.loads((repo / file).read_text())
    return {"domain": "diffractive", "description": demo.get("objective", ""), "objective": demo.get("explanation", ""),
            "audience": "", "limitations": demo.get("limitations") or []}, file
if site:
    for sub in ("thumbs", "subtitles"):
        (site / sub).mkdir(parents=True, exist_ok=True)


def vtt(srt_text):
    """SubRip to WebVTT: a header, and full stops for the commas in the times."""
    return "WEBVTT\n\n" + re.sub(r"(\d\d:\d\d:\d\d),(\d\d\d)", r"\1.\2", srt_text.replace("\r", ""))

# The commit checked out in the recording checkout when each run started (its reflog).
moves = []
reflog = subprocess.run(["git", "-C", str(repo), "reflog", "--date=unix", "--format=%h %gd"],
                        capture_output=True, text=True, check=False)
for line in (reflog.stdout.splitlines() if reflog.returncode == 0 else []):  # no checkout: no commits named
    h, d = line.split()
    moves.append((int(d[d.index("{") + 1:-1]), h))
moves.sort()


def commit_at(run):
    start = datetime.strptime(run.rsplit("-", 1)[1], "%Y%m%dT%H%M%SZ").replace(tzinfo=timezone.utc).timestamp()
    before = [h for t, h in moves if t <= start]
    return before[-1] if before else ""


def length(s):
    m, s = divmod(round(s), 60)
    return f"{m}:{s:02d}"


def length_words(s):
    m, s = divmod(round(s), 60)
    return f"{m} min {s:02d} s" if m else f"{s} s"


DOMAINS = {
    "cross-domain": "Cross-domain", "acoustic": "Acoustics", "mechanical": "Mechanics",
    "electromagnetic": "Electromagnetics", "optimization": "Optimization", "experimental": "Experiment",
    "automation": "Automation", "materials": "Materials", "optical": "Optics", "diffractive": "Diffractive optics",
}

cards = []
domains = {}
recorded = [v for v in index if v["status"] == "recorded"]
for v in index:
    profile, defined_in = definition(v)
    letter, title = badge(v["name"])
    domain = profile.get("domain", "")
    domains[domain] = domains.get(domain, 0) + 1
    run = v.get("run", "")  # a demonstration that was not recorded may have no run
    pkg = f"{run}/package"
    partial = profile.get("status") == "partial"
    limits = profile.get("limitations") or []
    search = " ".join([v["name"], profile.get("description", ""), profile.get("audience", ""),
                       domain, profile.get("objective", "")]).lower()
    if v["status"] != "recorded":
        cards.append(f'<article class="card missing"><h2>{escape(v["name"])}</h2><p>{escape(v["status"])}</p></article>')
        continue
    recorded_at = v["recordedAt"][:16].replace("T", " ")
    video, poster, srt, track = v["video"], f"{pkg}/thumbnail.png", f"{run}/narration.srt", ""
    if site:
        shutil.copyfile(out_dir / pkg / "thumbnail.png", site / "thumbs" / f"{v['id']}.png")
        shutil.copyfile(out_dir / run / "narration.srt", site / "subtitles" / f"{v['id']}.srt")
        (site / "subtitles" / f"{v['id']}.vtt").write_text(vtt((out_dir / run / "narration.srt").read_text(encoding="utf-8")), encoding="utf-8")
        video, poster, srt = f"{video_base}/{v['id']}.mp4", f"thumbs/{v['id']}.png", f"subtitles/{v['id']}.srt"
        track = f"subtitles/{v['id']}.vtt"
    limit_items = "".join(f"<li>{escape(x)}</li>" for x in limits)
    # The package files a Resonant recording has; a LumaForge recording has its run's record instead.
    packaged = (out_dir / pkg / "results.md").is_file()
    audience = profile.get("audience", "")
    cards.append(f"""
<article class="card" id="{escape(v['id'])}" data-domain="{escape(domain)}" data-search="{escape(search)}"
         data-video="{escape(video)}" data-poster="{escape(poster)}" data-track="{escape(track)}"
         data-title="{escape(v['name'])}" data-desc="{escape(profile.get('description', ''))}">
  <button class="thumb" type="button" aria-label="Play {escape(v['name'])}">
    <img src="{escape(poster)}" alt="" loading="lazy" width="640" height="360">
    <span class="play" aria-hidden="true"></span>
    <span class="dur">{length(float(v['seconds']))}</span>
  </button>
  <div class="body">
    <div class="meta"><span class="letter">{escape(letter)}</span>
      <span class="chip">{escape(DOMAINS.get(domain, domain))}</span>
      {'<span class="chip warn" title="This demonstration is partial">Partial</span>' if partial else ''}</div>
    <h2><a href="{escape(video)}">{escape(title)}</a></h2>
    <p class="desc">{escape(profile.get('description', ''))}</p>
    {f'<p class="aud"><span>For</span> {escape(audience)}</p>' if audience else ''}
    {f'<details><summary>Limits</summary><ul>{limit_items}</ul></details>' if limits else ''}
  </div>
  <footer>
    <a class="primary" href="{escape(video)}" data-play>Play</a>
    <a href="{escape(video)}" download>MP4 · {int(v['bytes']) / 1e6:.1f} MB</a>
    <a href="{escape(srt)}">Subtitles</a>
    {f'<a href="{escape(pkg)}/results.md">Results</a>' if packaged and not site else ''}
    {f'<a href="{escape(pkg)}/presenter-notes.md">Notes</a>' if packaged and not site else ''}
    {f'<a href="{escape(pkg)}/REPRODUCE.md">Reproduce</a>' if packaged and not site else ''}
    {'' if packaged or site else f'<a href="{escape(run)}/run-manifest.json">Run record</a>'}
    {f'<a href="{repo_url}/blob/master/{escape(defined_in)}">Definition</a>' if site and repo_url else ''}
    <span class="rec" title="Recorded (UTC) · commit · SHA-256 of the video">{recorded_at} UTC · <code>{commit_at(run)}</code> · <code>{v['sha256'][:12]}</code></span>
  </footer>
</article>""")

total_s = sum(float(v["seconds"]) for v in recorded)
total_b = sum(int(v["bytes"]) for v in recorded)
filters = '<button type="button" class="f on" data-f="">All <b>{}</b></button>'.format(len(index)) + "".join(
    f'<button type="button" class="f" data-f="{escape(d)}">{escape(DOMAINS.get(d, d))} <b>{n}</b></button>'
    for d, n in sorted(domains.items(), key=lambda x: -x[1]))
generated = datetime.now(timezone.utc).strftime("%Y-%m-%d %H:%M")
lumaforge = (" The LumaForge demonstrations (computational optical design, diffractive engineering and microfabrication)"
             " are recorded by LumaForge from its Demo Studio: each one computes its result in the recording and checks it"
             " against an independent reference.") if "diffractive" in domains else ""

page = f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Resonant demonstration videos</title>
<style>
:root {{
  --bg: #f6f7f9; --panel: #ffffff; --ink: #16181d; --muted: #5b6270; --line: #e2e5ea;
  --accent: #2257d6; --accent-ink: #ffffff; --chip: #eef1f6; --warn: #8a4b00; --warn-bg: #fff1dc;
  --shadow: 0 1px 2px rgba(16,24,40,.06), 0 1px 3px rgba(16,24,40,.08);
}}
@media (prefers-color-scheme: dark) {{
  :root {{ --bg: #0f1115; --panel: #171a21; --ink: #e8eaef; --muted: #9aa3b2; --line: #272b35;
    --accent: #6f9bff; --accent-ink: #0b1020; --chip: #232733; --warn: #ffc074; --warn-bg: #3a2a12;
    --shadow: none; }}
}}
* {{ box-sizing: border-box; }}
body {{ margin: 0; background: var(--bg); color: var(--ink);
  font: 15px/1.5 system-ui, -apple-system, "Segoe UI", Roboto, Ubuntu, sans-serif; }}
header.top {{ max-width: 1440px; margin: 0 auto; padding: 32px 24px 8px; }}
h1 {{ margin: 0 0 6px; font-size: 28px; letter-spacing: -.01em; }}
.lede {{ margin: 0; color: var(--muted); max-width: 900px; }}
.stats {{ display: flex; flex-wrap: wrap; gap: 8px 28px; margin: 18px 0 0; padding: 0; list-style: none; }}
.stats li {{ color: var(--muted); font-size: 13px; }}
.stats b {{ display: block; color: var(--ink); font-size: 20px; font-variant-numeric: tabular-nums; }}
.bar {{ position: sticky; top: 0; z-index: 5; background: color-mix(in srgb, var(--bg) 92%, transparent);
  backdrop-filter: blur(6px); border-bottom: 1px solid var(--line); }}
.bar .in {{ max-width: 1440px; margin: 0 auto; padding: 12px 24px; display: flex; flex-wrap: wrap; gap: 8px; align-items: center; }}
.bar input {{ flex: 1 1 220px; max-width: 320px; padding: 7px 10px; border: 1px solid var(--line); border-radius: 8px;
  background: var(--panel); color: var(--ink); font: inherit; }}
.f {{ border: 1px solid var(--line); background: var(--panel); color: var(--ink); border-radius: 999px;
  padding: 5px 12px; font: inherit; font-size: 13px; cursor: pointer; }}
.f b {{ color: var(--muted); font-weight: 500; margin-left: 2px; }}
.f.on {{ background: var(--accent); border-color: var(--accent); color: var(--accent-ink); }}
.f.on b {{ color: inherit; opacity: .8; }}
main {{ max-width: 1440px; margin: 0 auto; padding: 20px 24px 48px;
  display: grid; grid-template-columns: repeat(auto-fill, minmax(340px, 1fr)); gap: 20px; }}
.card {{ display: flex; flex-direction: column; background: var(--panel); border: 1px solid var(--line);
  border-radius: 12px; overflow: hidden; box-shadow: var(--shadow); }}
.card[hidden] {{ display: none; }}
.thumb {{ position: relative; display: block; padding: 0; border: 0; cursor: pointer; background: #000; aspect-ratio: 16 / 9; }}
.thumb img {{ display: block; width: 100%; height: 100%; object-fit: cover; transition: opacity .15s; }}
.thumb:hover img, .thumb:focus-visible img {{ opacity: .82; }}
.play {{ position: absolute; inset: 50% auto auto 50%; width: 56px; height: 56px; margin: -28px 0 0 -28px;
  border-radius: 50%; background: rgba(0,0,0,.55); }}
.play::after {{ content: ""; position: absolute; left: 22px; top: 17px; border-style: solid;
  border-width: 11px 0 11px 17px; border-color: transparent transparent transparent #fff; }}
.dur {{ position: absolute; right: 8px; bottom: 8px; background: rgba(0,0,0,.72); color: #fff;
  font-size: 12px; padding: 1px 6px; border-radius: 4px; font-variant-numeric: tabular-nums; }}
.body {{ padding: 14px 16px 4px; flex: 1; }}
.meta {{ display: flex; gap: 6px; align-items: center; }}
.letter {{ display: inline-grid; place-items: center; min-width: 24px; height: 24px; padding: 0 5px; border-radius: 6px;
  background: var(--ink); color: var(--panel); font-weight: 700; font-size: 13px; }}
.chip {{ font-size: 12px; background: var(--chip); color: var(--muted); padding: 2px 8px; border-radius: 999px; }}
.chip.warn {{ background: var(--warn-bg); color: var(--warn); }}
.card h2 {{ margin: 10px 0 6px; font-size: 17px; line-height: 1.3; }}
.card h2 a {{ color: inherit; text-decoration: none; }}
.card h2 a:hover {{ text-decoration: underline; }}
.desc {{ margin: 0 0 8px; }}
.aud {{ margin: 0 0 8px; color: var(--muted); font-size: 13px; }}
.aud span {{ font-weight: 600; }}
details {{ font-size: 13px; color: var(--muted); margin-bottom: 8px; }}
summary {{ cursor: pointer; }}
details ul {{ margin: 6px 0 0; padding-left: 18px; }}
.card footer {{ display: flex; flex-wrap: wrap; gap: 6px 12px; align-items: center; padding: 10px 16px 14px;
  border-top: 1px solid var(--line); font-size: 13px; }}
.card footer a {{ color: var(--accent); text-decoration: none; }}
.card footer a:hover {{ text-decoration: underline; }}
.card footer a.primary {{ background: var(--accent); color: var(--accent-ink); padding: 4px 14px; border-radius: 6px; font-weight: 600; }}
.card footer a.primary:hover {{ text-decoration: none; filter: brightness(1.08); }}
.rec {{ flex-basis: 100%; color: var(--muted); font-size: 12px; }}
code {{ font: 12px ui-monospace, "SF Mono", Menlo, Consolas, monospace; }}
.empty {{ grid-column: 1 / -1; color: var(--muted); text-align: center; padding: 40px; }}
dialog {{ width: min(1280px, 96vw, calc((100vh - 200px) * 16 / 9)); max-height: 98vh; padding: 0; border: 0; border-radius: 12px; background: var(--panel); color: var(--ink); }}
dialog::backdrop {{ background: rgba(5,8,14,.78); }}
dialog video {{ display: block; width: 100%; aspect-ratio: 16 / 9; background: #000; }}
dialog .info {{ display: flex; gap: 16px; align-items: flex-start; padding: 14px 18px 16px; }}
dialog .info > div:first-child {{ flex: 1; min-width: 0; }}
dialog .info .nav {{ flex: none; }}
dialog h3 {{ margin: 0 0 4px; font-size: 18px; }}
dialog p {{ margin: 0; color: var(--muted); display: -webkit-box; -webkit-line-clamp: 3; -webkit-box-orient: vertical; overflow: hidden; }}
dialog .nav {{ display: flex; gap: 6px; }}
dialog .nav button {{ border: 1px solid var(--line); background: var(--panel); color: var(--ink); border-radius: 8px;
  padding: 6px 12px; font: inherit; cursor: pointer; white-space: nowrap; }}
.foot {{ max-width: 1440px; margin: 0 auto; padding: 0 24px 40px; color: var(--muted); font-size: 13px; }}
.foot a {{ color: var(--accent); }}
</style>
</head>
<body>
<header class="top">
  <h1>Resonant demonstration videos</h1>
  <p class="lede">Every bundled demonstration, recorded as a narrated video by the application's own recorder.
  Each one opens a real project, runs its calculations in the recording and says what it shows.{lumaforge} Select a picture to play it here,
  or {'download the MP4 and its subtitles' if site else 'open the MP4 and its package files'}.</p>
  <ul class="stats">
    <li><b>{len(recorded)} of {len(index)}</b>demonstrations recorded</li>
    <li><b>{length_words(total_s)}</b>of video</li>
    <li><b>{total_b / 1e6:.0f} MB</b>in all</li>
    <li><b>1920 × 1080</b>H.264, 30 fps, AAC narration</li>
  </ul>
</header>
<div class="bar"><div class="in">
  <input type="search" id="q" placeholder="Search demonstrations…" aria-label="Search demonstrations">
  {filters}
</div></div>
<main id="grid">
{''.join(cards)}
<p class="empty" id="none" hidden>No demonstration matches.</p>
</main>
<p class="foot">Generated {generated} UTC from <code>index.json</code> and the demonstration profiles in
<code>demos/profiles/</code>. {escape(VOICE)}; the narration is also on screen and in the subtitles. Each video was checked by the application
(codec, size, rate, length, sound) and watched against its narration. Commit = the commit checked out when the recording
started. Details: <a href="{(repo_url + '/blob/master/docs/demos/DEMO_VIDEOS.md') if site else '../../docs/demos/DEMO_VIDEOS.md'}">docs/demos/DEMO_VIDEOS.md</a>{'' if site else ' · <a href="INDEX.md">INDEX.md</a>'}{f' · <a href="{repo_url}">Resonant on GitHub</a>' if site and repo_url else ''}.</p>

<dialog id="player" aria-labelledby="ptitle">
  <video id="pvideo" controls preload="metadata"></video>
  <div class="info">
    <div><h3 id="ptitle"></h3><p id="pdesc"></p></div>
    <div class="nav">
      <button type="button" id="prev" aria-label="Previous demonstration">‹ Prev</button>
      <button type="button" id="next" aria-label="Next demonstration">Next ›</button>
      <button type="button" id="close" aria-label="Close">Close</button>
    </div>
  </div>
</dialog>

<script>
const cards = [...document.querySelectorAll('.card[data-video]')];
const dlg = document.getElementById('player'), vid = document.getElementById('pvideo');
let current = -1;
function visible() {{ return cards.filter(c => !c.hidden); }}
function open(card) {{
  current = cards.indexOf(card);
  vid.poster = card.dataset.poster; vid.src = card.dataset.video;
  vid.querySelectorAll('track').forEach(t => t.remove());
  if (card.dataset.track) {{ const t = document.createElement('track'); t.kind = 'subtitles'; t.label = 'English';
    t.srclang = 'en'; t.src = card.dataset.track; vid.appendChild(t); }}
  document.getElementById('ptitle').textContent = card.dataset.title;
  document.getElementById('pdesc').textContent = card.dataset.desc;
  if (!dlg.open) dlg.showModal();
  history.replaceState(null, '', '#' + card.id);
  vid.play().catch(() => {{}});
}}
function step(d) {{
  const v = visible(); if (!v.length) return;
  let i = v.indexOf(cards[current]); i = (i + d + v.length) % v.length; open(v[i]);
}}
function close() {{ dlg.close(); }}
dlg.addEventListener('close', () => {{ vid.pause(); vid.removeAttribute('src'); vid.load();
  history.replaceState(null, '', location.pathname); }});
dlg.addEventListener('click', e => {{ if (e.target === dlg) close(); }});
document.getElementById('close').onclick = close;
document.getElementById('prev').onclick = () => step(-1);
document.getElementById('next').onclick = () => step(1);
cards.forEach(c => {{
  c.querySelector('.thumb').onclick = () => open(c);
  c.querySelector('[data-play]').onclick = e => {{ e.preventDefault(); open(c); }};
}});
let domain = '';
const q = document.getElementById('q');
function filter() {{
  const t = q.value.trim().toLowerCase();
  let n = 0;
  cards.forEach(c => {{
    const ok = (!domain || c.dataset.domain === domain) && (!t || c.dataset.search.includes(t));
    c.hidden = !ok; if (ok) n++;
  }});
  document.getElementById('none').hidden = n > 0;
}}
q.addEventListener('input', filter);
document.querySelectorAll('.f').forEach(b => b.onclick = () => {{
  document.querySelectorAll('.f').forEach(x => x.classList.toggle('on', x === b));
  domain = b.dataset.f; filter();
}});
const start = location.hash && document.getElementById(location.hash.slice(1));
if (start && cards.includes(start)) open(start);
</script>
</body>
</html>
"""
target = (site or out_dir) / "index.html"
target.write_text(page)
print(f"{target}: {len(cards)} demonstrations, {len(recorded)} recorded, {length_words(total_s)}, {total_b / 1e6:.0f} MB")
