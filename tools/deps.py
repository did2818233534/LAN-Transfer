"""Fetch pinned native dependencies before desktop or Android builds."""
from pathlib import Path
import urllib.request, hashlib, zipfile, tarfile
root = Path(__file__).resolve().parents[1] / "vendor"
root.mkdir(exist_ok=True)
for name, url, digest in [
    ("bor.tar.gz","https://codeload.github.com/google/boringssl/tar.gz/refs/tags/0.20250415.0","b2d64c4d52c505d60b0fb86833568dc4762445910d7a7757ff9b172e5556cb01"),
    ("sq.zip","https://www.sqlite.org/2025/sqlite-amalgamation-3500400.zip","1d3049dd0f830a025a53105fc79fd2ab9431aea99e137809d064d8ee8356b032"),
    ("json.hpp","https://raw.githubusercontent.com/nlohmann/json/v3.12.0/single_include/nlohmann/json.hpp","aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63")
]:
    path = root / name
    if not path.exists():
        urllib.request.urlretrieve(url, path)
    if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise RuntimeError("Hash mismatch: " + name)
    if name.endswith(".gz"):
        with tarfile.open(path) as archive:
            archive.extractall(root, filter="data")
    if name.endswith(".zip"):
        with zipfile.ZipFile(path) as archive:
            archive.extractall(root)
