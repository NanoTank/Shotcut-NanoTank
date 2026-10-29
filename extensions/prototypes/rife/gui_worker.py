#!/usr/bin/env python3
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
"""GUI protocol and cancellation adapter for the single interpolation implementation."""
import argparse
from fractions import Fraction
import hashlib
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time

import interpolate
from interpolate import probe

cancelled = False


class Cancelled(Exception):
    pass


def request_cancel(*_):
    global cancelled
    cancelled = True


def emit(event, **values):
    print(json.dumps(dict(event=event, **values)), flush=True)


def sha(path, progress=None):
    with Path(path).open('rb') as f:
        digest = hashlib.sha256()
        size = Path(path).stat().st_size
        read = 0
        updated = 0.0
        while data := f.read(1024*1024):
            if cancelled:
                raise Cancelled()
            digest.update(data)
            read += len(data)
            now = time.monotonic()
            if progress and (now-updated >= 0.4 or read == size):
                progress(read, size); updated = now
        return digest.hexdigest()


def stop(child):
    # The CLI and all its FFmpeg/RIFE descendants share a dedicated process group.
    try:
        os.killpg(child.pid, signal.SIGTERM)
        child.wait(timeout=5)
    except subprocess.TimeoutExpired:
        os.killpg(child.pid, signal.SIGKILL)
        child.wait()
    except ProcessLookupError:
        pass
    finally:
        # A killed CLI can exit before its RIFE grandchild. Do not let that
        # descendant keep writing into a directory being cleaned up.
        try:
            os.killpg(child.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass


def managed_run(argv, log=None):
    if cancelled:
        raise Cancelled()
    child = subprocess.Popen([str(x) for x in argv], stdin=subprocess.DEVNULL,
                             stdout=subprocess.PIPE, stderr=subprocess.PIPE, start_new_session=True)
    try:
        while True:
            try:
                out, err = child.communicate(timeout=0.3)
                break
            except subprocess.TimeoutExpired:
                if cancelled:
                    raise Cancelled()
        if log:
            Path(log).write_bytes(out+err)
        if child.returncode:
            raise RuntimeError(err.decode(errors='replace')[-4000:])
        return out
    finally:
        if child.poll() is None:
            stop(child)


interpolate.run = managed_run


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--input', type=Path, required=True)
    p.add_argument('--start', type=Fraction, required=True)
    p.add_argument('--duration', type=Fraction, required=True)
    p.add_argument('--factor', type=int, choices=[2,4,8,16], required=True)
    p.add_argument('--directory', type=Path, required=True)
    p.add_argument('--rife-bin', type=Path, required=True)
    p.add_argument('--model', type=Path, required=True)
    a = p.parse_args()
    if os.name != 'posix':
        raise RuntimeError('This prototype currently requires Linux process-group cancellation')
    signal.signal(signal.SIGTERM, request_cancel)
    signal.signal(signal.SIGINT, request_cancel)
    source, directory = a.input.resolve(), a.directory.resolve()
    binary, model = a.rife_bin.resolve(), a.model.resolve()
    if not source.is_file() or not os.access(binary, os.X_OK) or not model.is_dir():
        raise RuntimeError('Source, executable RIFE binary and model directory must exist')
    if a.start < 0 or a.duration <= 0:
        raise RuntimeError('Invalid source interval')
    directory.mkdir(parents=True, exist_ok=True)
    emit('progress', percent=0, stage='Quelle und vorhandene Ergebnisse prüfen')
    def source_hash(percent, label):
        return sha(source, lambda done,total: emit('progress', percent=percent,
                   stage=f'{label} · {done//(1024*1024)}/{total//(1024*1024)} MiB'))
    identity = dict(source_sha256=source_hash(0, 'Quellfingerabdruck lesen'), start=str(a.start), duration=str(a.duration),
                    factor=a.factor, binary=sha(binary),
                    model=[(str(f.relative_to(model)), sha(f)) for f in sorted(model.rglob('*')) if f.is_file()],
                    implementation=sha(Path(__file__).with_name('interpolate.py')),
                    audio='auto', end_context=True)
    key = hashlib.sha256(json.dumps(identity, sort_keys=True).encode()).hexdigest()
    output = directory/f'{source.stem}-rife-{a.factor}x-{key[:24]}.mov'
    manifest = output.with_suffix('.json')
    if cancelled:
        emit('cancelled')
        return
    if output.exists() or manifest.exists():
        if not output.is_file() or not manifest.is_file():
            raise RuntimeError('Incomplete existing result; choose another output directory or remove it manually')
        saved = json.loads(manifest.read_text())
        if saved['key'] != key or saved['output_sha256'] != sha(output):
            raise RuntimeError('Existing result failed integrity validation; it will not be overwritten')
        if cancelled:
            emit('cancelled')
            return
        emit('result', path=str(output), reused=True, report=saved['report'])
        return
    # Only this uniquely-created directory is ever deleted. Persistent output is
    # published exclusively after the CLI has validated all frames and audio.
    with tempfile.TemporaryDirectory(prefix='.nanotank-rife-', dir=directory) as tmp:
        temp = Path(tmp)
        work, result = temp/'frames', temp/'result.mov'
        cmd = [sys.executable, Path(__file__).with_name('interpolate.py'),
               '--input', source, '--start', str(a.start), '--duration', str(a.duration),
               '--factor', str(a.factor), '--output', result, '--rife-bin', binary,
               '--model', model, '--audio', 'auto', '--work-dir', work, '--end-context']
        with (temp/'driver.log').open('wb') as log:
            child = subprocess.Popen([str(x) for x in cmd], stdin=subprocess.DEVNULL,
                                     stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
            started = time.monotonic()
            try:
                while child.poll() is None:
                    if cancelled:
                        stop(child)
                        emit('cancelled')
                        return
                    stages = [work/f'x{2**i}' for i in range(1, a.factor.bit_length())]
                    active = next((d for d in reversed(stages) if d.exists()), None)
                    if active:
                        n = len(list(active.glob('*.png')))
                        extracted = max(1, len(list((work/'source').glob('*.png'))))
                        mult = int(active.name[1:])
                        done = extracted*sum(2**i for i in range(1,mult.bit_length()-1))+n
                        total = extracted*sum(2**i for i in range(1,a.factor.bit_length()))
                        percent = min(88, 10+int(78*done/max(total,1)))
                        emit('progress', percent=percent, stage=f'RIFE {mult}× · {n} Bilder')
                    else:
                        try:
                            phase = json.loads((work/'stage.json').read_text())
                        except (OSError, ValueError):
                            phase = dict(percent=3, stage='Quell-Metadaten lesen')
                        n = len(list((work/'source').glob('*.png')))
                        if phase.get('source_frames') and n:
                            phase['percent'] = min(9, 6+int(3*n/phase['source_frames']))
                            phase['stage'] += f' · {n}/{phase["source_frames"]} Bilder'
                        emit('progress', percent=phase['percent'],
                             stage=phase['stage']+f' · {int(time.monotonic()-started)} s')
                    time.sleep(0.4)
            finally:
                # Exceptions/closed GUI must not leave an encoder or RIFE behind.
                if child.poll() is None:
                    stop(child)
        if cancelled:
            emit('cancelled')
            return
        if child.returncode:
            raise RuntimeError((temp/'driver.log').read_text(errors='replace')[-6000:])
        emit('progress', percent=95, stage='Ergebnis prüfen und dauerhaft speichern')
        report = json.loads((work/'report.json').read_text())
        info = probe(result, True)
        if any(f.get('interlaced_frame', -1) != 0 for f in info['frames'] if f['media_type']=='video'):
            raise RuntimeError('The generated video is not marked progressive')
        audio = [s for s in info['streams'] if s['codec_type']=='audio']
        # Compare unchanged packet payloads to a copy of the exact same source cut.
        from interpolate import run
        def packets(path):
            return json.loads(run(['ffprobe','-v','error','-select_streams','a',
                                  '-show_packets','-show_data_hash','sha256',
                                  '-show_entries','packet=stream_index,data_hash','-of','json',path])).get('packets',[])
        if audio:
            ref = temp/'audio.mov'
            run(['ffmpeg','-v','error','-n',
                 '-ss',report['source_seek_seconds'],'-t',str(float(a.duration)),
                 '-i',source,'-map','0:a','-vn','-c:a',
                 'copy' if report['audio_mode'] == 'copy' else 'pcm_s24le',ref])
            # The reference has audio indices 0..; output has video index 0.
            def grouped(values, offset=0):
                streams = {}
                for v in values:
                    streams.setdefault(v['stream_index']-offset, []).append(v['data_hash'])
                return streams
            if report['audio_mode'] == 'copy':
                expected = grouped(packets(ref))
                actual = grouped(packets(result), 1)
            else:
                def samples(path):
                    return run(['ffmpeg','-v','error','-i',path,'-map','0:a:0',
                                '-c:a','pcm_s24le','-f','hash','-hash','sha256','-'])
                expected, actual = samples(ref), samples(result)
            if expected != actual:
                raise RuntimeError('Audio differs from the exact source cut reference')
        report['audio_packet_payloads_equal'] = report['audio_mode'] == 'copy'
        report['audio_reference_payloads_equal'] = True
        if source_hash(95, 'Quellfingerabdruck abschließend prüfen') != identity['source_sha256']:
            raise RuntimeError('The source file changed during interpolation; no result was published')
        if cancelled:
            emit('cancelled')
            return
        saved = dict(key=key, output_sha256=sha(result), report=report)
        (temp/'result.json').write_text(json.dumps(saved, indent=2)+'\n')
        if cancelled:
            emit('cancelled')
            return
        # Atomic no-clobber publication on the same filesystem. A competing job
        # can never have its result overwritten or deleted by this job.
        os.link(result, output)
        try:
            os.link(temp/'result.json', manifest)
        except BaseException:
            output.unlink()
            raise
    emit('result', path=str(output), reused=False, report=report)


if __name__ == '__main__':
    try:
        main()
    except Cancelled:
        emit('cancelled')
    except Exception as e:
        emit('error', message=str(e))
        raise SystemExit(1)
