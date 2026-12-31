"""Boot the linked MOS program on a disposable Fab Agon Emulator SD card."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time


COMMANDS = [
    "suite report",
    'moscheck copy "two words" < input.txt > copy.txt',
    "moscheck append >>copy.txt",
    'moscheck copy "two words" >again.txt <input.txt',
    "moscheck streams",
    "moscheck normal",
    "moscheck exit",
    "moscheck quick",
    "moscheck direct",
    "moscheck aborted",
    "mkdir finished",
]

# Compare physical bytes independently of libc's text-mode decoder.
COPY = b"[two words]\r\nalpha\r\nbeta:end\r\nclosed\r\n"
EXPECTED = {
    "edit.bin": b"abXde",
    "written.txt": b"\r\none\r\ntwo\r\na\r\nb\r\n",
    "raw.bin": b"\0\n\r\n\xff\xff",
    "copy.txt": COPY + b"appended\r\n",
    "again.txt": COPY,
    "out.txt": b"first=alpha\r\n",
    "err.txt": b"error\r\nblock\r\n",
    "other.txt": b"second\r\n",
    "normal": b"MZN0CAA",
    "exit": b"MZN1CAA",
    "quick": b"MRQ",
    "direct": b"M",
    "aborted": b"M",
}


def create_image(sd, image):
    try:
        from pyfatfs.PyFat import PyFat
        from pyfatfs.PyFatFS import PyFatFS
    except ImportError as exc:
        sys.exit(f"FAT32 mode needs pyfatfs and its dependencies: {exc}")
    with image.open("xb") as file:
        file.truncate(64 * 1024 * 1024)
    volume = PyFat()
    volume.mkfs(str(image), fat_type=PyFat.FAT_TYPE_FAT32)
    volume.close()
    with PyFatFS(str(image)) as fs:
        fs.makedir("bin")
        for path in sd.rglob("*"):
            if path.is_file():
                fs.writebytes(path.relative_to(sd).as_posix(), path.read_bytes())


def poll_image(image, sd):
    from pyfatfs._exceptions import PyFATException
    try:
        return read_image(image, sd)
    except PyFATException:
        # A directory entry can become visible before its cluster chain.
        # Retry only during polling. The final read must succeed.
        return False


def read_image(image, sd, final=False):
    # Reopen read-only for each poll, as MOS updates the FAT and directory.
    from pyfatfs.PyFatFS import PyFatFS
    with PyFatFS(str(image), read_only=True) as fs:
        names = {name.lower(): name for name in fs.listdir("/")}
        if "result.txt" in names:
            (sd / "result.txt").write_bytes(fs.readbytes(names["result.txt"]))
        if final:
            for name in EXPECTED:
                if name in names:
                    (sd / name).write_bytes(fs.readbytes(names[name]))
        return "finished" in names and fs.isdir(names["finished"])


def run(emulator, binary, probe, timeout=30, fat32=False):
    executable = shutil.which(emulator)
    if not executable:
        sys.exit("Set FAB to the path of fab-agon-emulator")
    exe = Path(executable).resolve()
    with tempfile.TemporaryDirectory(prefix="agon-test-") as directory:
        root = Path(directory).resolve()
        sd = root / "card"
        sd.mkdir()
        image = root / "card.img"
        (sd / "bin").mkdir()
        shutil.copyfile(binary, sd / "bin/suite.bin")
        shutil.copyfile(probe, sd / "bin/moscheck.bin")
        (sd / "seek.bin").write_bytes(bytes(range(256))*256 + bytes(range(3)))
        (sd / "mixed.txt").write_bytes(b"ab\r\nc\n\rd\r\r\ne\r")
        (sd / "empty.bin").write_bytes(b"")
        (sd / "input.txt").write_bytes(b"alpha\r\nbeta")
        (sd / "copy.txt").write_bytes(b"stale" * 20)
        commands = COMMANDS.copy()
        if fat32:
            commands[0] += " fat32"
        (sd / "autoexec.txt").write_bytes(("\r\n".join(commands) + "\r\n").encode())
        result = sd / "result.txt"
        env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy")
        command = [str(exe), "--renderer", "sw", "-u"]
        if fat32:
            create_image(sd, image)
            command.extend(["--sdcard-img", str(image)])
        else:
            command.extend(["--sdcard", str(sd)])
        # Fab looks for its firmware relative to the installation directory.
        finished = False
        with subprocess.Popen(command, cwd=exe.parent, env=env) as process:
            try:
                deadline = time.monotonic() + timeout
                while True:
                    finished = poll_image(image, sd) if fat32 else (sd / "finished").is_dir()
                    if finished:
                        break
                    # A nonzero program exit stops autoexec before mkdir.
                    if result.exists() and re.search(
                        rb"DONE [0-9]+ checks [1-9][0-9]* failures\r?\n", result.read_bytes()
                    ):
                        break
                    if process.poll() is not None:
                        sys.exit("Emulator exited before MOS finished")
                    if time.monotonic() >= deadline:
                        sys.exit("Timed out waiting for MOS")
                    time.sleep(0.3 if fat32 else 0.1)
            finally:
                if process.poll() is None:
                    process.terminate()
                    try:
                        process.wait(timeout=2)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait()
                if fat32:
                    if not read_image(image, sd, final=True) and finished:
                        sys.exit("FAT32 completion marker missing after shutdown")
                report = result.read_text(errors="replace") if result.exists() else ""
                print(report, end="")
        lines = report.splitlines()
        if not lines or not re.fullmatch(r"DONE [1-9][0-9]* checks 0 failures", lines[-1]):
            sys.exit("Suite failed or report incomplete")
        if not finished:
            sys.exit("MOS completion marker missing")
        required = {
            "positioning", "text_io", "eof_io",
            "integers", "files", "math_testsf", "math_tests", "math_testsl",
            "integer_limits", "real_limits", "string_edges", "fragmented_heap", "heap_stress",
        }
        if fat32:
            required.add("fat_growth")
        if not required.issubset(lines):
            sys.exit("Missing groups: " + ", ".join(sorted(required.difference(lines))))
        if any(line.startswith("FAIL") for line in lines):
            sys.exit("Unexpected failure in report")
        errors = []
        for name, expected in EXPECTED.items():
            path = sd / name
            actual = path.read_bytes() if path.is_file() else None
            if actual != expected:
                errors.append(f"{name}: expected {expected!r}, got {actual!r}")
        if errors:
            sys.exit("\n".join(errors))
        print(f"MOS: {len(EXPECTED)} file and exit traces matched")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("emulator")
    parser.add_argument("binary")
    parser.add_argument("probe")
    parser.add_argument("--fat32", action="store_true")
    run(**vars(parser.parse_args()))
