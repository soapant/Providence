#!/usr/bin/env python3
import json
import os


def project_root():
    return os.path.normpath(
        os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))


def rel(path, root=None):
    if root is None:
        root = project_root()
    return os.path.relpath(os.path.abspath(path), root).replace("\\", "/")


def read_json(path, default=None):
    if not os.path.exists(path):
        return default
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def hash_file(h, path):
    try:
        with open(path, "rb") as f:
            while True:
                chunk = f.read(65536)
                if not chunk:
                    break
                h.update(chunk)
    except OSError:
        pass


def write_json(path, data):
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        json.dump(data, f, indent=2)
        f.write("\n")
    os.replace(tmp, path)


def cache_is_fresh(cache_path, sig):
    try:
        with open(cache_path, encoding="utf-8") as f:
            return json.load(f).get("sig") == sig
    except Exception:
        return False


def write_cache(cache_path, data):
    write_json(cache_path, data)
