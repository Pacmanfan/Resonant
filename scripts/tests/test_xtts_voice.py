"""The conversion stage of the XTTS voice command (tools/narration/xtts_voice.py, REQ-CHAT-20261206-011).

A stand-in conversion command plays the voice-conversion model: it copies or resamples every clip
it is given. The speech model itself is not needed (nor installed here).
"""
import importlib.util
import shlex
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("xtts_voice", REPO / "tools" / "narration" / "xtts_voice.py")
xtts_voice = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(xtts_voice)

try:
    import numpy as np
except ImportError:  # pragma: no cover - the voice command needs NumPy
    np = None

# The stand-in "conversion model": argv = indir outdir mode. "copy" copies each clip; "resample"
# writes it at 40 kHz (as the RVC model does); "half" converts only the even-numbered clips;
# "fail" writes nothing and exits 3. It copies the texts it was given to the file argv[4].
STAND_IN = r'''
import shutil, sys, wave
from pathlib import Path
import numpy as np
indir, outdir, mode = Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3]
Path(sys.argv[4]).write_text((indir / "texts.txt").read_text())
if mode == "fail":
    sys.exit(3)
for k, f in enumerate(sorted(indir.glob("*.wav"))):
    if mode == "half" and k % 2:
        continue
    if mode == "resample":
        with wave.open(str(f)) as w:
            rate, pcm = w.getframerate(), np.frombuffer(w.readframes(w.getnframes()), "<i2")
        n = round(len(pcm) * 40000 / rate)
        out = np.interp(np.arange(n) * rate / 40000, np.arange(len(pcm)), pcm).astype("<i2")
        with wave.open(str(outdir / f.name), "wb") as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(40000); w.writeframes(out.tobytes())
    else:
        shutil.copyfile(f, outdir / f.name)
'''


@unittest.skipIf(np is None, "NumPy is not installed")
class ConversionStage(unittest.TestCase):
    def setUp(self):
        self.dir = Path(tempfile.mkdtemp(prefix="xtts-voice-test-", dir=REPO / "tmp" if (REPO / "tmp").is_dir() else None))
        self.addCleanup(lambda: __import__("shutil").rmtree(self.dir, ignore_errors=True))
        (self.dir / "stand_in.py").write_text(STAND_IN)
        self.cache = self.dir / "cache"
        self.cache.mkdir()
        # Three clips: one second of a 440 Hz tone at 22.05 kHz, then 1.5 s and 0.5 s.
        self.clips, self.samples = [], []
        for k, seconds in enumerate((1.0, 1.5, 0.5)):
            t = np.arange(int(seconds * 22050)) / 22050
            wav = (0.5 * np.sin(2 * np.pi * 440 * t)).astype(np.float32)
            clip = self.cache / f"clip{k}.wav"
            xtts_voice.write_wav(clip, wav, 22050)
            self.clips.append(str(clip))
            self.samples.append(xtts_voice.read_wav(clip)[0])
        self.texts = ["The first line.", "The second\nline.", "The third line."]

    def command(self, mode):
        return f"{shlex.quote(sys.executable)} {shlex.quote(str(self.dir / 'stand_in.py'))} {{indir}} {{outdir}} {mode} {shlex.quote(str(self.dir / 'seen-texts.txt'))}"

    def test_each_converted_clip_replaces_its_own_and_the_padding_is_cut_off_again(self):
        failed = xtts_voice.convert_batch(self.command("copy"), self.clips, self.texts, pad=0.5)
        self.assertEqual(failed, 0)
        for clip, before in zip(self.clips, self.samples):
            after, rate = xtts_voice.read_wav(clip)
            self.assertEqual(rate, 22050)
            self.assertEqual(len(after), len(before))  # 0.5 s of silence added at each end, and cut off
            self.assertTrue(np.array_equal(after, before), clip)
        # The texts went with the clips, one line each, in order.
        self.assertEqual((self.dir / "seen-texts.txt").read_text().splitlines(),
                         ["The first line.", "The second line.", "The third line."])
        # Nothing of the stage is left beside the clips.
        self.assertEqual(sorted(p.name for p in self.cache.iterdir()), ["clip0.wav", "clip1.wav", "clip2.wav"])

    def test_the_padding_is_cut_at_the_converted_clips_own_rate(self):
        self.assertEqual(xtts_voice.convert_batch(self.command("resample"), self.clips, self.texts, pad=0.5), 0)
        for clip, before in zip(self.clips, self.samples):
            after, rate = xtts_voice.read_wav(clip)
            self.assertEqual(rate, 40000)
            self.assertAlmostEqual(len(after) / rate, len(before) / 22050, delta=2 / 22050)

    def test_a_clip_the_stage_does_not_convert_is_not_kept(self):
        # It would be in the speech model's voice, not the converted one.
        self.assertEqual(xtts_voice.convert_batch(self.command("half"), self.clips, self.texts), 1)
        self.assertEqual([Path(c).is_file() for c in self.clips], [True, False, True])

    def test_a_failing_stage_keeps_no_clip(self):
        self.assertEqual(xtts_voice.convert_batch(self.command("fail"), self.clips, self.texts, pad=0.5), 3)
        self.assertFalse(any(Path(c).exists() for c in self.clips))
        self.assertEqual(sorted(p.name for p in self.cache.iterdir()), [])


if __name__ == "__main__":
    unittest.main()
