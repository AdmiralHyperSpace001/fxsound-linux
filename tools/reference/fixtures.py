#!/usr/bin/env python3
"""Generate, replay, and compare the interleaved float32 DSP corpus."""

import argparse
import hashlib
import json
import math
from pathlib import Path
import random
import struct
import subprocess
import sys


SAMPLE_RATES = (44100, 48000)
BASE_BLOCK = 256
EFFECT_NAMES = ("clarity", "ambience", "surround", "dynamic", "bass")
PRESET_NUMBERS = (1, 4, 12)
UPSTREAM_REVISION = Path(__file__).with_name("upstream-revision.txt").read_text().strip()


def write_signal(destination, sample_rate, signal):
    noise = random.Random(263)
    with destination.open("wb") as output:
        for frame in range(sample_rate + 37):
            time = frame / sample_rate
            if signal == "impulse":
                left = 0.6 if frame == 0 else 0.0
                right = -0.4 if frame == BASE_BLOCK + 1 else 0.0
            elif signal == "music":
                envelope = 0.8 if 0.04 < time < 0.7 else 0.0
                bass = 0.24 * math.sin(math.tau * 72 * time)
                chirp = 0.18 * math.sin(math.tau * (130 * time + 3500 * time**2))
                transient = 0.35 if frame in (2047, 4096, 8193) else 0.0
                left = envelope * (bass + chirp + 0.17 * noise.uniform(-1, 1)) + transient
                right = envelope * (bass + 0.7 * chirp + 0.15 * noise.uniform(-1, 1))
            else:
                left = right = 0.0
            output.write(struct.pack("<ff", left, right))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def case_matrix(preset_numbers):
    yield ("bypass", "music", BASE_BLOCK, ["bypass"])
    yield ("silence", "silence", 128, ["effects", *(["5"] * 5)])
    yield ("impulse", "impulse", 511, ["effects", *(["5"] * 5)])
    yield ("all-max-large-block", "music", 8192, ["effects", *(["10"] * 5)])
    yield ("all-zero", "music", BASE_BLOCK, ["effects", *(["0"] * 5)])
    for index, effect in enumerate(EFFECT_NAMES):
        for amount in ("5", "10"):
            values = ["0"] * len(EFFECT_NAMES)
            values[index] = amount
            yield (f"{effect}-{amount}", "music", BASE_BLOCK, ["effects", *values])
    for number in preset_numbers:
        yield (f"preset-{number}", "music", BASE_BLOCK, ["preset", f"presets/{number}.fac"])


def render_case(renderer, fixtures, outputs, case):
    dry = fixtures / case["input"]
    destination = outputs / case["output"]
    settings = list(case["settings"])
    if settings[0] == "preset":
        settings[1] = str(fixtures / settings[1])
    subprocess.run(
        [str(renderer), str(case["rate"]), str(case["block_frames"]),
         str(dry), str(destination), *settings],
        check=True,
        timeout=30,
    )
    if dry.stat().st_size != destination.stat().st_size:
        raise ValueError(f"Incorrect PCM output size for {case['output']}")
    return destination


def make_corpus(renderer, upstream, destination, build, preset_numbers):
    revision = subprocess.check_output(
        ["git", "-C", upstream, "rev-parse", "HEAD"], text=True, timeout=10
    ).strip()
    if revision != UPSTREAM_REVISION:
        raise ValueError(f"Expected upstream {UPSTREAM_REVISION}, found {revision}")
    changes = subprocess.check_output(
        ["git", "-C", upstream, "status", "--porcelain", "--untracked-files=no"],
        text=True, timeout=10,
    )
    if changes:
        raise ValueError("Use a Windows source checkout with no tracked changes")

    destination.mkdir()
    for folder in ("inputs", "presets", "outputs"):
        (destination / folder).mkdir()
    for number in preset_numbers:
        preset = upstream / "bin" / "x64" / "Factsoft" / f"{number}.fac"
        (destination / "presets" / preset.name).write_bytes(preset.read_bytes())

    cases = []
    for rate in SAMPLE_RATES:
        for signal in ("impulse", "music", "silence"):
            write_signal(destination / "inputs" / f"{rate}-{signal}.f32", rate, signal)
        for name, signal, block, settings in case_matrix(preset_numbers):
            case = {
                "rate": rate, "block_frames": block, "settings": settings,
                "input": f"inputs/{rate}-{signal}.f32", "output": f"{rate}-{name}.f32",
            }
            render_case(renderer, destination, destination / "outputs", case)
            cases.append(case)
    hashes = {
        path.relative_to(destination).as_posix(): digest(path)
        for path in sorted(destination.glob("*/*"))
    }
    manifest = {
        "schema": 1, "format": "interleaved stereo float32 little endian",
        "upstream_revision": revision, "upstream_version": "1.2.8.0",
        "build": build, "renderer_sha256": digest(renderer), "cases": cases, "sha256": hashes,
    }
    (destination / "manifest.json").write_text(
        json.dumps(manifest, indent=2) + "\n", encoding="utf-8"
    )
    print(f"Generated {len(cases)} renders at {destination}")


def compare(expected, actual):
    reference = expected.read_bytes()
    candidate = actual.read_bytes()
    if len(reference) != len(candidate) or len(reference) == 0 or len(reference) % 8:
        raise ValueError(f"Invalid or mismatched PCM length for {actual.name}")
    peak = 0.0
    squared_error = 0.0
    for (left,), (right,) in zip(struct.iter_unpack("<f", reference),
                                  struct.iter_unpack("<f", candidate)):
        if not math.isfinite(left) or not math.isfinite(right):
            raise ValueError(f"Non-finite PCM sample in {actual.name}")
        delta = abs(left - right)
        peak = max(peak, delta)
        squared_error += delta * delta
    return peak, math.sqrt(squared_error / (len(reference) // 4))


def replay(renderer, fixtures, destination, peak_limit):
    manifest = json.loads((fixtures / "manifest.json").read_text(encoding="utf-8"))
    if manifest["schema"] != 1 or manifest["upstream_revision"] != UPSTREAM_REVISION:
        raise ValueError("Fixture manifest does not match the pinned reference")
    for relative, expected in manifest["sha256"].items():
        if digest(fixtures / relative) != expected:
            raise ValueError(f"Fixture hash mismatch for {relative}")
    destination.mkdir()
    failures = []
    for case in manifest["cases"]:
        output = render_case(renderer, fixtures, destination, case)
        peak, rms = compare(fixtures / "outputs" / case["output"], output)
        print(f"{output.name}: peak={peak:.9g} rms={rms:.9g}")
        if peak > peak_limit:
            failures.append(output.name)
    if failures:
        raise ValueError(f"Peak error exceeded {peak_limit:g} for {', '.join(failures)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    generate = commands.add_parser("generate")
    generate.add_argument("renderer", type=Path)
    generate.add_argument("upstream", type=Path)
    generate.add_argument("destination", type=Path)
    generate.add_argument("--build", required=True, help="Record toolset, SDK and build configuration")
    generate.add_argument("--synthetic-only", action="store_true", help="Omit factory presets")
    verify = commands.add_parser("replay")
    verify.add_argument("renderer", type=Path)
    verify.add_argument("fixtures", type=Path)
    verify.add_argument("destination", type=Path)
    verify.add_argument("--peak-limit", type=float, default=0.0)
    args = parser.parse_args()

    try:
        if args.command == "generate":
            make_corpus(args.renderer.resolve(), args.upstream.resolve(),
                        args.destination.resolve(), args.build,
                        () if args.synthetic_only else PRESET_NUMBERS)
        else:
            if not math.isfinite(args.peak_limit) or args.peak_limit < 0:
                raise ValueError("The peak limit must be finite and nonnegative")
            replay(args.renderer.resolve(), args.fixtures.resolve(),
                   args.destination.resolve(), args.peak_limit)
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Fixture error: {error}\n")


if __name__ == "__main__":
    main()
