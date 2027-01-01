"""Run native checks from any directory. Set HOST_SANITIZE=1 on Linux."""
import os
from pathlib import Path
import subprocess
import sys

os.chdir(Path(__file__).resolve().parent)
build = Path("build/host").resolve()
build.mkdir(parents=True, exist_ok=True)
for counters in build.glob("*.gcda"):
    counters.unlink()
flags = ["-std=c11", "-Wall", "-Wextra", "-Werror", "-Wshadow", "-fanalyzer", "--coverage"]
if os.environ.get("HOST_SANITIZE"):
    flags += ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
firmware = Path("../Core/Src/main.c").read_text(encoding="utf8")
for test, section in [("sensor_math","math"), ("display","display"), ("manager","manager")]:
    unit = firmware.split(f"/* Monitor: {section} */")[1].split(f"/* End: {section} */")[0]
    fixture = Path(f"test_{test}.c").read_text()
    combined = build / f"test_{test}.c"
    combined.write_text(fixture.replace("/* Include monitored functions here */", unit))
    sources = [str(combined)]
    exe = build / (Path(sources[0]).stem + (".exe" if os.name == "nt" else ""))
    subprocess.run(["gcc", *flags, *sources, "-lm", "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
    print(exe.stem, "passed", flush=True)
for notes in sorted(build.glob("*.gcno")):
    subprocess.run(["gcov", "-n", str(notes)], check=True)
