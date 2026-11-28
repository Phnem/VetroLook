#!/usr/bin/env python3
"""Fetch the pinned Qt SDK from download.qt.io into qt/build/sdk.

Usage:  python qt/scripts/fetch_qt.py windows|linux

Only the Python standard library is needed for the download. Extraction uses
py7zr when importable, otherwise `7z`, otherwise `tar` (bsdtar reads 7z on
Windows). Every archive is checked against the SHA-1 published next to it.
"""
import hashlib
import http.client
import os
import re
import shutil
import subprocess
import sys
import urllib.request
import xml.etree.ElementTree as ET
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

CONNECTIONS = 8
PART = 4 << 20

VERSION = "6.12.0"
PACKED = VERSION.replace(".", "")
PLATFORMS = {
    # repository, folder, arch
    "windows": ("windows_x86", f"qt6_{PACKED}_msvc2022_64", "win64_msvc2022_64"),
    "linux": ("linux_x64", f"qt6_{PACKED}", "linux_gcc_64"),
}
WANTED = ("qtbase-", "qtdeclarative-", "qtshadertools-", "qtwayland-", "icu-")
SDK = Path(__file__).resolve().parent.parent / "build" / "sdk"


def read(url):
    with urllib.request.urlopen(url, timeout=60) as response:
        return response.read()


def sha1_of(path):
    digest = hashlib.sha1()
    with path.open("rb") as stream:
        while chunk := stream.read(1 << 20):
            digest.update(chunk)
    return digest.hexdigest()


def fetch_range(url, path, start, end, attempts=6):
    """Writes bytes [start, end) of url into path at the same offset."""
    for attempt in range(1, attempts + 1):
        try:
            request = urllib.request.Request(url, headers={"Range": f"bytes={start}-{end - 1}"})
            with urllib.request.urlopen(request, timeout=60) as source:
                if source.status != 206:
                    raise OSError(f"the mirror ignored the range request ({source.status})")
                data = source.read()
            if len(data) != end - start:
                raise OSError("short read")
            with path.open("r+b") as target:
                target.seek(start)
                target.write(data)
            return
        except (OSError, http.client.HTTPException) as error:
            if attempt == attempts:
                raise SystemExit(f"could not download {url}: {error}")


def download(url, path):
    expected = read(url + ".sha1").decode().split()[0]
    if path.exists() and sha1_of(path) == expected:
        print("verified", path.name, flush=True)
        return
    with urllib.request.urlopen(urllib.request.Request(url, method="HEAD"), timeout=60) as head:
        total = int(head.headers["Content-Length"])
    # Resume an interrupted transfer; the checksum below catches a bad resume.
    done = path.stat().st_size if path.exists() and path.stat().st_size < total else 0
    for attempt in (1, 2):
        path.touch()
        os.truncate(path, done)
        os.truncate(path, total)
        with ThreadPoolExecutor(CONNECTIONS) as pool:
            parts = [pool.submit(fetch_range, url, path, start, min(start + PART, total))
                     for start in range(done, total, PART)]
            for part in parts:
                part.result()
        if sha1_of(path) == expected:
            print("downloaded", path.name, total, flush=True)
            return
        print("checksum mismatch", path.name, "attempt", attempt, flush=True)
        done = 0
    raise SystemExit(f"could not download {url}")


ARCHIVE_NAME = re.compile(r"^[A-Za-z0-9][A-Za-z0-9._+-]*\.7z$")


def safe_archive_path(downloads, file):
    # The name comes from the remote listing: a plain file name only, kept
    # inside the download folder.
    if not ARCHIVE_NAME.match(file) or ".." in file:
        raise SystemExit(f"refusing archive name from the listing: {file!r}")
    path = (downloads / file).resolve()
    if path.parent != downloads.resolve():
        raise SystemExit(f"archive would leave the download folder: {file!r}")
    return path


def check_members(names, destination):
    root = destination.resolve()
    for name in names:
        target = (root / name).resolve()
        if os.path.isabs(name) or (target != root and root not in target.parents):
            raise SystemExit(f"archive member escapes the destination: {name!r}")


def extract(archive, destination):
    destination.mkdir(parents=True, exist_ok=True)
    try:
        import py7zr
    except ImportError:
        tool = shutil.which("7z")
        command = ([tool, "x", "-y", f"-o{destination}", str(archive)] if tool
                   else ["tar", "-xf", str(archive), "-C", str(destination)])
        subprocess.run(command, check=True, stdout=subprocess.DEVNULL)
    else:
        with py7zr.SevenZipFile(archive) as package:
            check_members(package.getnames(), destination)
            package.extractall(destination)
    print("extracted", archive.name, flush=True)


def prefix_of(destination):
    return next(destination.rglob("bin/qmake*")).parent.parent


def main():
    if len(sys.argv) != 2 or sys.argv[1] not in PLATFORMS:
        raise SystemExit(__doc__)
    platform = sys.argv[1]
    repository, folder, arch = PLATFORMS[platform]
    base = f"https://download.qt.io/online/qtsdkrepository/{repository}/desktop/qt6_{PACKED}/{folder}"
    listing = read(base + "/Updates.xml")
    # The listing never declares entities; refusing a DTD closes that XML attack surface.
    if b"<!DOCTYPE" in listing or b"<!ENTITY" in listing:
        raise SystemExit("unexpected DTD in the repository listing")
    updates = ET.fromstring(listing)
    names = (f"qt.qt6.{PACKED}.{arch}", f"qt.qt6.{PACKED}.addons.qtshadertools.{arch}")
    downloads = SDK / "downloads" / platform
    destination = SDK / platform
    downloads.mkdir(parents=True, exist_ok=True)

    archives = []
    for package in updates.findall("PackageUpdate"):
        name = package.findtext("Name")
        if name not in names:
            continue
        for file in (package.findtext("DownloadableArchives") or "").split(", "):
            if file.startswith(WANTED):
                path = safe_archive_path(downloads, file)
                download(f"{base}/{name}/{package.findtext('Version')}{file}", path)
                archives.append(path)
    if not archives:
        raise SystemExit("the repository listed no matching archives")

    # The ICU archive holds bare libraries that belong next to Qt's own, so it goes last.
    for archive in sorted(archives, key=lambda item: item.name.startswith("icu-")):
        icu = archive.name.startswith("icu-")
        extract(archive, prefix_of(destination) / "lib" if icu else destination)
    print("Qt prefix:", prefix_of(destination), flush=True)


if __name__ == "__main__":
    main()
