#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Retained Phase 2B visual examples, derived from the accepted moving gallery."""
import argparse,hashlib,json,os,sys
from pathlib import Path
from workspace import Workspace
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--reference',required=True,type=Path);p.add_argument('--bundle',type=Path);p.add_argument('--worker',type=Path);a=p.parse_args()
w=Workspace('framerepair','gallery2b',manual=True);work=w.path;r=(a.bundle or ROOT/'.local-sdk/runtime/Shotcut.app').resolve();env=dict(os.environ,LD_LIBRARY_PATH=str(r/'lib'));ff=r/'bin/ffmpeg';fp=r/'bin/ffprobe';worker=(a.worker or ROOT/'extensions/cleanup/framerepair_worker.py').resolve()
def run(args):return w.run(list(map(str,args)),env=env,capture_output=True,check=True,timeout=240)
def execute(cmd,source,extra=()):
 result=w.run(list(map(str,[sys.executable,worker,cmd,'--input',source,'--cache',work/'cache','--ffmpeg',ff,'--ffprobe',fp,'--libdir',r/'lib',*extra])),capture_output=True,timeout=240)
 events=[json.loads(l) for l in result.stdout.splitlines()];assert result.returncode==0,events
 return events[-1]['result']
reference=work/'reference.yuv'
run([ff,'-v','error','-n','-i',a.reference.resolve(),'-map','0:v:0','-frames:v','120','-pix_fmt','yuv420p','-threads','1','-f','rawvideo',reference])
size=640*360*3//2;assert reference.stat().st_size==size*120
cases=[('01_einzelne_unregelmaessige',[i if i not in (11,22,39,51,70,97) else i-1 for i in range(120)]),
       ('02_wechselnde_kadenzen',[i//2 if i<40 else 20+(i-40)//5*4+min((i-40)%5,3) if i<80 else i-28 for i in range(120)]),
       ('03_standbild_und_bewegung',[i if i<40 else 40 if i<70 else i-29 for i in range(120)])]
manifest=[]
for name,ids in cases:
 folder=work/name;folder.mkdir();raw=folder/'input.yuv'
 with reference.open('rb') as src,raw.open('wb') as dest:
  for i in ids:src.seek(i*size);dest.write(src.read(size))
 source=folder/'01_original.mp4'
 run([ff,'-v','error','-n','-f','rawvideo','-pixel_format','yuv420p','-video_size','640x360','-framerate','30','-i',raw,
      '-i',a.reference.resolve(),'-map','0:v','-map','1:a','-t','4','-c:v','libx264','-crf','0','-preset','veryfast','-tune','zerolatency','-bf','0','-threads','1','-c:a','aac','-b:a','128k',source])
 report=execute('inspect',source);assert report['timeline_eligible'],report['timeline_blockers']
 # Confirm short exact duplicates independently; preserve long stills by intent.
 removed=[i for i in range(1,119) if ids[i]==ids[i-1] and not (name.startswith('03') and 40<=i<70)]
 plan=folder/'03_entscheidungen.json';plan.write_text(json.dumps(dict(source_sha256=report['source_sha256'],accept_suggestion=False,decisions={str(i):'drop' for i in removed}),indent=2))
 result=None
 if removed:
  output=folder/'02_repariert.mp4';result=execute('vfr-repair',source,['--plan',plan,'--output',output])
  for path,chosen in [(source,list(range(120))),(output,result['plan']['kept'])]:
   decoded=folder/'verify.yuv';run([ff,'-v','error','-y','-i',path,'-map','0:v','-pix_fmt','yuv420p','-fps_mode','passthrough','-threads','1','-f','rawvideo',decoded])
   with decoded.open('rb') as actual,reference.open('rb') as ref:
    for i in chosen:ref.seek(ids[i]*size);assert actual.read(size)==ref.read(size),'Independent native moving-frame oracle'
    assert not actual.read(1)
   decoded.unlink()
  view=execute('frame-view',source,['--plan',plan,'--frame',str(removed[0]),'--height','540'])
  import shutil
  shutil.copy2(view['original'],folder/'04_originalbild.png');shutil.copy2(view['proposed'],folder/'05_variantenbild.png')
 else:output=None
 (folder/'analyse.json').write_text(json.dumps(report,ensure_ascii=False,indent=2))
 (folder/'soll.json').write_text(json.dumps(dict(source_ids=ids,removed=removed,kept=[i for i in range(120) if i not in removed],
      temporal_expectation='Original-PTS i/30 s; entnommene identische Bilder verlängern die vorherige Haltezeit. Gesamtdauer 4 s. Standbildabsicht bleibt unentscheidbar.'),ensure_ascii=False,indent=2))
 manifest.append(dict(case=name,source=str(source),output=str(output) if output else None,removed=removed,reference_frame_ids=ids))
 raw.unlink()
reference.unlink()
(work/'result.json').write_text(json.dumps(dict(reference=str(a.reference.resolve()),reference_sha256=hashlib.sha256(a.reference.read_bytes()).hexdigest(),examples=manifest),indent=2))
(work/'README.md').write_text('''# FrameRepair Phase 2B – Sichtabnahme

Alle Originale: 640×360, 30 fps, 4 Sekunden, H.264 verlustfrei + AAC. Bewegungszähler, rollender Ball und sekundengenaue Bild-/Tonmarken stammen aus der abgenommenen Galerie.

- `01_einzelne_unregelmaessige`: kurze Wiederholungen an sechs bekannten Positionen.
- `02_wechselnde_kadenzen`: zunächst jedes zweite Bild, dann eines je fünf, anschließend volle Bewegung.
- `03_standbild_und_bewegung`: bewusst gehaltenes Bild in der Mitte. Keine Entfernung vorgeschrieben.

In Shotcut Original wählen → NanoTank Cleanup → FrameRepair → Bildfolge analysieren → Frame-Inspektor. Abschnitte anspringen, vor/zurück schalten. Bei einer Wiederholung verschwindet im Entwurf die zweite gleiche Bild-ID. „Einzelbildvergleich berechnen“ zeigt Original und Variante am selben Originalzeitpunkt. Entscheidungen bestätigen/ablehnen, rückgängig machen oder verwerfen. „Entscheidungen prüfen“ vor der Ausgabe verwenden.

`03_entscheidungen.json` dokumentiert die bestätigten Entscheidungen dieses Prüflaufs; `soll.json` enthält unabhängige ursprüngliche Bewegungsbild-IDs und Sollpositionen. `02_repariert.mp4.frames.jsonl` weist jede behaltene Position samt Original-PTS und Haltezeit nach. Originaldateien bleiben unverändert.

VFR beseitigt redundante codierte Bilder und erhält die vorhandene sichtbare Bewegung. Es glättet keine fehlenden Bewegungsschritte. Gleiche Bilder können beabsichtigt sein. Bei erneutem CFR-Export aus Shotcut können wieder Wiederholungen entstehen.
''')
checks={str(path.relative_to(work)):hashlib.sha256(path.read_bytes()).hexdigest() for folder in [work/c[0] for c in cases] for path in folder.iterdir() if path.is_file()}
(work/'SHA256SUMS.json').write_text(json.dumps(checks,indent=2))
print(json.dumps(dict(work=str(work),examples=3),indent=2));w.success()
