#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Conservative original-frame cadence analysis and verified FFV1/PCM repair.

No mpdecimate. Native decoded-frame hashes, full-raster motion measurements,
exact Fraction arithmetic, explicit mapping and independent output verification.
"""
import argparse
import contextlib
from fractions import Fraction as F
import hashlib
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import tempfile
import time
import uuid

VERSION = 1
MAX_FRAMES = 100000
CHILD = None

def event(**data):
    print(json.dumps(data, ensure_ascii=False), flush=True)

def stop(*_):
    raise InterruptedError('Abgebrochen')

def digest(path):
    h = hashlib.sha256()
    with open(path, 'rb') as file:
        for block in iter(lambda: file.read(1024*1024), b''):
            h.update(block)
    return h.hexdigest()

def atomic_json(path, data):
    path = Path(path)
    tmp = path.with_name(path.name+'.'+uuid.uuid4().hex+'.tmp')
    try:
        tmp.write_text(json.dumps(data, ensure_ascii=False, indent=2)+'\n')
        os.replace(tmp, path)
    finally:
        tmp.unlink(missing_ok=True)

def run(args, env, log, stdout=None):
    global CHILD
    args=list(map(str,args))
    args=[args[0],'-protocol_whitelist','file,pipe',*args[1:]]
    if '-i' in args:args=[args[0],'-threads','2','-filter_threads','1',*args[1:]]
    with open(log, 'ab') as errors:
        CHILD = subprocess.Popen(list(map(str,args)), env=env, stdin=subprocess.DEVNULL,
                                 stdout=stdout if stdout is not None else subprocess.DEVNULL, stderr=errors)
        try:
            while CHILD.poll() is None:
                time.sleep(.05)
            if CHILD.returncode:
                raise RuntimeError('Medienwerkzeug fehlgeschlagen: '+Path(log).read_text(errors='replace')[-3000:])
        finally:
            if CHILD.poll() is None:
                CHILD.terminate()
                try: CHILD.wait(timeout=2)
                except subprocess.TimeoutExpired: CHILD.kill(); CHILD.wait()
            CHILD = None

def probe(path, a, work):
    target = work/'probe.json'
    with target.open('wb') as out:
        run([a.ffprobe,'-v','error','-show_streams','-show_format','-of','json',path],a.env,work/'tools.log',out)
    return json.loads(target.read_text())

def hashes(path, stream, pix_fmt, a, work, name):
    target=work/(name+'.framehash')
    with target.open('wb') as out:
        run([a.ffmpeg,'-v','error','-i',path,'-map',f'0:{stream}','-an','-sn','-dn',
             '-frames:v',str(MAX_FRAMES+1),'-c:v','rawvideo','-pix_fmt',pix_fmt,'-fps_mode','passthrough','-threads','1',
             '-f','framehash','-hash','sha256','-'],a.env,work/'tools.log',out)
    tick = None; frames=[]
    for line in target.open():
        if line.startswith('#tb 0:'): tick=F(line.split(':',1)[1].strip())
        if not line or line.startswith('#'): continue
        fields=[v.strip() for v in line.split(',')]
        if len(fields)!=6 or tick is None: raise RuntimeError('Ungültiger Framehashbericht')
        frames.append(dict(index=len(frames),pts=str(int(fields[2])*tick),duration=str(int(fields[3])*tick),sha256=fields[5]))
        if len(frames)>MAX_FRAMES:raise RuntimeError('Phase 2A untersucht höchstens 100000 Frames pro Clip; bitte kürzeren Originalclip verwenden.')
    if not frames: raise RuntimeError('Keine decodierten Videobilder')
    return frames

def motion(path, stream, a, work):
    target=work/'motion.txt'
    # Full original raster; 8-bit YUV is used only for similarity indicators.
    # Exact identity is determined independently in the original decoded format.
    filters='format=yuv444p,signalstats,scdet,metadata=mode=print:file=motion.txt'
    previous=os.getcwd()
    try:
        os.chdir(work)
        run([a.ffmpeg,'-v','error','-i',path,'-map',f'0:{stream}','-an','-sn','-dn','-vf',filters,
             '-fps_mode','passthrough','-f','null','-'],a.env,work/'tools.log')
    finally: os.chdir(previous)
    result=[]
    for line in target.open():
        line=line.rstrip('\n')
        if line.startswith('frame:'): result.append({})
        elif '=' in line and result:
            key,value=line.split('=',1)
            if key in ('lavfi.signalstats.YDIF','lavfi.signalstats.UDIF','lavfi.signalstats.VDIF','lavfi.scd.score'):
                result[-1][key]=float(value)
    return result

def analyze(a, work):
    source=Path(a.input).resolve(strict=True)
    identity=digest(source)
    event(progress=5,status='Originalframes vollständig decodieren und hashen…')
    info=probe(source,a,work)
    if not set(info.get('format',{}).get('format_name','').split(',')) & {'matroska','webm','avi','nut','mov','mp4'}:
        raise RuntimeError('Phase 2A repariert nur eigenständige MKV/WebM-, AVI-, NUT- und MOV/MP4-Dateien; keine Wiedergabelisten oder externen Medienreferenzen.')
    videos=[s for s in info['streams'] if s['codec_type']=='video' and not s.get('disposition',{}).get('attached_pic')]
    video=next((s for s in videos if s['index']==a.stream),None)
    if video is None: raise RuntimeError('Original-Videostream nicht gefunden')
    rate=F(video.get('r_frame_rate','0/1'))
    pix=video.get('pix_fmt','')
    if rate<=0 or not re.fullmatch(r'[a-z0-9_]+',pix): raise RuntimeError('Bildrate oder Pixelformat nicht auswertbar')
    frames=hashes(source,a.stream,pix,a,work,'original')
    event(progress=35,status='Bewegung und Szenenwechsel am vollständigen Bild messen…')
    metrics=motion(source,a.stream,a,work)
    if len(metrics)!=len(frames): raise RuntimeError('Hash- und Bewegungsanalyse haben unterschiedliche Framezahlen')
    # Probe native timestamps independently: framehash's encoder time base may quantize VFR.
    target=work/'timestamps.json'
    with target.open('wb') as out:
        run([a.ffprobe,'-v','error','-select_streams',str(a.stream),'-show_frames','-show_entries',
             'frame=pts,best_effort_timestamp,pkt_dts,duration,interlaced_frame,width,height,pix_fmt,sample_aspect_ratio,color_range,color_space,color_primaries,color_transfer','-of','json',source],a.env,work/'tools.log',out)
    timestamps=json.loads(target.read_text())['frames']
    if len(timestamps)!=len(frames): raise RuntimeError('Unvollständiger Original-Zeitstempelbericht')
    tick=F(video['time_base']); first=None; cfr=True; interlaced=False; missing=[]; gaps=[]
    missing_pts=[];missing_dts=[];pts_mismatch=[];unknown_durations=[]
    declared_rate=rate
    native_pts=[F(int(t['best_effort_timestamp']))*tick if t.get('best_effort_timestamp') is not None else None for t in timestamps]
    candidates=[]
    if all(t is not None for t in native_pts):
        for candidate in (F(60),F(50),F(30),F(25),F(24),F(60000,1001),F(30000,1001),F(24000,1001)):
            if all(abs(t-native_pts[0]-F(i)/candidate)<=tick/F(2)+F(1,1000000) for i,t in enumerate(native_pts)):
                candidates.append(candidate)
    if len(candidates)==1:rate=candidates[0]

    for i,(frame,timestamp,metric) in enumerate(zip(frames,timestamps,metrics)):
        value=timestamp.get('best_effort_timestamp')
        if value is None: missing.append(i); cfr=False; pts=None
        else:
            pts=F(int(value))*tick
            if first is None: first=pts
            if abs(pts-first-F(i)/rate)>tick/F(2)+F(1,1000000): cfr=False; gaps.append(i)
        raw_pts=F(int(timestamp['pts']))*tick if timestamp.get('pts') is not None else None
        raw_dts=F(int(timestamp['pkt_dts']))*tick if timestamp.get('pkt_dts') is not None else None
        if raw_pts is None:missing_pts.append(i)
        elif pts is not None and raw_pts!=pts:pts_mismatch.append(i)
        if raw_dts is None:missing_dts.append(i)
        native_duration=F(int(timestamp.get('duration',0)))*tick
        frame['native_duration']=str(native_duration) if native_duration>0 else None
        if native_duration<=0:unknown_durations.append(i)
        elif abs(native_duration-1/rate)>tick+F(1,1000000):cfr=False;gaps.append(i)
        frame['original_pts']=str(raw_pts) if raw_pts is not None else None
        frame['dts']=str(raw_dts) if raw_dts is not None else None
        frame['pts']=str(pts) if pts is not None else None
        frame['motion']=max(metric.get('lavfi.signalstats.'+k,0) for k in ('YDIF','UDIF','VDIF'))/255
        frame['scene']=metric.get('lavfi.scd.score',0)
        frame['exact_duplicate']=bool(i and frame['sha256']==frames[i-1]['sha256'])
        frame['near_duplicate']=bool(i and not frame['exact_duplicate'] and frame['motion']<=a.threshold)
        interlaced |= bool(timestamp.get('interlaced_frame',0))
    format_keys=('width','height','pix_fmt','sample_aspect_ratio','color_range','color_space','color_primaries','color_transfer')
    first_format={k:timestamps[0].get(k) for k in format_keys}
    format_changes=[i for i,t in enumerate(timestamps) if any(t.get(k)!=first_format[k] for k in format_keys)]
    unknown=(None,'unknown','unspecified','N/A','0:1')
    format_conflicts={k:dict(stream=video.get(k),frame=first_format[k]) for k in format_keys if video.get(k) not in unknown and first_format[k] not in unknown and video.get(k)!=first_format[k]}
    duplicates=[f['index'] for f in frames if f['exact_duplicate']]
    near=[f['index'] for f in frames if f['near_duplicate']]
    scenes=[f['index'] for f in frames if f['scene']>=10]
    problems=[]; pattern=None; selected=[]
    # Require full-cycle coverage, every expected repeat, and no unexpected repeats.
    for period,drop,allowed in [(2,1,{F(60),F(50),F(60000,1001)}),(5,1,{F(30),F(30000,1001)})]:
        if rate not in allowed or len(frames)%period or len(frames)<period*8: continue
        for phase in range(1,period):
            if all(f['exact_duplicate']==(i%period==phase) for i,f in enumerate(frames)):
                kept=[f for i,f in enumerate(frames) if i%period!=phase]
                moving=[f for f in kept[1:] if f['motion']>a.threshold]
                diversity=len({f['sha256'] for f in kept})/len(kept)
                if len(moving)>=.9*(len(kept)-1) and diversity>=.9:
                    pattern=dict(period=period,duplicate_phase=phase,keep=period-drop,
                                 output_rate=str(rate*F(period-drop,period)))
                    selected=[f['index'] for f in kept]
    if first is None or first != 0: problems.append('Video beginnt nicht bei Zeitstempel 0; Phase 2A repariert diesen Fall nicht.')
    if missing_pts or pts_mismatch:problems.append('Original-PTS fehlen oder wurden durch Decoder-Zeitstempel ersetzt; nur Diagnose.')
    if not cfr: problems.append('Variable, fehlende oder auffällige Zeitstempel: keine sichere CFR-Reparatur.')
    if format_changes:problems.append('Wechselnde Bildgeometrie, Pixelformate oder Farbangaben: nur Diagnose.')
    if format_conflicts:problems.append('Native Frame- und Streamformate widersprechen sich: nur Diagnose.')
    if any(v.get('color_transfer') in ('smpte2084','arib-std-b67') for v in (video,first_format)):problems.append('HDR-Metadaten sind für diese verlustfreie Frame-Reparatur nicht qualifiziert.')
    if interlaced: problems.append('Zeilensprungmaterial ist für diese Reparatur nicht qualifiziert.')
    if near: problems.append('Nahezu identische Bilder erkannt; sie werden nicht automatisch entfernt.')
    if pattern is None: problems.append('Kein durchgehend eindeutiges, ausreichend bewegtes Duplikatmuster.')
    # Full preservation contract: FFV1 video and all PCM audio streams, no ancillary tracks.
    audio=[s for s in info['streams'] if s['codec_type']=='audio']
    if any(not s.get('codec_name','').startswith('pcm_') for s in audio):
        problems.append('Phase 2A qualifiziert unverändertes Audio nur für PCM-Quellen; komprimiertes Audio zunächst Diagnose.')
    if any(s['codec_type'] not in ('video','audio') for s in info['streams']) or len([s for s in info['streams'] if s['codec_type']=='video'])!=1:
        problems.append('Zusatzstreams oder mehrere Videostreams: zunächst nur Diagnose.')
    if video.get('side_data_list') or int(video.get('tags',{}).get('rotate',0)):
        problems.append('Video-Seitendaten/Rotation benötigen gesonderte Qualifikation.')
    duration=F(len(frames))/rate
    if len(frames)-1 in unknown_durations and abs(F(info['format'].get('duration',str(duration)))-duration)>max(tick,F(1,1000)):
        problems.append('Letzte Bildhaltedauer und tatsächliches Videoende sind nicht sicher bestimmbar.')
    if abs(F(info['format'].get('duration',str(duration)))-duration)>max(tick,1/rate)+F(1,1000):
        problems.append('Container-/Audio-Laufzeit weicht vom vollständigen CFR-Videoraster ab.')
    for s in audio:
        if F(s.get('start_time','0'))!=0: problems.append('Audio hat einen Startversatz; keine freigegebene Reparatur.')
    if digest(source)!=identity: raise RuntimeError('Originaldatei während der Analyse geändert')
    soft={'Nahezu identische Bilder erkannt; sie werden nicht automatisch entfernt.','Kein durchgehend eindeutiges, ausreichend bewegtes Duplikatmuster.'}
    hard_problems=[x for x in problems if x not in soft]
    timing_marks=set(gaps)|set(missing)|set(missing_pts)|set(pts_mismatch)|set(format_changes)
    result=dict(schema=VERSION,source=str(source),source_sha256=identity,video=video,streams=info['streams'],
                reported_rate=str(declared_rate),grid_rate=str(rate),grid_inferred=rate!=declared_rate,duration=str(duration),reported_container_duration=info['format'].get('duration'),frames=len(frames),exact_duplicates=len(duplicates),
                near_duplicates=len(near),duplicate_fraction=len(duplicates)/len(frames),pattern=pattern,
                eligible=not problems,technical_eligible=not hard_problems,hard_problems=hard_problems,confidence='hoch' if not problems else 'nicht sicher entscheidbar',
                problems=problems,scene_changes=scenes,missing_timestamps=missing,missing_pts=missing_pts,missing_dts=missing_dts,pts_best_effort_mismatch=pts_mismatch,unknown_frame_durations=unknown_durations,anomalous_timestamps=gaps,
                threshold=a.threshold,selected=selected,frame_format_changes=format_changes,first_frame_format=first_format,frame_format_conflicts=format_conflicts,
                caution='Eine beabsichtigte Wiederholung ist aus Pixeln nicht beweisbar. Vorschau prüfen; keine automatische Projektänderung.',
                marked_ranges=[dict(frame=f['index'],pts=f['pts'],exact=f['exact_duplicate'],near=f['near_duplicate'],scene=f['scene']>=10,timing=f['index'] in timing_marks)
                               for f in frames if f['exact_duplicate'] or f['near_duplicate'] or f['scene']>=10 or f['index'] in timing_marks])
    return result,frames

def audio_packets(path,a,work,name):
    info=probe(path,a,work)
    streams=[s for s in info['streams'] if s['codec_type']=='audio']
    target=work/(name+'.audio-packets.json')
    with target.open('wb') as out:
        run([a.ffprobe,'-v','error','-select_streams','a','-show_packets','-show_data_hash','sha256',
             '-show_entries','packet=stream_index,pts,size,data_hash','-of','json',path],a.env,work/'tools.log',out)
    packets=json.loads(target.read_text()).get('packets',[]);result=[]
    for stream in streams:
        tick=F(stream['time_base']);rate=F(stream['sample_rate'])
        unit=stream['channels']*stream.get('bits_per_sample',0)//8
        if not unit:raise RuntimeError('PCM-Paketgröße nicht sicher auswertbar')
        sample=0;entries=[]
        for packet in packets:
            if packet['stream_index']!=stream['index']:continue
            size=int(packet['size'])
            if size%unit or 'pts' not in packet:raise RuntimeError('Unvollständige PCM-Paketdaten')
            pts=F(packet['pts'])*tick
            if abs(pts-F(sample)/rate)>tick/F(2)+F(1,1000000):
                raise RuntimeError('Audiopakete enthalten Zeitlücken oder Versätze; keine sichere Synchronität')
            entries.append((packet['data_hash'],size));sample+=size//unit
        result.append(dict(packets=entries,samples=sample,rate=str(rate),channels=stream['channels']))
    return result

def audio_hashes(path,a,work,name):
    info=probe(path,a,work); result=[]
    for s in info['streams']:
        if s['codec_type']!='audio':continue
        dest=work/(name+str(s['index'])+'.audiohash')
        # Canonical double PCM preserves supported integer PCM precision; no resampling/remixing.
        with dest.open('wb') as out:
            run([a.ffmpeg,'-v','error','-i',path,'-map',f'0:{s["index"]}','-c:a','pcm_f64le',
                 '-f','hash','-hash','sha256','-'],a.env,work/'tools.log',out)
        result.append(dict(hash=dest.read_text().strip(),rate=s['sample_rate'],channels=s['channels']))
    return result

def plan(a, report, frames, experimental=False):
    if report['eligible'] and not experimental:return report
    if not experimental:raise RuntimeError('Keine freigegebene regelmäßige Reparatur: '+' '.join(report['problems']))
    if not report.get('technical_eligible'):raise RuntimeError('Auch experimentell gesperrt: '+' '.join(report['hard_problems']))
    rate=F(report['grid_rate']);period=a.period;phase=a.phase
    allowed={2:{F(60),F(50),F(60000,1001)},5:{F(30),F(30000,1001)}}
    if rate not in allowed[period] or not 1<=phase<period or len(frames)%period or len(frames)<period*8:
        raise RuntimeError('Manuelles Muster passt nicht zum vollständig abgedeckten Eingaberaster')
    result=dict(report)
    result.update(eligible=True,experimental=True,confidence='experimentell – absichtlich nicht als sicher freigegeben',
                  pattern=dict(period=period,duplicate_phase=phase,keep=period-1,output_rate=str(rate*F(period-1,period))),
                  selected=[i for i in range(len(frames)) if i%period!=phase])
    return result

def repair(a,report,frames,output,work,experimental=False):
    report=plan(a,report,frames,experimental)
    output=Path(output).absolute()
    sidecar=Path(str(output)+'.framerepair.json'); mapping=Path(str(output)+'.frames.jsonl')
    if output.suffix.lower()!='.mkv' or any(p.exists() for p in (output,sidecar,mapping)):
        raise RuntimeError('Neue, noch nicht vorhandene .mkv-Ausgabedatei samt freien Berichtspfaden erforderlich')
    output.parent.mkdir(parents=True,exist_ok=True)
    pattern=report['pattern']; rate=F(pattern['output_rate']); kept=report['selected']
    temp=output.parent/('.'+output.stem+'.'+uuid.uuid4().hex+'.partial.mkv')
    created=[]
    try:
        event(progress=60,status='Ausgewählte Originalframes verlustfrei schreiben…')
        phases = pattern.get('duplicate_phases') or [pattern['duplicate_phase']]
        drop = '+'.join(f'eq(mod(n\\,{pattern["period"]})\\,{phase})' for phase in phases)
        vf=f'select=not({drop}),settb=expr={rate.denominator}/{rate.numerator},setpts=N'
        run([a.ffmpeg,'-v','error','-nostdin','-n','-i',report['source'],'-map',f'0:{a.stream}',
             '-map','0:a?','-map_metadata','0','-map_chapters','0','-vf',vf,'-c:v','ffv1','-level','3',
             '-pix_fmt',report['video']['pix_fmt'],'-frames:v',str(len(kept)+1),'-threads','1','-fps_mode','cfr','-enc_time_base',str(1/rate),
             '-r',str(rate),'-c:a','copy',temp],a.env,work/'tools.log')
        event(progress=80,status='Ausgabe unabhängig vollständig decodieren und prüfen…')
        checked=hashes(temp,0,report['video']['pix_fmt'],a,work,'verified')
        if [f['sha256'] for f in checked]!=[frames[i]['sha256'] for i in kept]:
            raise RuntimeError(f'Ausgabebildfolge stimmt nicht mit der Frame-Zuordnung überein: {len(checked)} statt {len(kept)} Frames; erste Abweichung '+str(next((i for i,(x,y) in enumerate(zip(checked,kept)) if x['sha256']!=frames[y]['sha256']),None)))
        info=probe(temp,a,work); video=next(s for s in info['streams'] if s['codec_type']=='video')
        if F(video['r_frame_rate'])!=rate: raise RuntimeError('Falsche Ausgabe-Bildrate')
        original_video=report['video']
        for key in ('width','height','sample_aspect_ratio','color_range','color_space','color_transfer','color_primaries','field_order'):
            expected=original_video.get(key)
            if expected not in (None,'unknown','unspecified','N/A','0:1') and video.get(key)!=expected:
                raise RuntimeError('Darstellungsmetadaten nicht erhalten: '+key)

        tick=F(video['time_base'])
        # Verify native output timestamps, not a re-timed encoder hash stream.
        target=work/'output-times.json'
        with target.open('wb') as out:
            run([a.ffprobe,'-v','error','-select_streams','v:0','-show_frames','-show_entries',
                 'frame=best_effort_timestamp','-of','json',temp],a.env,work/'tools.log',out)
        pts=[F(f['best_effort_timestamp'])*tick for f in json.loads(target.read_text())['frames']]
        if len(pts)!=len(kept) or any(abs(t-F(i)/rate)>tick/F(2)+F(1,1000000) for i,t in enumerate(pts)):
            raise RuntimeError('Ausgabe-Zeitstempel entsprechen nicht dem rationalen Plan')
        if any(y<=x for x,y in zip(pts,pts[1:])):raise RuntimeError('Nicht steigende Ausgabezeitstempel')
        if F(len(kept))/rate!=F(report['duration']): raise RuntimeError('Geplante Laufzeit verändert')
        if abs(F(info['format']['duration'])-F(report['duration']))>max(tick,F(1,1000)):
            raise RuntimeError('Container-Laufzeit stimmt nicht mit der Quelle überein')
        before=audio_hashes(report['source'],a,work,'before');after=audio_hashes(temp,a,work,'after')
        if before!=after: raise RuntimeError('Audioinhalt oder Audiokonfiguration verändert')
        source_packets=audio_packets(report['source'],a,work,'source')
        output_packets=audio_packets(temp,a,work,'output')
        if source_packets!=output_packets:raise RuntimeError('Audiopakete oder Sample-Zeitzuordnung verändert')
        # Audio packet hashes/time bases are independently recorded in source/output probes.
        if digest(report['source'])!=report['source_sha256']:raise RuntimeError('Originaldatei wurde geändert')
        with mapping.open('x') as out:
            created.append(mapping)
            for i,source_index in enumerate(kept):
                out.write(json.dumps(dict(output_frame=i,source_frame=source_index,source_pts=frames[source_index]['pts'],
                                          output_pts=str(F(i)/rate),decoded_sha256=frames[source_index]['sha256']))+'\n')
        max_shift=max(abs(F(i)/rate-F(frames[source_index]['pts'])) for i,source_index in enumerate(kept))
        if max_shift>1/F(report['grid_rate'])+F(report['video']['time_base']):raise RuntimeError('Frame-Zeitverschiebung überschreitet den qualifizierten Kadenzbereich')
        manifest=dict(max_frame_time_shift=str(max_shift),max_frame_time_shift_s=float(max_shift),analysis=report,output=str(output),output_sha256=digest(temp),output_rate=str(rate),
                      output_frames=len(kept),duration=report['duration'],audio_verified=before,audio_sample_counts=[s['samples'] for s in source_packets],
                      mapping_sha256=digest(mapping),verification='Every selected decoded frame and every audio sample verified; rational schedule and native timestamps checked.')
        with sidecar.open('x') as out:created.append(sidecar);json.dump(manifest,out,ensure_ascii=False,indent=2)
        os.link(temp,output)  # Atomic no-overwrite publication, after every check.
        return manifest
    except BaseException:
        for path in created:path.unlink(missing_ok=True)
        raise
    finally: temp.unlink(missing_ok=True)

def preview(a,report,frames,cache,work):
    report=plan(a,report,frames,a.experimental)
    rate=F(report['grid_rate']);p=report['pattern']['period']
    start=max(0,int(F(a.start)*rate)//p*p)
    end=min(len(frames),((int((F(a.start)+F(a.duration))*rate)+p-1)//p)*p)
    if start>=end or end-start>rate*15:raise RuntimeError('Vorschau: gültigen Bereich von höchstens 15 Sekunden wählen')
    key=f'preview-{start}-{end}-{a.height}-{p}-{report["pattern"]["duplicate_phase"]}-{int(a.experimental)}';directory=cache/key;directory.mkdir(exist_ok=True)
    complete=directory/'preview.json'
    if complete.exists():
        saved=json.loads(complete.read_text())
        if all(Path(saved[k]).is_file() and digest(saved[k])==saved['sha256'][k] for k in ('original','repaired','before','after')):return saved
    # Preview paths are owned cache files; no user media is adopted or removed.
    original=directory/'original.mkv';variant=directory/'repaired.mkv'
    selected=[i for i in report['selected'] if start<=i<end]
    base=['-v','error','-y','-i',report['source'],'-map',f'0:{a.stream}','-an','-sn','-dn']
    out_rate=F(report['pattern']['output_rate'])
    scale=f'scale=-2:min(ih\\,{a.height})'
    for path,selection,r in [(original,f'between(n\\,{start}\\,{end-1})',rate),
                             (variant,f'between(n\\,{start}\\,{end-1})*not(eq(mod(n\\,{p})\\,{report["pattern"]["duplicate_phase"]}))',out_rate)]:
        filters=f'select={selection},settb={r.denominator}/{r.numerator},setpts=N,{scale}'
        run([a.ffmpeg,*base,'-vf',filters,'-frames:v',str(end-start if path==original else len(selected)),'-c:v','ffv1','-threads','1','-r',str(r),
             '-fps_mode','cfr','-enc_time_base',str(1/r),path],a.env,work/'tools.log')
    # Five pairs at identical presentation times, from the precomputed short clips.
    for path,r,label,count in [(original,rate,'original',end-start),(variant,out_rate,'repaired',len(selected))]:
        indices=sorted(set(min(count-1,int(F(i,4)*F(end-start-1)/rate*r)) for i in range(5)))
        expression='+'.join(f'eq(n\\,{i})' for i in indices)
        run([a.ffmpeg,'-v','error','-y','-i',path,'-vf',f'select={expression},scale=-2:120,tile=5x1',
             '-frames:v','1','-threads','1',directory/(label+'.png')],a.env,work/'tools.log')
    result=dict(original=str(original),repaired=str(variant),before=str(directory/'original.png'),after=str(directory/'repaired.png'),
                source_start_frame=start,source_end_frame=end,start=str(F(start)/rate),duration=str(F(end-start)/rate),
                explanation='Kurzer vorgerenderter Vergleich; ohne Audio. Reparaturdatei behält Audio. Rasterdarstellung vereinfacht nur die Vorschau, niemals die Analyse.')
    result['comparison_times']=[str(F(start)/rate+F(i,4)*F(end-start-1)/rate) for i in range(5)]
    result['sha256']={k:digest(result[k]) for k in ('original','repaired','before','after')}
    atomic_json(complete,result);return result

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('command',choices=('analyze','repair','preview','inspect','timeline-plan','frame-view','vfr-repair','vfr-preview','result-view','validate-result','adaptive-inspect','adaptive-repair'))
    p.add_argument('--input',required=True);p.add_argument('--cache',required=True);p.add_argument('--stream',type=int,default=0)
    p.add_argument('--ffmpeg',default='ffmpeg');p.add_argument('--ffprobe',default='ffprobe');p.add_argument('--libdir')
    p.add_argument('--output');p.add_argument('--expected-source-sha256');p.add_argument('--threshold',type=float,default=.001)
    p.add_argument('--experimental',action='store_true');p.add_argument('--period',type=int,choices=(2,5),default=2);p.add_argument('--phase',type=int,default=1);p.add_argument('--start',default='0');p.add_argument('--duration',default='3')
    p.add_argument('--adaptive-cache');p.add_argument('--max-period',type=int,default=150)
    p.add_argument('--plan');p.add_argument('--frame',type=int,default=0)
    p.add_argument('--height',type=int,choices=(360,540,720,1080),default=540)
    a=p.parse_args()
    if not 0<=a.threshold<=.05:p.error('Ungültige experimentelle Ähnlichkeitsschwelle')
    a.input=str(Path(a.input).resolve(strict=True));a.env=dict(os.environ)
    if a.libdir:a.env['LD_LIBRARY_PATH']=a.libdir
    cache=Path(a.cache).resolve();cache.mkdir(parents=True,exist_ok=True)
    # Content identity, stream, algorithm and tool bytes define cache provenance.
    tool_ids=[]
    import shutil
    for tool in (a.ffmpeg,a.ffprobe):tool_ids.append(digest(Path(shutil.which(tool) or tool).resolve()))
    worker_id=digest(Path(__file__));source_id=digest(a.input)
    companion=Path(__file__).with_name('framerepair_vfr.py')
    companion_id=digest(companion) if companion.is_file() else None
    if a.expected_source_sha256 and source_id!=a.expected_source_sha256:raise RuntimeError('Originaldatei seit der freigegebenen Analyse geändert; bitte neu analysieren.')
    adaptive = None
    if a.command.startswith('adaptive-'):
        if not a.adaptive_cache or not 2 <= a.max_period <= 1000:
            p.error('Adaptive Analyse benötigt einen lokalen Cache und eine gültige maximale Periode.')
        from adaptive_framerepair import inspect
        import sys
        with tempfile.TemporaryDirectory(prefix='adaptive-', dir=cache) as temporary:
            adaptive = inspect(a, Path(temporary), source_id, tool_ids, sys.modules[__name__])
        if a.command == 'adaptive-inspect':
            event(progress=100, result=adaptive)
            return
    key=hashlib.sha256(json.dumps([VERSION,worker_id,companion_id,source_id,a.stream,a.threshold,tool_ids]).encode()).hexdigest()
    directory=cache/key;directory.mkdir(exist_ok=True)
    import fcntl
    with (directory/'lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        with tempfile.TemporaryDirectory(prefix='work-',dir=directory) as temporary:
            work=Path(temporary)
            stored=directory/'analysis.json';framefile=directory/'frames.json';integrity=directory/'integrity.json'
            if stored.exists() and framefile.exists() and integrity.exists():
                checks=json.loads(integrity.read_text())
                if digest(stored)!=checks['analysis_sha256'] or digest(framefile)!=checks['frames_sha256']:
                    raise RuntimeError('Analysecache beschädigt; keine Reparatur aus ungeprüften Cachewerten.')
                report=json.loads(stored.read_text());frames=json.loads(framefile.read_text())
                if report['source_sha256']!=digest(a.input):raise RuntimeError('Quellenidentität des Caches stimmt nicht')
                if report.get('frames_file_sha256')!=digest(framefile):raise RuntimeError('Frame-Analysecache beschädigt; bitte einen neuen Cachepfad verwenden.')
                report['source']=a.input
                event(progress=50,status='Verifizierte Analyse aus Cache geladen.')
            else:
                report,frames=analyze(a,work)
                report['provenance']=dict(worker_sha256=worker_id,companion_sha256=companion_id,tool_sha256=tool_ids,cache_key=key,algorithm_version=VERSION)
                atomic_json(framefile,frames);report['frames_file_sha256']=digest(framefile);atomic_json(stored,report)
                atomic_json(integrity,dict(analysis_sha256=digest(stored),frames_sha256=digest(framefile)))
            if a.command in ('inspect','timeline-plan','frame-view','vfr-repair','vfr-preview','result-view','validate-result'):
                import framerepair_vfr as vfr
                import sys
                result=vfr.dispatch(a,report,frames,directory,work,sys.modules[__name__])
            elif a.command=='analyze':result=report
            elif a.command=='adaptive-repair':
                from adaptive_framerepair import checked_plan
                if not a.output: raise RuntimeError('Ausgabepfad fehlt')
                result=repair(a,checked_plan(adaptive,report,frames),frames,a.output,work)
            elif a.command=='repair':
                if not a.output:raise RuntimeError('Ausgabepfad fehlt')
                result=repair(a,report,frames,a.output,work,a.experimental)
            else:result=preview(a,report,frames,directory,work)
            event(progress=100,result=result,analysis_path=str(stored))

if __name__=='__main__':
    signal.signal(signal.SIGTERM,stop);signal.signal(signal.SIGINT,stop)
    try:main()
    except (Exception,KeyboardInterrupt) as error:
        event(error=str(error));raise SystemExit(2)
