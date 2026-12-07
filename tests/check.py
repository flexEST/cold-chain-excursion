"""CLI contract checks; unittest-free so only stdlib Python is required."""
import pathlib
import subprocess
import sys
import tempfile

exe = pathlib.Path(sys.argv[1]).resolve()

def check(rows, args, code, *expected):
    with tempfile.TemporaryDirectory() as directory:
        path = pathlib.Path(directory) / "sample.csv"
        path.write_bytes(rows.encode("ascii"))
        proc = subprocess.run([str(exe), str(path), *map(str, args)],
                              capture_output=True, text=True)
    assert proc.returncode == code, (proc.returncode, proc.stdout, proc.stderr)
    for item in expected:
        assert item in proc.stdout + proc.stderr, item
    if code == 2:
        assert not proc.stdout, proc.stdout

hdr = "epoch_s,temp_c\n"
default = (0, 100, 2, 8, 25, 30, 50, 20)
check(hdr + "0,2\n25,8\n50,4\n75,4\n", default, 0, "0,100,ok,100")
check(hdr + "0,4\n25,9\n50,1\n75,4\n", default, 1,
      "duration_s=50", "finding=continuous_excursion_over_budget")
check(hdr + "0,9\n25,4\n50,1\n75,9\n", default, 1, "finding=total_outside_over_budget")
check(hdr + "20,4\n60,4\n", default, 1, "0,20,missing,20", "missing_s=50",
      "decision=INSUFFICIENT_EVIDENCE")
check(hdr + "0,9\n40,9\n", (0, 65, 2, 8, 25, 25, 50, 15), 0,
      "25,40,missing,15", "max_excursion_s=25")
check(hdr + "0,4\n60,9\n", (20, 60, 2, 8, 25, 30, 50, 35), 0,
      "20,25,ok,5", "25,60,missing,35")
check(hdr, default, 1, "0,100,missing,100")
check(hdr + "1,4\n1,2\n", default, 2, "row 3", "timestamps")
check(hdr + "2,4\n1,2\n", default, 2, "row 3", "timestamps")
check(hdr + "1,NaN\n", default, 2, "invalid temperature")
check(hdr + "1,4,5\n", default, 2, "invalid temperature")
check("epoch_s,temp_c\r\n0,2\r\n25,8\r\n", (0, 50, 2, 8, 25, 0, 0, 0),
      0, "0,50,ok,50")
print("12 CLI scenarios passed")
