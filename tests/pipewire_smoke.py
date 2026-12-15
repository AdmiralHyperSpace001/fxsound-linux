#!/usr/bin/env python3
"""Exercise the dry stereo route on an isolated PipeWire/WirePlumber 0.4 graph."""

from contextlib import ExitStack
import json
import math
import os
from pathlib import Path
import signal
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import time
import wave


TEST_OUTPUT = "fxsound.test_output"
DRY_SINK = "fxsound_linux.dry_sink"
DRY_PLAYBACK = "fxsound_linux.dry_playback"


class TestSession:
    def __init__(self, root, stack):
        self.root = root
        self.stack = stack
        self.logs = []
        self.env = {
            **os.environ,
            "PIPEWIRE_REMOTE": "pipewire-0",
            "PIPEWIRE_RUNTIME_DIR": str(root),
            "XDG_RUNTIME_DIR": str(root),
            "XDG_CONFIG_HOME": str(root / "config"),
            "XDG_STATE_HOME": str(root / "state"),
        }

    def start(self, *args):
        log = self.root / f"{len(self.logs)}.log"
        self.logs.append(log)
        with log.open("w") as output:
            process = subprocess.Popen(args, env=self.env, stdout=output, stderr=subprocess.STDOUT)
        self.stack.callback(self.stop, process)
        return process

    @staticmethod
    def stop(process, sig=signal.SIGTERM):
        if process.poll() is None:
            process.send_signal(sig)
            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()

    def run(self, *args, check=True):
        return subprocess.run(args, env=self.env, check=check, capture_output=True, text=True, timeout=10)

    def graph(self):
        return json.loads(self.run("pw-dump").stdout)

    def start_audio(self):
        for directory, disable in {
            "main.lua.d": "alsa_monitor.enabled = false",
            "bluetooth.lua.d": "bluez_monitor.enabled = false",
        }.items():
            config = self.root / "config" / "wireplumber" / directory / "51-disable-hardware.lua"
            config.parent.mkdir(parents=True)
            config.write_text(disable + "\n", encoding="utf-8")
        self.start("pipewire")
        wait_for((self.root / "pipewire-0").is_socket, "private PipeWire socket")
        self.start("wireplumber")


def wait_for(predicate, description):
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        result = predicate()
        if result:
            return result
        time.sleep(0.05)
    raise RuntimeError(f"Timed out waiting for {description}")


def graph_node(graph, name):
    return next(
        (item["id"] for item in graph if item["type"] == "PipeWire:Interface:Node"
         and item["info"]["props"].get("node.name") == name),
        None,
    )


def playback_link_ready(session, target):
    graph = session.graph()
    playback = graph_node(graph, DRY_PLAYBACK)
    if playback is None:
        return False
    return sum(
        item["info"]["output-node-id"] == playback and item["info"]["input-node-id"] == target
        for item in graph if item["type"] == "PipeWire:Interface:Link"
    ) == 2


def make_stereo_tone(path):
    with wave.open(str(path), "wb") as output:
        output.setparams((2, 2, 48000, 0, "NONE", "not compressed"))
        output.writeframes(b"".join(
            struct.pack("<hh", int(5000 * math.sin(math.tau * 330 * frame / 48000)),
                        int(11000 * math.sin(math.tau * 880 * frame / 48000)))
            for frame in range(24000)
        ))


def verify_stereo_playback(session):
    dry_input = session.root / "input.wav"
    recorded = session.root / "recording.wav"
    make_stereo_tone(dry_input)
    recorder = session.start("pw-record", "--target", TEST_OUTPUT, "--properties",
                             "stream.capture.sink=true", str(recorded))
    wait_for(lambda: recorded.exists() and recorded.stat().st_size > 44, "test recording")
    session.run("pw-play", "--target", DRY_SINK, str(dry_input))
    time.sleep(0.3)  # Drain the record stream after the player finishes.
    session.stop(recorder, signal.SIGINT)

    with wave.open(str(recorded), "rb") as recording:
        assert recording.getnchannels() == 2
        pcm = list(struct.iter_unpack("<hh", recording.readframes(recording.getnframes())))
    left, right = (max(abs(frame[index]) for frame in pcm) for index in (0, 1))
    assert abs(left - 5000) <= 5 and abs(right - 11000) <= 5, (left, right)
    print(f"Stereo output peaks matched input: {left}, {right}")


def verify_route(session, executable):
    session.start_audio()
    missing = session.run(executable, "fxsound.unknown", check=False)
    assert missing.returncode == 1 and "No PipeWire output" in missing.stderr, missing

    session.run("pw-cli", "create-node", "adapter", "{ factory.name = support.null-audio-sink "
                f"node.name = {TEST_OUTPUT} media.class = Audio/Sink audio.position = [ FL FR ] "
                "object.linger = true }")
    target = wait_for(lambda: graph_node(session.graph(), TEST_OUTPUT), "test sink")
    wait_for(lambda: session.run("wpctl", "set-default", str(target), check=False).returncode == 0,
             "private default sink selection")

    route = session.start(executable, TEST_OUTPUT)
    wait_for(lambda: graph_node(session.graph(), DRY_SINK), "dry sink")
    wait_for(lambda: playback_link_ready(session, target), "stereo playback links")
    default_sink = session.run("wpctl", "inspect", "@DEFAULT_AUDIO_SINK@").stdout
    assert TEST_OUTPUT in default_sink, default_sink
    verify_stereo_playback(session)

    duplicate = session.run(executable, TEST_OUTPUT, check=False)
    assert duplicate.returncode == 1 and "already exists" in duplicate.stderr, duplicate
    session.run("pw-cli", "destroy", str(target))
    assert route.wait(timeout=5) == 1
    wait_for(lambda: graph_node(session.graph(), DRY_SINK) is None, "dry sink removal")
    print("Unknown target, duplicate route, default preservation and target removal passed")


def main():
    executable = Path(sys.argv[1]).resolve(strict=True)
    with TemporaryDirectory(prefix="fxsound-pipewire-") as folder, ExitStack() as stack:
        session = TestSession(Path(folder), stack)
        try:
            verify_route(session, executable)
        except Exception:
            for log in session.logs:
                print(log.read_text(errors="replace"), file=sys.stderr)
            raise


if __name__ == "__main__":
    main()
