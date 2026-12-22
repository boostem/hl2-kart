#!/usr/bin/env python3
"""Download third-party asset packs listed in assets_src/third_party/manifest.json.

usage: fetch.py <id>... | --all      download, check the sha256 and unpack
       fetch.py --list               list the packs
       fetch.py --verify [<id>...]   check the manifest and the cached downloads, without downloading

Everything goes to $KART_ASSET_CACHE/<id> (default ~/.cache/hl2kart-assets/<id>), outside the repository:
download/ holds the pack as downloaded, files/ what was unpacked from it. Manifest fields and the licence rule:
docs/asset-pipeline.md, "Third-party packs". Standard library only.
"""
import argparse
import fnmatch
import hashlib
import http.client
import json
import os
import re
import shutil
import sys
import tarfile
import tempfile
import urllib.parse
import urllib.request
import zipfile
from pathlib import Path, PurePosixPath

sys.path.insert(0, str(Path(__file__).resolve().parent))
import licences  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = ROOT / "assets_src/third_party/manifest.json"
USER_AGENT = "hl2kart-asset-fetch/1.0"


class FetchError(Exception):
    pass


def cache_root():
    root = Path(os.environ.get("KART_ASSET_CACHE") or "~/.cache/hl2kart-assets").expanduser().resolve()
    if root == ROOT or ROOT in root.parents:
        raise FetchError(f"KART_ASSET_CACHE must be outside the repository: {root}")
    return root


def load_manifest(path):
    try:
        packs = json.loads(Path(path).read_text(encoding="utf-8"))["packs"]
    except (OSError, ValueError, KeyError, TypeError) as e:
        raise FetchError(f"cannot read manifest {path}: {e!r}")
    if not isinstance(packs, list) or not all(isinstance(p, dict) for p in packs):
        raise FetchError(f"{path}: \"packs\" must be a list of objects")
    by_id = {}
    for p in packs:
        pid = p.get("id")
        # The id names a directory in the cache.
        if not isinstance(pid, str) or not re.fullmatch(r"[a-z0-9][a-z0-9._-]*", pid):
            raise FetchError(f"{path}: bad id {pid!r} (lowercase letters, digits, '.', '_', '-')")
        if pid in by_id:
            raise FetchError(f"{path}: duplicate id {pid}")
        by_id[pid] = p
    return by_id


def check_source(item):
    if not isinstance(item.get("url"), str) or urllib.parse.urlsplit(item["url"]).scheme not in ("https", "http", "file"):
        raise FetchError("url must be an https, http or file URL")
    if not isinstance(item.get("sha256"), str) or not re.fullmatch(r"[0-9a-fA-F]{64}", item["sha256"]):
        raise FetchError("sha256 must be 64 hex digits")


def check_entry(pack):
    """Raise if the entry can't be fetched; return the notes to print."""
    reason = licences.refusal(pack.get("licence"))
    if reason:
        raise FetchError(reason)
    also = pack.get("also", [])
    if not isinstance(also, list):
        raise FetchError("also must be a list")
    for part in also:
        if not isinstance(part, dict) or not isinstance(part.get("path"), str) or not part["path"]:
            raise FetchError("also: every file needs url, sha256 and path")
        if safe_name(part["path"]) in ("", "."):
            raise FetchError("also: bad path")
        check_source(part)
    check_source(pack)
    names = [path.name for _, path in sources(pack)]
    if len(set(names)) < len(names):
        raise FetchError("also: two files have the same name in their urls")
    files = pack.get("files")
    if files is not None and not (isinstance(files, list) and files and all(isinstance(f, str) for f in files)):
        raise FetchError("files must be a list of paths")
    notes = licences.notes(pack["licence"], pack.get("licence_url"))
    notes += [f"no {key} in the manifest" for key in ("author", "source_page") if not pack.get(key)]
    return notes


def sha256(path):
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        while chunk := f.read(1 << 20):
            digest.update(chunk)
    return digest.hexdigest()


def sources(pack):
    """The pack's own file and those in its "also" list, as (item with url and sha256, cached path)."""
    return [(item, download_path(pack, item)) for item in [pack] + pack.get("also", [])]


def download_path(pack, item=None):
    name = urllib.parse.unquote(urllib.parse.urlsplit((item or pack)["url"]).path).rsplit("/", 1)[-1]
    name = re.sub(r"[^A-Za-z0-9._-]", "_", name).lstrip(".") or "pack"
    return cache_root() / pack["id"] / "download" / name


def download(item, dest):
    want = item["sha256"].lower()
    if dest.is_file() and sha256(dest) == want:
        return dest
    dest.parent.mkdir(parents=True, exist_ok=True)
    fd, tmp = tempfile.mkstemp(dir=dest.parent, prefix=".part-")
    try:
        request = urllib.request.Request(item["url"], headers={"User-Agent": USER_AGENT})
        try:
            with os.fdopen(fd, "wb") as out, urllib.request.urlopen(request, timeout=60) as response:
                shutil.copyfileobj(response, out)
        except (OSError, http.client.HTTPException) as e:
            raise FetchError(f"download failed: {e}\nIf the site only lets a browser download it, "
                             f"save the file as {dest} and run this again.")
        got = sha256(tmp)
        if got != want:
            raise FetchError(f"checksum mismatch: manifest {want}, downloaded {got}")
        os.replace(tmp, dest)
    finally:
        Path(tmp).unlink(missing_ok=True)
    return dest


def safe_name(name):
    """The member's path relative to the unpack directory; raises if it would leave it."""
    path = PurePosixPath(name.replace("\\", "/"))
    if path.is_absolute() or ".." in path.parts or (path.parts and re.match(r"[A-Za-z]:", path.parts[0])):
        raise FetchError(f"refusing archive: path escapes the unpack directory: {name!r}")
    return path.as_posix()


def select(members, wanted):
    """The (name, item) members that the manifest's files list asks for."""
    if wanted is None:
        return members
    for pattern in wanted:
        if not any(n == pattern or fnmatch.fnmatchcase(n, pattern) for n, _ in members):
            raise FetchError(f"files: nothing in the pack matches {pattern!r}")
    return [(n, i) for n, i in members if any(n == p or fnmatch.fnmatchcase(n, p) for p in wanted)]


def write_member(src, dest):
    dest.parent.mkdir(parents=True, exist_ok=True)
    with src, open(dest, "xb") as out:
        shutil.copyfileobj(src, out)


def unpack(archive, wanted, out):
    """Unpack a zip or tar into the empty directory `out`; any other file is copied there as it is.

    Members are written one by one (never extractall), after every name in the archive has been checked.
    """
    with open(archive, "rb") as f:
        magic = f.read(6)
    if magic.startswith((b"7z\xbc\xaf", b"Rar!")):
        raise FetchError("7z and rar archives are not supported: use a zip, a tar or a single file")
    if zipfile.is_zipfile(archive):
        with zipfile.ZipFile(archive) as z:
            members = [(safe_name(i.filename), i) for i in z.infolist()]
            for name, info in select([(n, i) for n, i in members if not i.is_dir()], wanted):
                write_member(z.open(info), out / name)
    elif tarfile.is_tarfile(archive):
        with tarfile.open(archive) as t:
            members = []
            for info in t.getmembers():
                name = safe_name(info.name)
                if info.isdir():
                    continue
                if not info.isfile():
                    raise FetchError(f"refusing archive: {info.name!r} is a link or a device")
                members.append((name, info))
            for name, info in select(members, wanted):
                write_member(t.extractfile(info), out / name)
    else:
        for name, path in select([(archive.name, archive)], wanted):
            shutil.copyfile(path, out / name)


def fetch(pack):
    for note in check_entry(pack):
        print(f"{pack['id']}: note: {note}")
    pack_dir = cache_root() / pack["id"]
    files = pack_dir / "files"
    # files/ exists only after a successful fetch.
    if files.exists():
        shutil.rmtree(files)
    archive, *also = [download(item, path) for item, path in sources(pack)]
    tmp = Path(tempfile.mkdtemp(dir=pack_dir, prefix=".unpack-"))
    try:
        unpack(archive, pack.get("files"), tmp)
        for part, path in zip(pack.get("also", []), also):
            write_member(open(path, "rb"), tmp / safe_name(part["path"]))
        tmp.rename(files)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print(f"{pack['id']}: OK, {sum(p.is_file() for p in files.rglob('*'))} file(s) in {files}")


def verify(pack, must_be_cached):
    for note in check_entry(pack):
        print(f"{pack['id']}: note: {note}")
    if not all(path.is_file() for _, path in sources(pack)):
        if must_be_cached:
            raise FetchError("not downloaded")
        print(f"{pack['id']}: manifest OK, not downloaded")
        return
    for item, path in sources(pack):
        got = sha256(path)
        if got != item["sha256"].lower():
            raise FetchError(f"checksum mismatch: {path} is {got}")
    print(f"{pack['id']}: OK")


def show(packs):
    if not packs:
        print("no packs in the manifest")
    for pid, pack in packs.items():
        licence = pack.get("licence")
        state = "refused" if licences.refusal(licence) else ""
        if not state:
            try:
                state = "downloaded" if all(p.is_file() for _, p in sources(pack)) else "not downloaded"
            except (KeyError, TypeError, AttributeError, ValueError):
                state = "bad entry"
        print(f"{pid}\t{licence or '-'}\t{pack.get('author') or '-'}\t{state}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("ids", nargs="*", metavar="id")
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--all", action="store_true", help="fetch every pack")
    mode.add_argument("--list", action="store_true", help="list the packs")
    mode.add_argument("--verify", action="store_true", help="check the manifest and the cached downloads")
    ap.add_argument("--manifest", default=MANIFEST, help="another manifest (default: %(default)s)")
    a = ap.parse_args()
    if a.ids and (a.all or a.list):
        ap.error("give either ids or --all/--list")
    if not (a.ids or a.all or a.list or a.verify):
        ap.error("give a pack id, --all, --list or --verify")

    try:
        packs = load_manifest(a.manifest)
        cache_root()
        unknown = [i for i in a.ids if i not in packs]
        if unknown:
            raise FetchError(f"not in the manifest: {', '.join(unknown)}")
    except FetchError as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    if a.list:
        show(packs)
        return 0

    failed = 0
    for pid in a.ids or packs:
        try:
            if a.verify:
                verify(packs[pid], must_be_cached=bool(a.ids))
            else:
                fetch(packs[pid])
        # RuntimeError: encrypted zip member; NotImplementedError (a subclass): unknown zip compression.
        except (FetchError, OSError, ValueError, RuntimeError, http.client.HTTPException,
                zipfile.BadZipFile, tarfile.TarError) as e:
            print(f"{pid}: error: {e}", file=sys.stderr)
            failed += 1
    if not packs:
        print("no packs in the manifest")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
