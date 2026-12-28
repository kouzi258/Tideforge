"""Use native Playback and the original game mixer to render a complete challenge."""
import argparse, subprocess, json
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument('replay',type=Path)
p.add_argument('folder',type=Path)
p.add_argument('--preview',action='store_true')
p.add_argument('--ffmpeg',default='ffmpeg')
p.add_argument('--engine',type=Path,default=Path(__file__).resolve().parents[1]/'build/Release/duel_video.exe')
a=p.parse_args()
folder=a.folder.resolve()
folder.mkdir(exist_ok=True,parents=True)
cmd=[str(a.engine.resolve()),str(a.replay.resolve()),'audio.pcm']
if a.preview:
    subprocess.run(cmd+['--preview'],check=True,stdout=subprocess.DEVNULL,cwd=folder)
else:
    ff=[a.ffmpeg,'-nostdin','-y','-hide_banner','-loglevel','error']
    with subprocess.Popen(cmd,stdout=subprocess.PIPE,cwd=folder) as proc:
        subprocess.run(ff+['-f','rawvideo','-pixel_format','bgra','-video_size','1600x900',
                  '-framerate','30','-i','pipe:0','-an','-vf','scale=out_color_matrix=bt709,format=yuv420p',
                  '-colorspace','bt709','-color_trc','bt709','-color_primaries','bt709','-c:v','libx264',
                  '-threads','4','-preset','veryfast','-crf','16','-g','60','silent.mp4'],
                  check=True,stdin=proc.stdout,cwd=folder)
        if proc.wait(): raise RuntimeError('Playback failed')
    duration=(folder/'audio.pcm').stat().st_size/192000
    subprocess.run(ff+['-i','silent.mp4','-f','s16le','-ar','48000','-ac','2','-i','audio.pcm',
              '-c:v','copy','-c:a','aac','-b:a','160k','-af',f'afade=t=out:st={duration-1.5}:d=1.5',
              '-movflags','+faststart','match.mp4'],check=True,cwd=folder)
    print('duration',duration)
result=json.loads((folder/'video-result.json').read_bytes())
if not result["ok"]:raise RuntimeError(result)
print('rendered', result.get('tick'), result['checksum'])
