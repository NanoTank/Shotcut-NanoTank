#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""Phase 2B: inspectable per-frame decisions and presentation-time preserving VFR.

This module never retimes kept frames. Removing an identical image extends the
preceding image's hold. Removing a different image requires explicit experiment.
"""
from fractions import Fraction as F
import hashlib
import json
import os
from pathlib import Path
import uuid

PCM_GUARD='Phase 2A qualifiziert unverändertes Audio nur für PCM-Quellen; komprimiertes Audio zunächst Diagnose.'

def group_name(index):
    result=''
    while True:
        result=chr(65+index%26)+result;index=index//26-1
        if index<0:return result

def declared_video_end(video):
    if video.get('duration_ts') is not None:
        return str((F(video.get('start_pts',0))+F(video['duration_ts']))*F(video['time_base']))
    tag=video.get('tags',{}).get('DURATION')
    if tag:
        try:
            hours,minutes,seconds=tag.split(':');return str(F(hours)*3600+F(minutes)*60+F(seconds))
        except (ValueError,ZeroDivisionError):pass
    return None

def inspect(report,frames):
    info=dict(report);blockers=list(report['hard_problems'])
    audios=[s for s in report['streams'] if s['codec_type']=='audio']
    aac=bool(audios and all(s['codec_name']=='aac' and s.get('profile')=='LC' for s in audios))
    mp4=report['video']['codec_name']=='h264' and report['video']['pix_fmt'] in ('yuv420p','yuv422p','yuv444p','gbrp')
    if aac and mp4:
        blockers=[s for s in blockers if s!=PCM_GUARD]
    elif any(not s.get('codec_name','').startswith('pcm_') for s in audios):
        blockers.append('Phase 2B unterstützt AAC-LC nur mit 8-Bit-H.264 und MP4-Ausgabe; andere Audiocodecs bleiben unqualifiziert.')
    # Matroska stores millisecond block timestamps. Refuse a new quantization
    # rather than silently rounding a finer original video clock into that grid.
    if not (aac and mp4) and any(f['pts'] is not None and (F(f['pts'])*1000).denominator!=1 for f in frames):
        blockers.append('Original-PTS sind im Millisekundenraster der FFV1/Matroska-Ausgabe nicht exakt darstellbar; keine neue Zeitrundung zulässig.')
    video_end=declared_video_end(report['video'])
    if video_end is None or frames[-1]['pts'] is None or F(video_end)<=F(frames[-1]['pts']):
        blockers.append('Natives Videoende nicht bestimmbar; keine VFR-Ausgabe freigegeben.')
    elif (F(video_end)/F(report['video']['time_base'])).denominator!=1:
        blockers.append('Videoende nicht exakt in der ursprünglichen Zeitbasis darstellbar; keine neue Zeitrundung zulässig.')
    if not report.get('reported_container_duration'):
        blockers.append('Containerlaufzeit nicht bestimmbar; keine VFR-Ausgabe freigegeben.')
    groups={};rows=[];suggested=[]
    for f in frames:
        key=f['sha256']
        if key not in groups:groups[key]=group_name(len(groups))
        rows.append(dict(index=f['index'],pts=f['pts'],native_duration=f.get('native_duration'),group=groups[key],
                         exact=f['exact_duplicate'],near=f['near_duplicate'],motion=f['motion'],scene=f['scene']>=10,
                         confidence='Nicht untersucht',reason='',suggested='keep'))
    i=0
    while i<len(frames):
        end=i
        while end+1<len(frames) and frames[end+1]['sha256']==frames[i]['sha256']:end+=1
        count=end-i+1
        duration=(F(frames[end+1]['pts']) if end+1<len(frames) and frames[end+1]['pts'] is not None else F(report['duration']))-(F(frames[i]['pts']) if frames[i]['pts'] is not None else 0)
        still=count>3 or duration>=F(1,5)
        moving=(i>0 and end+1<len(frames) and frames[i]['motion']>report['threshold'] and frames[end+1]['motion']>report['threshold'])
        cut=any(f['scene']>=10 for f in frames[max(0,i-1):min(len(frames),end+3)])
        for k in range(i,end+1):
            row=rows[k]
            if k==0 or k==len(frames)-1:
                row.update(confidence='Zeitanker',reason='Erstes/letztes Originalbild bleibt erhalten, damit Anfang und Ende unverändert bleiben.')
            elif k>i:
                row.update(confidence='Pixelidentität sicher; Absicht unklar',reason='Gleicher vollständiger Originalframe-Hash wie das vorangehende Bild.')
                if still:row['reason']+=' Längere Ruhe-/Standbildphase: absichtliches Halten möglich; standardmäßig behalten.'
                elif cut and not report['pattern']:row['reason']+=' Szenenwechsel in der Nähe: standardmäßig behalten.'
                elif moving or report['pattern']:
                    row.update(suggested='drop',reason=row['reason']+' Kurze Wiederholung zwischen bewegten Bildern; Vorschlag erhält alle Präsentationszeitpunkte.')
                    suggested.append(k)
            elif row['near']:
                row.update(confidence='Verdacht',reason='Ähnliche, aber unterschiedliche Originalpixel. Bewegung oder Rauschen möglich; nur experimentell entfernen.')
            elif row['scene']:
                row.update(confidence='Szenenwechsel-Indiz',reason='Großer Bildunterschied; kein Nachweis eines fehlenden Bildes.')
            else:row.update(confidence='Unauffälliger Bildwechsel',reason='Anderes Originalbild; kein exaktes Duplikat.')
        i=end+1
    buckets={}
    for row in rows:
        if not(row['exact'] or row['near'] or row['scene']):continue
        sec=int(F(row['pts'])) if row['pts'] is not None else 0
        buckets.setdefault(sec,[]).append(row)
    sections=[]
    for sec,items in sorted(buckets.items()):
        dup=[r['index'] for r in items if r['exact']];diff=[b-a for a,b in zip(dup,dup[1:])]
        pattern='Einzelne/unregelmäßige Wiederholungen'
        if diff and len(set(diff))==1 and diff[0] in (2,5):pattern=f'Wiederholung alle {diff[0]} Bilder'
        if any('Standbild' in r['reason'] for r in items):pattern='Ruhe-/Standbildphase; Absicht nicht entscheidbar'
        sections.append(dict(start=str(sec),end=str(sec+1),first_frame=items[0]['index'],pattern=pattern,
                             exact=len(dup),near=sum(r['near'] for r in items),confidence='Identität messbar; Fehlerursache/Absicht nicht automatisch beweisbar'))
    info.update(grid_duration=report['duration'],duration=str(F(report.get('reported_container_duration') or report['duration'])),
                video_end=video_end,
                playback_limit='Shotcut/MLT arbeitet im festen Projektraster und kann bei VFR-Suche ein nachfolgendes Bild vorziehen. Der Frame-Inspektor vergleicht direkt mit Original-PTS; Reimport/Export visuell prüfen.',
                phase='2B',timeline_eligible=not blockers,timeline_blockers=blockers,
                audio_mode='aac-copy-mp4' if aac and mp4 else 'pcm-copy-mkv',inspector=rows,sections=sections,
                suggested_drop=suggested,temporal_method='Original-PTS behalten, Haltezeiten zusammenführen; keine neue gleichmäßige Bewegungsbildrate erfinden.',
                missing_images='Nicht zuverlässig unterscheidbar: fehlende Bilder, beabsichtigte Sprünge und Schnitte. Keine Rekonstruktion ohne Interpolation.',
                interpolation_needed='Fehlende unterschiedliche Bewegungsbilder können ohne Interpolation nicht rekonstruiert werden. Keine RIFE-Interpolation implementiert.')
    return info

def make_plan(a,report,frames):
    if not report['timeline_eligible']:raise RuntimeError('Zeitlich sichere Reparatur nicht freigegeben: '+' '.join(report['timeline_blockers']))
    spec=json.loads(Path(a.plan).read_text()) if a.plan else {}
    if spec and spec.get('source_sha256')!=report['source_sha256']:raise RuntimeError('Reparaturplan gehört nicht zu dieser Originaldatei')
    start=F(str(spec.get('start','0')));end=F(str(spec.get('end',report['duration'])))
    if start<0 or end<=start or end>F(report['duration']):raise RuntimeError('Ungültiger Reparaturbereich')
    decisions=spec.get('decisions',{})
    if not isinstance(decisions,dict):raise RuntimeError('Ungültige Bildentscheidungen')
    for key,value in decisions.items():
        if not key.isdigit() or not 0<=int(key)<len(frames) or value not in ('keep','drop'):raise RuntimeError('Ungültige Frameentscheidung')
    proposed=set(report['suggested_drop']) if spec.get('accept_suggestion',True) else set()
    keep=[];removed=[];unsafe=[];rows=[]
    for i,f in enumerate(frames):
        drop=i in proposed
        if str(i) in decisions:drop=decisions[str(i)]=='drop'
        inside=f['pts'] is not None and start<=F(f['pts'])<end
        if not inside or i in (0,len(frames)-1):drop=False
        if drop:
            same=f['sha256']==frames[keep[-1]]['sha256']
            removed.append(i)
            if not same:unsafe.append(i)
        else:keep.append(i)
        rows.append(dict(index=i,keep=not drop,pts=f['pts'],group=report['inspector'][i]['group'],
                         decision=decisions.get(str(i),'suggestion' if i in proposed else 'keep'),unsafe=i in unsafe))
    if unsafe and not a.experimental:raise RuntimeError('Plan entfernt unterschiedliche Bilder; ausdrücklich experimentell bestätigen oder Entscheidungen ändern')
    return dict(schema=2,source_sha256=report['source_sha256'],start=str(start),end=str(end),kept=keep,removed=removed,
                unsafe_removed=unsafe,experimental=bool(unsafe),decisions=rows,temporal_method=report['temporal_method'],
                duration=report['duration'],video_end=report['video_end'],interpolation_required_for_identical_motion=bool(unsafe))

def selection_expression(removed):
    terms=[];i=0
    while i<len(removed):
        start=removed[i];j=i
        step=removed[i+1]-start if i+1<len(removed) else 0
        if step in (1,2,5):
            while j+1<len(removed) and removed[j+1]-removed[j]==step:j+=1
        if j-i>=3 or (step==1 and j>i):
            if step==1:terms.append(f'between(n\\,{start}\\,{removed[j]})')
            else:terms.append(f'between(n\\,{start}\\,{removed[j]})*not(mod(n-{start}\\,{step}))')
            i=j+1
        else:terms.append(f'eq(n\\,{start})');i+=1
    def balanced(items):
        if len(items)==1:return items[0]
        m=len(items)//2;return '('+balanced(items[:m])+')+('+balanced(items[m:])+')'
    result='not('+balanced(terms)+')' if terms else '1'
    if len(result)>60000:raise RuntimeError('Zu viele getrennte Entscheidungen für einen Durchlauf; bitte kleineren Reparaturbereich wählen')
    return result

def packets(path,a,work,h,name):
    info=h.probe(path,a,work);audio=[s for s in info['streams'] if s['codec_type']=='audio']
    target=work/(name+'-packets.json')
    with target.open('wb') as out:
        h.run([a.ffprobe,'-v','error','-select_streams','a','-show_packets','-show_data_hash','sha256',
               '-show_entries','packet=stream_index,pts,dts,duration,size,data_hash:packet_side_data','-of','json',path],a.env,work/'tools.log',out)
    data=json.loads(target.read_text()).get('packets',[]);result=[]
    for stream in audio:
        tick=F(stream['time_base']);rows=[]
        for packet in data:
            if packet['stream_index']!=stream['index']:continue
            row={k:packet[k] for k in ('size','data_hash','side_data_list') if k in packet}
            for key in ('pts','dts','duration'):
                row[key]=str(F(packet[key])*tick) if key in packet else None
            rows.append(row)
        result.append(dict(codec=stream['codec_name'],profile=stream.get('profile'),sample_rate=stream['sample_rate'],
                           channels=stream['channels'],start_time=stream.get('start_time'),packets=rows))
    return result

def native_times(path,a,work,h,name):
    info=h.probe(path,a,work);video=next(s for s in info['streams'] if s['codec_type']=='video');tick=F(video['time_base'])
    target=work/(name+'-times.json')
    with target.open('wb') as out:
        h.run([a.ffprobe,'-v','error','-select_streams','v:0','-show_frames','-show_entries',
               'frame=pts,best_effort_timestamp,duration','-of','json',path],a.env,work/'tools.log',out)
    frames=json.loads(target.read_text())['frames']
    if any('pts' not in f or f.get('pts')!=f.get('best_effort_timestamp') for f in frames):raise RuntimeError('Ausgabe hat keine eindeutigen Original-PTS')
    # Do not mistake FFprobe's estimated CFR durations for native declarations.
    # Matroska with no DefaultDuration uses the next PTS / declared track end.
    packets_file=work/(name+'-native-video-packets.json')
    with packets_file.open('wb') as out:
        h.run([a.ffprobe,'-v','error','-fflags','+nofillin','-select_streams','v:0','-show_packets',
               '-show_entries','packet=pts,duration','-of','json',path],a.env,work/'tools.log',out)
    packets=json.loads(packets_file.read_text())['packets']
    if len(packets)!=len(frames) or any(p.get('pts')!=f['pts'] for p,f in zip(packets,frames)):
        raise RuntimeError('Native Paket-/Framezeitpunkte widersprechen sich')
    info['native_frame_durations']=[str(F(p['duration'])*tick) if p.get('duration') else None for p in packets]
    return [F(f['pts'])*tick for f in frames],tick,video,info

def repair(a,report,frames,plan,output,work,h):
    if not plan['removed']:raise RuntimeError('Keine Bilder zur Entfernung ausgewählt; Original unverändert lassen')
    output=Path(output).absolute();aac=report['audio_mode']=='aac-copy-mp4';suffix='.mp4' if aac else '.mkv'
    sidecar=Path(str(output)+'.framerepair.json');mapping=Path(str(output)+'.frames.jsonl')
    if output.suffix.lower()!=suffix or any(p.exists() for p in (output,sidecar,mapping)):
        raise RuntimeError('Freier neuer '+suffix+'-Pfad einschließlich freier Berichtspfade erforderlich')
    output.parent.mkdir(parents=True,exist_ok=True);temp=output.parent/('.'+output.stem+'.'+uuid.uuid4().hex+'.partial'+suffix);created=[]
    try:
        h.event(progress=60,status='VFR-Ausgabe mit ursprünglichen Präsentationszeitpunkten erzeugen…')
        source_tick=F(report['video']['time_base'])
        vf='select='+selection_expression(plan['removed'])
        if not aac:vf+=',setpts=PTS:strip_fps=1'  # Remove contradictory nominal CFR duration; keep PTS unchanged.
        args=[a.ffmpeg,'-v','error','-nostdin','-n','-copyts','-i',report['source'],'-map',f'0:{a.stream}','-map','0:a?',
              '-map_metadata','0','-map_chapters','0','-vf',vf,'-pix_fmt',report['video']['pix_fmt'],
              '-threads','1','-fps_mode','passthrough','-enc_time_base',str(source_tick),
              '-c:a','copy','-avoid_negative_ts','disabled',
              '-bsf:v',f'setts=duration=if(gt(NEXT_PTS\\,PTS)\\,NEXT_PTS-PTS\\,{int((F(report['video_end'])-F(frames[-1]['pts']))/source_tick)})']
        if aac:
            args+=['-c:v','libx264rgb' if report['video']['pix_fmt']=='gbrp' else 'libx264','-crf','0','-preset','veryfast','-tune','zerolatency','-bf','0',
                   '-video_track_timescale',str(source_tick.denominator),'-use_editlist','1','-movflags','+faststart']
        else:args+=['-c:v','ffv1','-level','3']
        h.run([*args,temp],a.env,work/'tools.log')
        h.event(progress=80,status='Jeden behaltenen Frame, native PTS und sämtliche Audiopakete/Samples prüfen…')
        actual=h.hashes(temp,0,report['video']['pix_fmt'],a,work,'vfr-output')
        if [f['sha256'] for f in actual]!=[frames[i]['sha256'] for i in plan['kept']]:raise RuntimeError('VFR-Bildfolge weicht vom expliziten Plan ab')
        pts,tick,video,info=native_times(temp,a,work,h,'output')
        expected=[F(frames[i]['pts']) for i in plan['kept']]
        tolerance=F(0)  # Never accept a newly rounded presentation timestamp.
        if len(pts)!=len(expected) or any(abs(x-y)>tolerance for x,y in zip(pts,expected)) or any(y<=x for x,y in zip(pts,pts[1:])):
            raise RuntimeError('Ursprüngliche Präsentationszeitpunkte wurden verändert')
        holds=[expected[k+1]-p if k+1<len(expected) else F(report['video_end'])-p for k,p in enumerate(expected)]
        if any(actual!=str(expected) and not (actual is None and not aac) for i,(actual,expected) in enumerate(zip(info['native_frame_durations'],holds))):
            raise RuntimeError('Native Ausgabebilddauern entsprechen nicht dem Plan: '+str([(i,actual,str(expected)) for i,(actual,expected) in enumerate(zip(info['native_frame_durations'],holds)) if actual!=str(expected)][:8]))
        if declared_video_end(video)!=report['video_end']:
            raise RuntimeError('Deklariertes Videoende verändert oder unbestimmbar')
        for key in ('width','height','sample_aspect_ratio','color_range','color_space','color_transfer','color_primaries'):
            value=report['video'].get(key)
            if value not in (None,'unknown','unspecified','N/A','0:1') and video.get(key)!=value:
                raise RuntimeError('Darstellungsmetadaten verändert: '+key)
        if F(info['format']['duration'])!=F(report['duration']):
            raise RuntimeError('A/V-Gesamtlaufzeit weicht vom Original ab')
        before=h.audio_hashes(report['source'],a,work,'vfr-before');after=h.audio_hashes(temp,a,work,'vfr-after')
        if before!=after:raise RuntimeError('Audioinhalt oder decodierte Sampleanzahl verändert: '+str((before,after)))
        original_packets=packets(report['source'],a,work,h,'source');output_packets=packets(temp,a,work,h,'output')
        if original_packets!=output_packets:raise RuntimeError('Audiopakete, Priming-/Discard-Metadaten oder native Audiozeitstempel verändert')
        if not aac:
            if h.audio_packets(report['source'],a,work,'pcm-source')!=h.audio_packets(temp,a,work,'pcm-output'):
                raise RuntimeError('PCM-Pakete oder Sample-Zeitzuordnung verändert')
        if h.digest(report['source'])!=report['source_sha256']:raise RuntimeError('Originaldatei wurde geändert')
        with mapping.open('x') as out:
            created.append(mapping)
            for k,index in enumerate(plan['kept']):
                end=expected[k+1] if k+1<len(expected) else F(plan['video_end'])
                out.write(json.dumps(dict(output_frame=k,source_frame=index,source_pts=frames[index]['pts'],output_pts=str(pts[k]),
                                          planned_pts=str(expected[k]),hold_duration=str(end-expected[k]),native_output_duration=info['native_frame_durations'][k],duration_method='explicit' if info['native_frame_durations'][k] else 'next-presentation-timestamp' if k+1<len(expected) else 'declared-track-end',decoded_sha256=frames[index]['sha256']))+'\n')
        result=dict(schema=2,analysis=report,plan=plan,output=str(output),output_sha256=h.digest(temp),output_frames=len(actual),
                    duration=plan['duration'],audio_mode=report['audio_mode'],audio_verified=before,audio_packets_identical=True,
                    source_audio_packets=original_packets,mapping_sha256=h.digest(mapping),output_time_base=str(tick),
                    playback_limit=report['playback_limit'],
                    max_pts_error=str(max(abs(x-y) for x,y in zip(pts,expected))),
                    verification='Selected decoded original frames; original PTS and extended holds; unchanged audio samples/packets/priming; full duration.')
        with sidecar.open('x') as out:created.append(sidecar);json.dump(result,out,ensure_ascii=False,indent=2)
        os.link(temp,output);return result
    except BaseException:
        for p in created:p.unlink(missing_ok=True)
        raise
    finally:temp.unlink(missing_ok=True)

def frame_view(a,report,frames,plan,cache,work,h):
    i=a.frame
    if not 0<=i<len(frames):raise RuntimeError('Frameindex außerhalb des Originals')
    previous=max(k for k in plan['kept'] if k<=i)
    folder=cache/'inspector';folder.mkdir(exist_ok=True)
    paths=[]
    for index in (i,previous):
        path=folder/f'{index}-{a.height}.png'
        stamp=path.with_suffix('.sha256')
        if not path.is_file() or not stamp.is_file() or h.digest(path)!=stamp.read_text().strip():
            h.run([a.ffmpeg,'-v','error','-y','-i',report['source'],'-map',f'0:{a.stream}','-an',
                   '-vf',f'select=eq(n\\,{index}),scale=-2:min(ih\\,{a.height})','-frames:v','1','-threads','1',path],a.env,work/'tools.log')
            stamp.write_text(h.digest(path))
        paths.append(str(path))
    local=range(max(0,i-4),min(len(frames),i+5))
    return dict(index=i,previous_kept=previous,original=paths[0],proposed=paths[1],pts=frames[i]['pts'],
                original_sequence=' '.join(f'{k}:{report["inspector"][k]["group"]}' for k in local),
                proposed_sequence=' '.join(f'{k}:{report["inspector"][k]["group"]}' for k in local if k in plan['kept']))

def preview(a,report,frames,plan,cache,work,h):
    start=F(a.start);duration=F(a.duration)
    if start<0 or not 0<duration<=15:raise RuntimeError('Testbereich muss zwischen 0 und 15 Sekunden lang sein')
    indices=[i for i,f in enumerate(frames) if start<=F(f['pts'])<start+duration]
    if len(indices)<2:raise RuntimeError('Testbereich enthält zu wenige Originalbilder')
    first,last=indices[0],indices[-1]
    retained=set(plan['kept']);kept=[i for i in indices if i in retained or i in (first,last)]
    removed=sorted(set(indices)-set(kept))
    key=hashlib.sha256(json.dumps([first,last,removed,a.height]).encode()).hexdigest()
    folder=cache/('vfr-preview-'+key);folder.mkdir(exist_ok=True);complete=folder/'preview.json'
    if complete.exists():
        saved=json.loads(complete.read_text())
        if all(Path(saved[k]).is_file() and h.digest(saved[k])==saved['sha256'][k] for k in ('original','repaired','before','after')):return saved
    origin=F(frames[first]['pts']);end=F(frames[last]['pts'])+F(1)/F(report['grid_rate'])
    paths=[];selected_sets=[indices,kept]
    for label,chosen in zip(('original','repaired'),selected_sets):
        path=folder/(label+'.mkv');paths.append(path)
        selection=f'between(n\\,{first}\\,{last})'
        if label=='repaired':selection+='*('+selection_expression(removed)+')'
        vf=f'select={selection},setpts=PTS-STARTPTS,scale=-2:min(ih\\,{a.height})'
        h.run([a.ffmpeg,'-v','error','-y','-to',str(float(end)),'-i',report['source'],'-map',f'0:{a.stream}',
               '-an','-sn','-dn','-vf',vf,'-c:v','ffv1','-threads','1','-fps_mode','passthrough',
               '-enc_time_base',report['video']['time_base'],path],a.env,work/'tools.log')
        pts,tick,_,_=native_times(path,a,work,h,label)
        if len(pts)!=len(chosen) or any(abs(p-(F(frames[i]['pts'])-origin))>tick/F(2)+F(1,1000000) for p,i in zip(pts,chosen)):
            raise RuntimeError('Vorschau-Zeitzuordnung stimmt nicht; keine Vergleichsfreigabe')
    times=[F(i,4)*(F(frames[last]['pts'])-origin) for i in range(5)]
    for label,path,chosen in zip(('original','repaired'),paths,selected_sets):
        picks=[max(k for k,i in enumerate(chosen) if F(frames[i]['pts'])-origin<=t) for t in times]
        # Keep all five positions, even when several display the same held image.
        # Deduplicating indices would leave blank cells in long static sections.
        branches='[0:v]split=5'+''.join(f'[s{k}]' for k in range(5))+';'
        branches+=';'.join(f'[s{k}]select=eq(n\\,{index}),setpts=0,scale=-2:120[o{k}]' for k,index in enumerate(picks))+';'
        branches+=''.join(f'[o{k}]' for k in range(5))+'hstack=inputs=5[out]'
        h.run([a.ffmpeg,'-v','error','-y','-filter_complex_threads','1','-i',path,'-filter_complex',branches,'-map','[out]',
               '-frames:v','1','-threads','1',folder/(label+'.png')],a.env,work/'tools.log')
    result=dict(original=str(paths[0]),repaired=str(paths[1]),before=str(folder/'original.png'),after=str(folder/'repaired.png'),
                start=str(origin),duration=str(end-origin),source_start_frame=first,source_end_frame=last+1,
                kept=kept,removed=removed,comparison_times=[str(origin+t) for t in times],
                explanation='Positionssynchroner VFR-Testbereich ohne Ton. Randbilder bleiben als Zeitanker erhalten; Analyse unverändert in Originalauflösung.')
    result['sha256']={k:h.digest(result[k]) for k in ('original','repaired','before','after')}
    h.atomic_json(complete,result);return result

def result_view(a,report,frames,cache,work,h):
    output=Path(a.output).resolve(strict=True)
    manifest=json.loads(Path(str(output)+'.framerepair.json').read_text())
    mapping=Path(str(output)+'.frames.jsonl')
    if manifest['analysis']['source_sha256']!=report['source_sha256'] or h.digest(output)!=manifest['output_sha256'] or h.digest(mapping)!=manifest['mapping_sha256']:
        raise RuntimeError('Ergebnis oder Zuordnungsbericht verändert; kein geprüfter Ergebnisvergleich')
    entries=[json.loads(line) for line in mapping.read_text().splitlines()]
    if a.command=='validate-result':
        source_stat=Path(report['source']).stat();output_stat=output.stat()
        return dict(source_sha256=report['source_sha256'],output_sha256=manifest['output_sha256'],
                    source_size=source_stat.st_size,source_mtime_ms=source_stat.st_mtime_ns//1000000,
                    output_size=output_stat.st_size,output_mtime_ms=output_stat.st_mtime_ns//1000000)
    i=a.frame
    if not 0<=i<len(frames):raise RuntimeError('Originalbild außerhalb der Quelle')
    directory=cache/('result-'+manifest['output_sha256']);directory.mkdir(exist_ok=True)
    timestamps=directory/'native-times.json';stamp=timestamps.with_suffix('.sha256')
    if timestamps.is_file() and stamp.is_file() and h.digest(timestamps)==stamp.read_text().strip():
        pts=[F(value) for value in json.loads(timestamps.read_text())]
    else:
        video=next(s for s in h.probe(output,a,work)['streams'] if s['codec_type']=='video')
        raw=work/'result-packet-times.json'
        # Our verified outputs are FFV1 or H.264 without B frames: one packet
        # per decoded image. Read real container PTS without decoding the full
        # 4K/8K result again merely to choose a short comparison frame.
        with raw.open('wb') as out:
            h.run([a.ffprobe,'-v','error','-fflags','+nofillin','-select_streams','v:0','-show_packets',
                   '-show_entries','packet=pts','-of','json',output],a.env,work/'tools.log',out)
        packets=json.loads(raw.read_text())['packets']
        if any('pts' not in packet for packet in packets):raise RuntimeError('Native Ergebnis-PTS fehlen')
        pts=[F(packet['pts'])*F(video['time_base']) for packet in packets]
        h.atomic_json(timestamps,[str(value) for value in pts]);stamp.write_text(h.digest(timestamps))
    if len(pts)!=len(entries) or any(right<=left for left,right in zip(pts,pts[1:])):
        raise RuntimeError('Native Ergebniszeitpunkte widersprechen der Frame-Zuordnung')
    time=F(frames[i]['pts']);k=max(n for n,value in enumerate(pts) if value<=time)
    paths=[]
    for label,source,index,stream in [('original',report['source'],i,a.stream),('result',output,k,0)]:
        path=directory/f'{label}-{index}-{a.height}.png';stamp=path.with_suffix('.sha256')
        if not path.is_file() or not stamp.is_file() or h.digest(path)!=stamp.read_text().strip():
            h.run([a.ffmpeg,'-v','error','-y','-i',source,'-map',f'0:{stream}','-an',
                   '-vf',f'select=eq(n\\,{index}),scale=-2:min(ih\\,{a.height})','-frames:v','1','-threads','1',path],a.env,work/'tools.log')
            stamp.write_text(h.digest(path))
        paths.append(str(path))
    return dict(original=paths[0],proposed=paths[1],index=i,pts=str(time),output_frame=k,output_pts=str(pts[k]),planned_output_pts=entries[k]['output_pts'],
                retained_source_frame=entries[k]['source_frame'],output_sha256=manifest['output_sha256'])

def dispatch(a,report,frames,cache,work,h):
    info=inspect(report,frames)
    if a.command=='inspect':return info
    if a.command in ('result-view','validate-result'):return result_view(a,info,frames,cache,work,h)
    if a.command=='frame-view' and not info['timeline_eligible']:
        plan=dict(kept=list(range(len(frames))))
    else:plan=make_plan(a,info,frames)
    if a.command=='timeline-plan':return plan
    if a.command=='vfr-preview':return preview(a,info,frames,plan,cache,work,h)
    if a.command=='frame-view':return frame_view(a,info,frames,plan,cache,work,h)
    if a.command=='vfr-repair':return repair(a,info,frames,plan,a.output,work,h)
    raise RuntimeError('Unbekannte Phase-2B-Aktion')
