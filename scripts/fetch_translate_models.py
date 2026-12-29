#!/usr/bin/env python3
"""Download offline neural translation models (CTranslate2 int8 + SentencePiece).

Usage:
    python3 scripts/fetch_translate_models.py [--dest assets/translate] [--only zh_en|en_zh|all]

Each direction is ~82 MB. Models are NOT committed to git; they are fetched at
build/packaging time and bundled into release artifacts. All translation runs
locally with no network access or text upload.
"""
import argparse
import os
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

HF_MIRROR = os.environ.get("DURIAN_HF_MIRROR", "https://hf-mirror.com")
LANGS = {
    "zh_en": "opus-mt-zh-en-ctranslate2-android",
    "en_zh": "opus-mt-en-zh-ctranslate2-android",
}
FILES = [
    ("model.bin", 60_000_000),
    ("source.spm", 500_000),
    ("target.spm", 500_000),
    ("shared_vocabulary.json", 1_000_000),
    ("vocab.json", 1_000_000),
    ("config.json", 100),
]


def download_one(item):
    url, path, min_size = item
    if os.path.exists(path) and os.path.getsize(path) >= min_size:
        return True, f"cached  {os.path.relpath(path)}"
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = path + ".part"
    for attempt in range(4):
        cmd = ["curl", "-fLsS", "--retry", "2", "--retry-delay", "2", "-o", tmp, url]
        if subprocess.run(cmd).returncode == 0 and os.path.exists(tmp) and os.path.getsize(tmp) >= min_size:
            os.replace(tmp, path)
            return True, f"ok      {os.path.relpath(path)} ({os.path.getsize(path) // 1024} KB)"
        if os.path.exists(tmp):
            os.remove(tmp)
        time.sleep(2 * (attempt + 1))
    return False, f"FAILED  {url}"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dest", default="assets/translate")
    ap.add_argument("--only", choices=["zh_en", "en_zh", "all"], default="all")
    args = ap.parse_args()

    tasks = []
    for key, repo in LANGS.items():
        if args.only not in ("all", key):
            continue
        for name, min_size in FILES:
            url = f"{HF_MIRROR}/manancode/{repo}/resolve/main/{name}?download=true"
            tasks.append((url, os.path.join(args.dest, key, name), min_size))

    ok = True
    with ThreadPoolExecutor(max_workers=4) as pool:
        for success, msg in pool.map(download_one, tasks):
            print(msg, flush=True)
            ok = ok and success
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
