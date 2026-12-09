"""Assemble deterministic Pulse Run footage into a 126-second picture-locked demo."""
from pathlib import Path
import json, subprocess, sys, wave
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "build/video-tools"))
import imageio_ffmpeg
FF = imageio_ffmpeg.get_ffmpeg_exe()
FOOTAGE = ROOT / "build/demo-footage"
OUT = ROOT.parent / "PulseRun-demo"
ASSETS = OUT / "edit_assets_short"
SHOTS = OUT / "edit_shots_short"
for folder in [OUT, ASSETS, SHOTS]: folder.mkdir(parents=True, exist_ok=True)
W, H = 1280, 720
FONT = Path("C:/Windows/Fonts")
WHITE = (248, 239, 255, 255)
PINK = (244, 151, 224, 255)
CYAN = (98, 224, 225, 255)
MUTED = (193, 184, 211, 255)

def font(size, bold=False):
    return ImageFont.truetype(str(FONT / ("segoeuib.ttf" if bold else "segoeui.ttf")), size)

def text(draw, xy, value, size, fill=WHITE, bold=False):
    draw.text(xy, value, font=font(size, bold), fill=fill)

def overlay(key, chapter, speaker, title, subtitle, slow=None):
    image = Image.new("RGBA", (W,H))
    d = ImageDraw.Draw(image)
    for y in range(112): d.line((0,y,W,y), fill=(15,10,26,int(135*(1-y/112))))
    for y in range(610,H): d.line((0,y,W,y), fill=(15,10,26,int(215*(y-610)/(H-610))))
    text(d,(46,24),chapter,17,PINK,True)
    text(d,(46,50),title,30,WHITE,True)
    d.rounded_rectangle((1080,27,1234,65), radius=15, fill=(34,24,48,220), outline=PINK,width=1)
    box=d.textbbox((0,0),speaker,font=font(17,True))
    text(d,(1157-(box[2]-box[0])/2,34),speaker,17,CYAN,True)
    d.line((48,631,98,631),fill=PINK,width=3)
    text(d,(48,642),subtitle,21,WHITE)
    if slow: text(d,(48,676),slow,16,CYAN)
    if key=="rate_split":
        d.line((640,100,640,610),fill=(240,180,230,180),width=2)
        for x,label in [(170,"Lower emission"),(810,"Higher emission")]:
            d.rounded_rectangle((x,120,x+300,169),radius=9,fill=(19,13,30,205))
            text(d,(x+50,127),label,24,CYAN,True)
    path=ASSETS/(key+".png");image.save(path);return path

def cards():
    intro=Image.new("RGBA",(W,H));d=ImageDraw.Draw(intro)
    for x in range(W): d.line((x,0,x,H),fill=(15,9,25,int(230-130*x/W)))
    text(d,(76,95),"PING PHONG / CSCI 1230",22,CYAN,True)
    text(d,(70,162),"PULSE",112,WHITE,True)
    text(d,(70,281),"RUN",112,PINK,True)
    d.line((80,442,320,442),fill=CYAN,width=3)
    text(d,(78,473),"A neon runner inspired by Rolling Sky",28,WHITE)
    text(d,(78,561),"Heran Wang + Qianmo Qin",25,PINK,True)
    text(d,(78,602),"A complete, playable neon runner",21,MUTED)
    intro.save(ASSETS/"intro.png")
    credits=Image.new("RGB",(W,H));d=ImageDraw.Draw(credits)
    for y in range(H): d.line((0,y,W,y),fill=(21+int(y/60),14+int(y/120),34+int(y/40)))
    text(d,(100,88),"PULSE RUN",56,PINK,True)
    text(d,(962,112),"PING PHONG",24,CYAN,True)
    d.line((100,186,1180,186),fill=(103,66,108),width=1)
    text(d,(125,251),"Heran Wang",36,WHITE,True)
    text(d,(125,324),"Physics and particles",26,WHITE)
    text(d,(125,369),"Gameplay and shatter effects",26,WHITE)
    text(d,(125,414),"Audio integration",26,WHITE)
    text(d,(735,251),"Qianmo Qin",36,WHITE,True)
    text(d,(735,324),"Camera movement",26,WHITE)
    text(d,(735,369),"HDR and lighting",26,WHITE)
    text(d,(735,414),"Tone mapping",26,WHITE)
    d.line((640,253,640,460),fill=(103,66,108),width=1)
    d.line((100,525,1180,525),fill=(103,66,108),width=1)
    credits.save(ASSETS/"credits.png")
    cue=Image.new("RGBA",(W,H));d=ImageDraw.Draw(cue)
    d.rounded_rectangle((928,112,1234,167),radius=12,fill=(39,18,47,230),outline=PINK,width=2)
    text(d,(970,123),"B / PARTICLE BURST",19,WHITE,True)
    cue.save(ASSETS/"burst_key.png")
    lifecycle=Image.new("RGBA",(W,H));d=ImageDraw.Draw(lifecycle)
    d.rounded_rectangle((950,112,1234,167),radius=12,fill=(25,35,44,230),outline=CYAN,width=2)
    text(d,(988,123),"SPACE / PAUSED",19,WHITE,True)
    lifecycle.save(ASSETS/"pause_key.png")
    lifecycle=Image.new("RGBA",(W,H));d=ImageDraw.Draw(lifecycle)
    d.rounded_rectangle((950,112,1234,167),radius=12,fill=(25,35,44,230),outline=CYAN,width=2)
    text(d,(1013,123),"R / RESET",19,WHITE,True)
    lifecycle.save(ASSETS/"reset_key.png")

def run(args):
    subprocess.run([FF,"-hide_banner","-loglevel","error","-y",*map(str,args)],check=True)

def wrap_audio():
    for p in FOOTAGE.glob("*.pcm"):
        with wave.open(str(p.with_suffix(".wav")),"wb") as w:
            w.setnchannels(2);w.setsampwidth(2);w.setframerate(44100);w.writeframes(p.read_bytes())

ENC=["-c:v","libx264","-preset","fast","-crf","19","-threads","2","-pix_fmt","yuv420p",
     "-c:a","aac","-b:a","192k","-ar","44100","-ac","2","-r","30","-movflags","+faststart"]
shot_list=[]

def shot(key, source, duration, caption, *, start=0, bed=False, intro=False, cue=None, zoom=False):
    out=SHOTS/(key+".mp4");shot_list.append(out)
    if out.exists():return
    args=["-ss",start,"-i",FOOTAGE/(source+".mp4"),"-ss",start,"-i",FOOTAGE/(source+".wav"),
          "-loop","1","-i",caption,"-stream_loop","-1","-i",ROOT/"resources/audio/cyber_pulse.wav"]
    vf="[0:v]setpts=PTS-STARTPTS"
    if zoom:vf+=",crop=1024:576:128:100,scale=1280:720"
    vf+="[base];[base][2:v]overlay=0:0"
    if intro:vf+=",fade=t=in:st=0:d=0.2"
    vf+="[v]"
    if cue=="burst":
        args += ["-loop","1","-i",ASSETS/"burst_key.png"]
        cues = [f"between(t,{max(0,t-start):.3f},{min(duration,t+.8-start):.3f})" for t in [1,4,7] if t < start+duration and t+.8 > start]
        vf+=";[v][4:v]overlay=0:0:enable='"+"+".join(cues)+"'[vv]"
    if cue=="lifecycle":
        args += ["-loop","1","-i",ASSETS/"pause_key.png","-loop","1","-i",ASSETS/"reset_key.png"]
        vf+=f";[v][4:v]overlay=0:0:enable='between(t,{max(0,3-start)},{5-start})'[vp];[vp][5:v]overlay=0:0:enable='between(t,{11-start},{13-start})'[vv]"
    audio="[3:a]volume=0.13,afade=t=in:d=0.15,afade=t=out:st="+str(duration-.25)+":d=0.25[a]" if bed else "[1:a]anull[a]"
    args += ["-filter_complex",vf+";"+audio,"-map","[vv]" if cue else "[v]","-map","[a]","-t",duration,*ENC,out]
    print("Editing",key,flush=True);run(args)


def build():
    cards();wrap_audio()
    shot("01_title","gameplay",8,ASSETS/"intro.png",bed=True,intro=True)
    shot("02a_gameplay","gameplay",793/30,overlay("gameplay","02 / GAMEPLAY","QIANMO QIN","A complete playable course","Steer around moving spikes and gaps","Input replay / actual game simulation"),start=8)
    shot("02b_victory","gameplay",137/30,overlay("victory","02 / GAMEPLAY","QIANMO QIN","COURSE COMPLETE","A short celebration at the finish"),start=1033/30)
    shot("03a_collision","collision",6,overlay("collision","03 / PHYSICS & SHATTER","HERAN WANG","The ball shatters on impact","Fragments scatter and bounce off the track"),start=5.6)
    shot("03b_collision_slow","collision_slow",7,overlay("collision_slow","03 / PHYSICS & SHATTER","HERAN WANG","Fragments bounce, tumble and settle","The pieces interact with the ground","0.35x slow motion"),start=1.5,bed=True)
    shot("03c_settled","settled",3,overlay("settled","03 / PHYSICS & SHATTER","HERAN WANG","Debris comes to rest","Fragments remain until the scene is reset"),bed=True,zoom=True)
    shot("03d_fall","fall",4,overlay("fall","03 / PHYSICS & SHATTER","HERAN WANG","Gaps cause a different failure","The ball loses support and falls"),start=2.5)
    shot("04a_camera","gameplay",5,overlay("camera","04 / CAMERA & LIGHTING","QIANMO QIN","A smooth view of the course","From the opening preview to following the ball"),start=5,bed=True)
    shot("04b_hdr_off","hdr_off",4,overlay("hdr_off","04 / CAMERA & LIGHTING","QIANMO QIN","HDR tone mapping OFF","Compare the brightness and highlights"),bed=True)
    shot("04c_hdr_on","hdr_on",4,overlay("hdr_on","04 / CAMERA & LIGHTING","QIANMO QIN","HDR tone mapping ON","Lighting and soft glows give the track its neon look"),bed=True)
    for value in [1,3,2]:
        shot("04d_exposure_"+str(value),"exposure_"+str(value),2,overlay("exposure_"+str(value),"04 / CAMERA & LIGHTING","QIANMO QIN","Adjusting exposure","Brightness changes while the scene stays the same"),bed=True)
    shot("05a_trail","trail_normal",3,overlay("trail","05 / PARTICLES","HERAN WANG","A pink-purple trail behind the ball","Particles scatter and fade as the ball moves"),bed=True)
    shot("05b_burst","burst",6,overlay("burst","05 / PARTICLES","HERAN WANG","Press B for a particle burst","The ball keeps moving","0.30x slow motion"),start=.5,bed=True,cue="burst")
    shot("05c_burst_only","burst_only",5,overlay("burst_only","05 / PARTICLES","HERAN WANG","Show bursts on their own","The continuous trail is switched off","0.30x slow motion"),start=.5,bed=True,cue="burst")
    shot("05d_emitter_off","emitter_off",8,overlay("emitter_off","05 / PARTICLES","HERAN WANG","Switch off the trail and watch it fade","Existing particles disappear naturally","0.30x slow motion"),start=2,bed=True)
    out=SHOTS/"05e_rate_split.mp4";shot_list.append(out)
    cap=overlay("rate_split","05 / PARTICLES","HERAN WANG","Changing the spray density","A simple side-by-side comparison","0.30x slow motion")
    if not out.exists():
        print("Editing rate comparison",flush=True)
        run(["-i",FOOTAGE/"rate_180.mp4","-i",FOOTAGE/"rate_360.mp4","-loop","1","-i",cap,"-stream_loop","-1","-i",ROOT/"resources/audio/cyber_pulse.wav",
             "-filter_complex","[0:v]crop=640:720:320:0[l];[1:v]crop=640:720:320:0[r];[l][r]hstack=inputs=2[v0];[v0][2:v]overlay=0:0[v];[3:a]volume=0.13[a]",
             "-map","[v]","-map","[a]","-t",6,*ENC,out])
    shot("06_pause_reset","lifecycle",11,overlay("integration","06 / PAUSE & RESET","QIANMO QIN","Everything works together","Pause, resume or start again"),start=3,cue="lifecycle")
    out=SHOTS/"07_credits.mp4";shot_list.append(out)
    if not out.exists() or out.stat().st_mtime < (ASSETS/"credits.png").stat().st_mtime:
        print("Editing credits",flush=True)
        run(["-loop","1","-framerate","30","-i",ASSETS/"credits.png","-stream_loop","-1","-i",ROOT/"resources/audio/cyber_pulse.wav",
             "-vf","fade=t=in:d=0.2,fade=t=out:st=8.6:d=0.4","-af","volume=0.13,afade=t=out:st=7:d=2","-t",9,*ENC,out])
    concat=ASSETS/"concat.txt"
    concat.write_text("\n".join("file '"+p.as_posix()+"'" for p in shot_list)+"\n",encoding="utf-8")
    print("Joining shorter picture lock",flush=True)
    final=OUT/"Ping_Phong_short_demo.mp4"
    run(["-f","concat","-safe","0","-i",concat,"-t",126,"-c","copy","-movflags","+faststart",final])
    print("DONE",final,flush=True)

if __name__=="__main__":build()
