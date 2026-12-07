#!/usr/bin/env python3
"""A voice command for Resonant's narration: speaks lines with a local Coqui XTTS voice.

Resonant runs a configured voice command to turn a step's narration text into a WAV clip
(docs/demos/DEMO_STANDARD.md, "Voice"). This is one such command, for a Coqui XTTS v2 model
that is installed on this machine. Nothing here ships a model: the model directory and the
speaker are yours and stay outside the repository.

    RESONANT_NARRATION_ENGINE=coqui-xtts
    RESONANT_NARRATION_COMMAND='python3 tools/narration/xtts_voice.py --model-dir <dir> --speaker <name> --batch {batch}'

One line:   xtts_voice.py --model-dir DIR --speaker NAME --text "..." --out line.wav
Many lines: xtts_voice.py --model-dir DIR --speaker NAME --batch lines.tsv
            (lines.tsv: "<out file><TAB><text>" per line; the model is loaded once)

Options:
  --language en          the language of the text
  --device auto          cuda, cpu or auto (cuda when it is available)
  --text-filter FILE     a Python file with fix_text(text, engine) -> text, applied to each line
                         before it is spoken (pronunciation fixes that belong to a voice)
  --post-command "..."   run on every clip afterwards, with {in} and {out}: a voice-conversion
                         stage, for example; its output replaces the clip
  --post-batch-command "..."
                         run once on all the clips of the run, with {indir} and {outdir}: the
                         clips are copied into {indir} as 0000.wav, 0001.wav, ... (with texts.txt,
                         one text per line) and each <name>.wav the command writes into {outdir}
                         replaces its clip. The speech model is released first, so a conversion
                         model has the GPU to itself. A clip it does not convert is not kept
                         (it would be in another voice) and is reported as not spoken
  --post-batch-pad 0     seconds of silence added before and after each clip for the batch stage
                         and cut off again afterwards: a voice-conversion model can blur a clip's
                         first and last word, which the padding keeps away from the edges
  --keep-lead 0.05       seconds kept before the first sound (XTTS starts a sentence with silence)

Requirements, not installed by Resonant: Python 3 with the `TTS` (Coqui) package, NumPy and a
model directory holding model.pth and config.json. XTTS v2 models are published under the Coqui
Public Model License, which allows non-commercial use only: check the licence of the model you use
before publishing what it speaks. Lines are spoken one at a time; an 8 GB GPU is enough.
"""
import argparse
import importlib.util
import os
import shlex
import shutil
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

os.environ.setdefault("TF_CPP_MIN_LOG_LEVEL", "2")


def trim_lead(wav, rate, keep):
    """Drop the near-silence before the first sound, keeping `keep` seconds of it."""
    import numpy as np

    n = max(1, int(0.02 * rate))
    if len(wav) < n:
        return wav
    frames = wav[: len(wav) // n * n].reshape(-1, n)
    db = 20 * np.log10(np.sqrt((frames ** 2).mean(axis=1)) + 1e-9)
    loud = np.flatnonzero(db > db.max() - 35)
    start = max(0, loud[0] * n - int(keep * rate)) if len(loud) else 0
    return wav[start:]


def write_wav(path, wav, rate):
    import numpy as np

    pcm = (np.clip(wav, -1.0, 1.0) * 32767.0).astype("<i2")
    Path(path).parent.mkdir(parents=True, exist_ok=True)
    partial = str(path) + ".part"
    with wave.open(partial, "wb") as out:  # written whole or not at all
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(rate)
        out.writeframes(pcm.tobytes())
    os.replace(partial, path)


def load_filter(file):
    if not file:
        return lambda text: text
    spec = importlib.util.spec_from_file_location("resonant_voice_text_filter", file)
    module = importlib.util.module_from_spec(spec)
    sys.path.insert(0, str(Path(file).parent))
    spec.loader.exec_module(module)
    return lambda text: module.fix_text(text, "xtts")


def read_wav(path):
    """A 16-bit PCM WAV as float samples (the first channel) and its rate."""
    import numpy as np

    with wave.open(str(path), "rb") as w:
        if w.getsampwidth() != 2:
            raise ValueError(f"{Path(path).name} is not 16-bit PCM")
        pcm = np.frombuffer(w.readframes(w.getnframes()), dtype="<i2").reshape(-1, w.getnchannels())[:, 0]
        return pcm.astype(np.float32) / 32767.0, w.getframerate()


def convert_batch(command_template, clips, texts, pad=0.0):
    """Run one conversion command over every clip; returns the number of clips it did not convert."""
    import numpy as np

    work = Path(tempfile.mkdtemp(prefix=".post-batch-", dir=str(Path(clips[0]).parent)))
    try:
        indir, outdir = work / "in", work / "out"
        indir.mkdir()
        outdir.mkdir()
        for k, clip in enumerate(clips):
            if pad > 0:
                wav, rate = read_wav(clip)
                silence = np.zeros(int(pad * rate), dtype=np.float32)
                write_wav(indir / f"{k:04d}.wav", np.concatenate([silence, wav, silence]), rate)
            else:
                shutil.copyfile(clip, indir / f"{k:04d}.wav")
        (indir / "texts.txt").write_text("".join(t.replace("\n", " ") + "\n" for t in texts), encoding="utf-8")
        command = [w.replace("{indir}", str(indir)).replace("{outdir}", str(outdir)) for w in shlex.split(command_template)]
        result = subprocess.run(command, stdout=sys.stderr, stderr=sys.stderr)
        failed = 0
        for k, clip in enumerate(clips):
            converted = outdir / f"{k:04d}.wav"
            if result.returncode == 0 and converted.is_file() and converted.stat().st_size > 44:
                if pad > 0:  # the same seconds off both ends, at the converted clip's own rate
                    wav, rate = read_wav(converted)
                    cut = int(pad * rate)
                    write_wav(converted, wav[cut: max(cut + 1, len(wav) - cut)], rate)
                os.replace(converted, clip)
                print(f"spoke: {Path(clip).name}", flush=True)
            else:
                failed += 1
                Path(clip).unlink(missing_ok=True)
                print(f"not spoken ({Path(clip).name}): the conversion stage wrote no clip (exit {result.returncode})", file=sys.stderr, flush=True)
        return failed
    finally:
        shutil.rmtree(work, ignore_errors=True)


def main():
    parser = argparse.ArgumentParser(description="Speak narration lines with a local Coqui XTTS voice.")
    parser.add_argument("--model-dir", default=os.environ.get("RESONANT_XTTS_MODEL_DIR"), help="folder with model.pth and config.json")
    parser.add_argument("--speaker", default=os.environ.get("RESONANT_XTTS_SPEAKER"), help="the voice's name in the model")
    parser.add_argument("--language", default="en")
    parser.add_argument("--device", default="auto", choices=["auto", "cuda", "cpu"])
    parser.add_argument("--text")
    parser.add_argument("--out")
    parser.add_argument("--batch")
    parser.add_argument("--text-filter")
    parser.add_argument("--post-command")
    parser.add_argument("--post-batch-command")
    parser.add_argument("--post-batch-pad", type=float, default=0.0)
    parser.add_argument("--keep-lead", type=float, default=0.05)
    args = parser.parse_args()

    if args.batch:
        lines = []
        for raw in Path(args.batch).read_text(encoding="utf-8").splitlines():
            if "\t" in raw:
                out, text = raw.split("\t", 1)
                lines.append((out, text))
    elif args.text and args.out:
        lines = [(args.out, args.text)]
    else:
        parser.error("give --text and --out, or --batch")
    if not args.model_dir or not args.speaker:
        parser.error("the model directory and the speaker are needed (--model-dir, --speaker)")
    model = Path(args.model_dir).expanduser()
    if not (model / "model.pth").exists() or not (model / "config.json").exists():
        sys.exit("the voice model is not installed (model.pth and config.json are needed)")
    fix = load_filter(args.text_filter)

    import numpy as np
    import torch
    from TTS.api import TTS

    device = args.device if args.device != "auto" else ("cuda" if torch.cuda.is_available() else "cpu")
    tts = TTS(model_path=str(model), config_path=str(model / "config.json")).to(device)
    # A model loaded from a folder reports the input rate; XTTS always writes its output rate.
    rate = tts.synthesizer.tts_config.audio.get("output_sample_rate", 24000)
    tts.synthesizer.output_sample_rate = rate
    if args.speaker not in (tts.speakers or []):
        sys.exit(f'the voice "{args.speaker}" is not in the model')

    failed = 0
    spoken = []
    for out, text in lines:  # one line at a time: the memory of one sentence
        try:
            parts = []
            for sentence in tts.synthesizer.split_into_sentences(fix(text)):
                wav = np.asarray(tts.tts(sentence, speaker=args.speaker, language=args.language, split_sentences=False), dtype=np.float32)
                parts.append(trim_lead(wav, rate, args.keep_lead))
                parts.append(np.zeros(int(0.12 * rate), dtype=np.float32))  # a breath between sentences
            write_wav(out, np.concatenate(parts[:-1]) if parts else np.zeros(1, dtype=np.float32), rate)
            if args.post_command:
                converted = out + ".post.wav"
                command = [w.replace("{in}", out).replace("{out}", converted) for w in shlex.split(args.post_command)]
                subprocess.run(command, check=True)
                os.replace(converted, out)
            spoken.append((out, text))
            if not args.post_batch_command:
                print(f"spoke: {Path(out).name}", flush=True)
        except Exception as error:  # the other lines are still spoken; this one is reported
            failed += 1
            print(f"not spoken ({Path(out).name}): {type(error).__name__}", file=sys.stderr, flush=True)
    if args.post_batch_command and spoken:
        del tts  # the conversion model gets the GPU
        if device == "cuda":
            torch.cuda.empty_cache()
        failed += convert_batch(args.post_batch_command, [o for o, _ in spoken], [t for _, t in spoken], args.post_batch_pad)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
