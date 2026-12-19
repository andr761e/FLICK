"""Build silent 60 fps hover films from Render-FlickPlaylist.py output.

From the project root (PowerShell)
$frames = "$PWD/Saved/CardMotion/render"
blender -b --factory-startup --python-exit-code 1 -P Tools/Render-FlickPlaylist.py -- 880 5 $frames Casual:180 Competitive:180 Training:180 PrivateMatch:180 BotMatch:180 Doubles:180 Triples:180
blender -b --factory-startup --python-exit-code 1 -P Tools/Render-FlickPlaylist.py -- 880 5 $frames Tutorial:180 FreePlay:180 BotDuel:180 TrainingPracticeWide:180 PracticePrecision:180 PracticeKnockouts:180 PracticeSwitch:180
blender -b --factory-startup --python-exit-code 1 -P Tools/Render-FlickPlaylist.py -- 880 5 $frames Bob:180 BobVsBot:180 BobPockets:180
python Tools/Build-FlickPlaylist.py

Use an empty render directory for retakes. The Blender runner resumes existing frames.
"""
from io import BytesIO
from pathlib import Path
import struct
import sys
from PIL import Image

CLIPS = {
    'Casual': 'PlayCasualV2', 'Competitive': 'PlayCompetitiveV2',
    'Training': 'PlayTrainingV2', 'PrivateMatch': 'PlayPrivateV2',
    'Tutorial': 'TrainingTutorialV2', 'FreePlay': 'TrainingFreePlayV2',
    'BotDuel': 'TrainingBotV2', 'BobVsBot': 'TrainingBobBotV4',
    'TrainingPracticeWide': 'TrainingPracticeWideV3',
    'BotMatch': 'FormatDuel', 'Doubles': 'FormatDoublesV2',
    'Triples': 'FormatTriplesV2', 'Bob': 'TrainingBobV2',
    'PracticePrecision': 'PracticePrecisionV3', 'PracticeKnockouts': 'PracticeKnockoutsV3',
    'PracticeSwitch': 'PracticeSwitchV3', 'BobPockets': 'PracticeBobV3',
}

def build(name):
    target = Path('Content/Playlist') / (CLIPS[name] + '.film')
    target.parent.mkdir(exist_ok=True, parents=True)
    stream = BytesIO()
    for i in range(180):
        src = Path('Saved/CardMotion/render') / name / f'{i:04}.jpg'
        with Image.open(src) as frame:
            if frame.size != (880, 400) or frame.mode != 'RGB':
                raise ValueError(src)
            packet = BytesIO()
            frame.save(packet, 'JPEG', quality=88, subsampling=1)
            stream.write(struct.pack('<I', packet.tell()))
            stream.write(packet.getbuffer())
    target.write_bytes(stream.getbuffer())
    print(target, target.stat().st_size, flush=True)

if __name__ == '__main__':
    for name in sys.argv[1:] or CLIPS:
        build(name)
