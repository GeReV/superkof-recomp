"""Run a DOS program unattended in DOSBox-X, without a window and without sound."""
import os
import signal
import subprocess
from pathlib import Path

RE = Path(os.environ.get("SUPERKOF_DECOMP") or Path(__file__).resolve().parents[2] / "superkof-decomp").resolve()
DOSBOX = Path(os.environ.get("DOSBOX_X") or RE / "toolchain" / "dosbox-x" / "dosbox-x")


class DosError(Exception):
    pass


def run(folder: Path, *commands: str, cycles: int | str = "max", seconds: float = 300, keys: str | None = None,
        settings: tuple[str, ...] = ()) -> str:
    """Run commands in folder, which is drive C. Returns what they printed to standard output.

    cycles: instructions a millisecond, or "max". ("fixed 25000" would silently mean 3000.)
    keys: arguments for DOSBox-X's AUTOTYPE, which types while the commands run: "-w 2 -p 0.3 right enter".
    Raises DosError if the commands do not end in time."""
    for name in ("OUT.TXT", "DONE.TXT"):
        (folder / name).unlink(missing_ok=True)
    lines = ["@ECHO OFF", *([f"AUTOTYPE {keys} > NUL"] if keys else []),
             *(f"{command} >> C:\\OUT.TXT" for command in commands), "ECHO done> C:\\DONE.TXT", "EXIT"]
    (folder / "RUN.BAT").write_bytes("".join(f"{line}\r\n" for line in lines).encode("ascii"))
    options = [part for setting in (f"cycles={cycles}", f"core={'dynamic' if cycles == 'max' else 'normal'}", *settings)
               for part in ("-set", setting)]
    process = subprocess.Popen(
        [str(DOSBOX), "-defaultconf", "-nopromptfolder", "-nogui", "-silent", *options, "-c", f"mount c {folder}", "-c",
         "c:", "-c", "RUN.BAT"],
        env={**os.environ, "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}, cwd=folder,
        stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
    try:
        process.wait(timeout=seconds)
    except subprocess.TimeoutExpired:
        raise DosError(f"still running after {seconds} s; so far it printed: {printed(folder)!r}") from None
    finally:
        if process.poll() is None:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait()
    if not (folder / "DONE.TXT").exists():
        raise DosError(f"DOSBox-X ended before the program did; it printed: {printed(folder)!r}")
    return printed(folder)


def printed(folder: Path) -> str:
    path = folder / "OUT.TXT"
    return path.read_bytes().decode("cp437").replace("\r\n", "\n").strip() if path.exists() else ""
