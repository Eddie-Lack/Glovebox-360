#!/usr/bin/env python3
"""Makes the archives that tests/net/update_test.c unpacks: good ones made as the release workflow makes them (zip -r,
tar czf) and by Python, and hostile ones that the readers must refuse.

    tests/net/update_archives.py OUTDIR

A name that starts with "good" must unpack; one that starts with "bad" must be refused. Every hostile entry that
could land outside the folder is named escaped.txt. The files hold no game data.
"""
import io
import os
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
import zipfile
import zlib

# Over 100 characters with its top folder: tar writes it as a GNU long name. Short enough for Windows paths.
LONG = "packs/" + "a-very-long-folder-name-for-the-tar-reader/" * 2 + "file-with-a-long-name.txt"


def tree(root):
    """The program's folder of a made-up release."""
    os.makedirs(os.path.join(root, "packs", "one"), exist_ok=True)
    os.makedirs(os.path.dirname(os.path.join(root, LONG)), exist_ok=True)
    with open(os.path.join(root, "g64-build.txt"), "w") as f:
        f.write("glover-forge-linux.tar.gz\n")
    with open(os.path.join(root, "g64coopdx"), "wb") as f:
        f.write(b"#!/bin/sh\necho new\n")
    os.chmod(os.path.join(root, "g64coopdx"), 0o755)
    with open(os.path.join(root, "packs", "one", "pack.txt"), "w") as f:
        f.write("name=One\n" * 300)
    with open(os.path.join(root, LONG), "w") as f:
        f.write("long\n")
    with open(os.path.join(root, "empty.txt"), "w") as f:
        pass


def zip_bytes(entries):
    """A zip from (name, data, unix mode or None, deflate) tuples."""
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w") as z:
        for name, data, mode, deflate in entries:
            info = zipfile.ZipInfo(name)
            info.compress_type = zipfile.ZIP_DEFLATED if deflate else zipfile.ZIP_STORED
            if mode is not None:
                info.create_system = 3
                info.external_attr = mode << 16
            z.writestr(info, data)
    return buf.getvalue()


def tar_bytes(members, fmt=tarfile.GNU_FORMAT):
    """A tar.gz from (TarInfo, data or None) pairs."""
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w:gz", format=fmt) as t:
        for info, data in members:
            if data is not None:
                info.size = len(data)
                t.addfile(info, io.BytesIO(data))
            else:
                t.addfile(info)
    return buf.getvalue()


def info(name, kind=tarfile.REGTYPE, mode=0o644, link=""):
    i = tarfile.TarInfo(name)
    i.type = kind
    i.mode = mode
    i.linkname = link
    return i


def main():
    out = os.path.abspath(sys.argv[1])
    os.makedirs(out, exist_ok=True)
    work = tempfile.mkdtemp(prefix="update-archives-")
    try:
        root = os.path.join(work, "glover-forge-linux")
        tree(root)
        # As the workflow makes them: tar czf with the top folder, and zip -r inside the folder.
        subprocess.check_call(["tar", "czf", os.path.join(out, "good-gnu.tar.gz"), "glover-forge-linux"], cwd=work)
        subprocess.check_call(["zip", "-q", "-r", os.path.join(out, "good-info.zip"), "."], cwd=root)
        with open(os.path.join(out, "good-pax.tar.gz"), "wb") as f:
            buf = io.BytesIO()
            with tarfile.open(fileobj=buf, mode="w:gz", format=tarfile.PAX_FORMAT) as t:
                t.add(root, arcname="glover-forge-linux")
            f.write(buf.getvalue())
        good = [("g64-build.txt", b"glover-forge-windows.zip\n", None, False), ("sub/", b"", None, False),
                ("sub/a.txt", b"stored", None, False), ("sub/b.txt", b"deflated " * 100, None, True)]
        with open(os.path.join(out, "good-python.zip"), "wb") as f:
            f.write(zip_bytes(good))

        bad = {}
        bad["bad-dotdot.zip"] = zip_bytes([("../escaped.txt", b"x", None, False)])
        bad["bad-dotdot-inner.zip"] = zip_bytes([("a/../../escaped.txt", b"x", None, False)])
        bad["bad-absolute.zip"] = zip_bytes([("/tmp/escaped.txt", b"x", None, False)])
        bad["bad-backslash.zip"] = zip_bytes([("..\\escaped.txt", b"x", None, False)])
        bad["bad-drive.zip"] = zip_bytes([("C:escaped.txt", b"x", None, False)])
        bad["bad-symlink.zip"] = zip_bytes([("escaped.txt", b"/etc/passwd", 0o120777, False)])
        bad["bad-device-name.zip"] = zip_bytes([("CON.txt", b"x", None, False)])
        bad["bad-duplicate.zip"] = zip_bytes([("a.txt", b"x", None, False), ("A.TXT", b"y", None, False)])
        bad["bad-empty-part.zip"] = zip_bytes([("a//escaped.txt", b"x", None, False)])
        z = bytearray(zip_bytes([("a.txt", b"hello hello hello", None, True)]))
        # The central directory's size of the file, made larger: the inflated data must match it.
        cd = z.rfind(b"PK\x01\x02")
        struct.pack_into("<I", z, cd + 24, 1000)
        bad["bad-size.zip"] = bytes(z)
        z = bytearray(zip_bytes([("a.txt", b"hello", None, False)]))
        cd = z.rfind(b"PK\x01\x02")
        struct.pack_into("<I", z, cd + 16, 12345)
        bad["bad-crc.zip"] = bytes(z)
        z = bytearray(zip_bytes([("a.txt", b"hello", None, False)]))
        cd = z.rfind(b"PK\x01\x02")
        struct.pack_into("<H", z, cd + 8, 1)
        struct.pack_into("<H", z, 6, 1)
        bad["bad-encrypted.zip"] = bytes(z)
        z = bytearray(zip_bytes([("a.txt", b"hello", None, False)]))
        cd = z.rfind(b"PK\x01\x02")
        struct.pack_into("<I", z, cd + 20, 0xFFFFFFFF)
        bad["bad-zip64.zip"] = bytes(z)
        bad["bad-truncated.zip"] = zip_bytes(good)[:-30]
        bad["bad-not-an-archive.zip"] = b"this is not a zip file at all"

        bad["bad-dotdot.tar.gz"] = tar_bytes([(info("../escaped.txt"), b"x")])
        bad["bad-absolute.tar.gz"] = tar_bytes([(info("/tmp/escaped.txt"), b"x")])
        bad["bad-symlink.tar.gz"] = tar_bytes([(info("escaped.txt", tarfile.SYMTYPE, 0o777, "/etc/passwd"), None)])
        bad["bad-symlink-then-file.tar.gz"] = tar_bytes(
            [(info("d", tarfile.SYMTYPE, 0o777, ".."), None), (info("d/escaped.txt"), b"x")])
        bad["bad-hardlink.tar.gz"] = tar_bytes([(info("escaped.txt", tarfile.LNKTYPE, 0o644, "/etc/passwd"), None)])
        bad["bad-device.tar.gz"] = tar_bytes([(info("escaped.txt", tarfile.CHRTYPE), None)])
        bad["bad-fifo.tar.gz"] = tar_bytes([(info("escaped.txt", tarfile.FIFOTYPE), None)])
        bad["bad-long-dotdot.tar.gz"] = tar_bytes([(info("a" * 120 + "/../../escaped.txt"), b"x")])
        bad["bad-pax-dotdot.tar.gz"] = tar_bytes([(info("x" * 120 + "/../../../escaped.txt"), b"x")],
                                                 tarfile.PAX_FORMAT)
        bad["bad-duplicate.tar.gz"] = tar_bytes([(info("a.txt"), b"x"), (info("a.txt"), b"y")])
        good_tar = open(os.path.join(out, "good-gnu.tar.gz"), "rb").read()
        bad["bad-trailing.tar.gz"] = good_tar + b"more"
        bad["bad-truncated.tar.gz"] = good_tar[: len(good_tar) // 2]
        raw = bytearray(zlib.decompress(good_tar, 16 + zlib.MAX_WBITS))
        raw[148] ^= 1  # the first header's checksum
        bad["bad-checksum.tar.gz"] = gzip_bytes(bytes(raw))
        bad["bad-not-an-archive.tar.gz"] = gzip_bytes(b"not a tar" * 100)
        for name, data in bad.items():
            with open(os.path.join(out, name), "wb") as f:
                f.write(data)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    return 0


def gzip_bytes(data):
    c = zlib.compressobj(6, zlib.DEFLATED, 16 + zlib.MAX_WBITS)
    return c.compress(data) + c.flush()


if __name__ == "__main__":
    sys.exit(main())
