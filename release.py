#!/usr/bin/env python3
"""Build a compiled VR installer from the supported Steam depot on Linux."""
import argparse
import hashlib
import os
from pathlib import Path
import subprocess
import tempfile
import urllib.request
import zipfile
import struct

import patch_bloom
import patch_camera

ROOT = Path(__file__).resolve().parent


def fetch(url, digest, path):
    with urllib.request.urlopen(url, timeout=60) as stream:
        data = stream.read()
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f"Unexpected file from {url}")
    path.write_bytes(data)


def build(source, output, work):
    package = work / "kit"
    package.mkdir()
    cecil = package / "Mono.Cecil.dll"
    archive = work / "cecil.zip"
    fetch("https://api.nuget.org/v3-flatcontainer/mono.cecil/0.11.5/mono.cecil.0.11.5.nupkg",
          "9cf1706f35b4f209c28da7417608bed7a307621b0f0179c52258af78bc4668d0", archive)
    with zipfile.ZipFile(archive) as z:
        cecil.write_bytes(z.read("lib/net40/Mono.Cecil.dll"))
    fetch("https://raw.githubusercontent.com/jbevain/cecil/0.11.5/LICENSE.txt",
          "13d58ecbed676511c0c4c4009bff107025e50007ff5e7901dc562700ec62509e",
          package / "Mono.Cecil-LICENSE.txt")
    fetch("https://raw.githubusercontent.com/ValveSoftware/openvr/ae46a8dd0172580648c8922658a100439115d3eb/LICENSE",
          "f56ff606104d4ef18e617921a75c73ad73b5a1a1d70c69590c29de16919e04ad",
          package / "OpenVR-LICENSE.txt")

    # Stage a private reference copy, then allow only the mod payload into the installer.
    staged = work / "reference"
    env = dict(os.environ, CECIL=str(cecil), TMPDIR=str(work), MONO_PATH=str(package))
    subprocess.run(["sh", ROOT / "build.sh", work / "native"], env=env, check=True)
    subprocess.run(["sh", ROOT / "stage.sh", source, work / "native", staged], env=env, check=True)
    data = staged / "Awesome_Data"
    resources = [staged / name for name in ("openvr_api.dll", "awesome_actions.json", "awesome_frame.json")]
    resources.extend([data / "Plugins/OculusPlugin.dll", data / "Managed/FrameLaser.dll"])
    for name, original, apply in [
            ("camera", "Assembly-CSharp.dll", patch_camera.patch),
            ("bloom", "Assembly-UnityScript-firstpass.dll", patch_bloom.patch)]:
        before = (source / "Awesome_Data/Managed" / original).read_bytes()
        after = apply(before)
        if len(before) != len(after):
            raise ValueError("Expected a fixed-size patch")
        changes = work / name
        changes.write_bytes(b"".join(struct.pack("<IB", i, b) for i, b in enumerate(after) if before[i] != b))
        resources.append(changes)

    installer = package / "InstallVR.exe"
    subprocess.run(["mcs", "-optimize+", "-main:InstallVR", "-out:" + str(installer),
                    "-r:" + str(cecil), "InstallVR.cs", "PatchInput.cs", "PatchLaser.cs",
                    *[f"-resource:{p},{p.name}" for p in resources]], cwd=ROOT, check=True, env=env)

    # Compare every file, including managed code and bindings, before publishing.
    check = work / "installed"
    subprocess.run(["mono", installer, source, check], check=True, env=env)
    subprocess.run(["diff", "-qr", staged, check], check=True)
    with zipfile.ZipFile(output, "x", zipfile.ZIP_DEFLATED) as z:
        for file in (installer, cecil, package / "OpenVR-LICENSE.txt", package / "Mono.Cecil-LICENSE.txt",
                     ROOT / "README.md", ROOT / "THIRD_PARTY.md", ROOT / "LaunchOptions.txt"):
            z.write(file, file.name)
    print(hashlib.sha256(output.read_bytes()).hexdigest(), output.name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("depot", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as scratch:
        build(args.depot.resolve(strict=True), args.output.absolute(), Path(scratch))
