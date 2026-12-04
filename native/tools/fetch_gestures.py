"""Fetch the pinned, unmodified MediaPipe task and native C runtime."""
import argparse
import hashlib
import io
from pathlib import Path
import sys
import urllib.request
import zipfile

BASE = "https://files.pythonhosted.org/packages/"
WHEELS = {
    "win32": (
        "fe/63/c9172142521fc334fa891be9ef6259a3790502041b395127d63755cb3f0b/"
        "mediapipe-0.10.32-py3-none-win_amd64.whl",
        "438d98977a4e1b0f88070ad16537a328912f847ce9debf236da047b0b483cbfd",
        "libmediapipe.dll",
    ),
    "linux": (
        "e3/98/00cd8b2dcb563f2298655633e6611a791b2c1a7df1dae064b2b96084f1bf/"
        "mediapipe-0.10.32-py3-none-manylinux_2_28_x86_64.whl",
        "4b0941fbbbce41862f13cb1850c4878c13dbc62cd5e81e74880051b7a20ce3b6",
        "libmediapipe.so",
    ),
}
MODEL_URL = ("https://storage.googleapis.com/mediapipe-models/hand_landmarker/"
             "hand_landmarker/float16/1/hand_landmarker.task")
MODEL_SHA = "fbc2a30080c3c557093b5ddfc334698132eb341044ccee322ccf8bcf3607cde1"


def verified(url: str, sha: str) -> bytes:
    with urllib.request.urlopen(url, timeout=45) as f:
        data = f.read(20 * 1024 * 1024 + 1)
    if hashlib.sha256(data).hexdigest() != sha:
        raise RuntimeError(f"Unexpected hash for {url}")
    return data


def main() -> None:
    args = argparse.ArgumentParser()
    args.add_argument("directory", type=Path)
    target = args.parse_args().directory
    target.mkdir(parents=True, exist_ok=True)
    path, sha, library = WHEELS[sys.platform]
    with zipfile.ZipFile(io.BytesIO(verified(BASE + path, sha))) as archive:
        (target / library).write_bytes(archive.read("mediapipe/tasks/c/" + library))
        (target / "LICENSE-MediaPipe.txt").write_bytes(
            archive.read("mediapipe-0.10.32.dist-info/licenses/LICENSE")
        )
    (target / "hand_landmarker.task").write_bytes(verified(MODEL_URL, MODEL_SHA))


if __name__ == "__main__":
    main()
