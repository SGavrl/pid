"""Deterministic simulator regression suite. Use --update only after visual review."""
from pathlib import Path
import subprocess, sys, struct
gold=Path("tests/golden")
gold.mkdir(exist_ok=True)
cases={name:[] for name in "empty one three six permission failure subagent disconnect overflow".split()}
cases.update({"completion":["--at","3980"],"exit":["--demo","completion","--at","5980"],
              "aisle":["--demo","six","--at","8300"],"after":["--demo","completion","--at","8000"]})
for scene in ["garden", "lodge", "orbit"]:
    cases[scene]=["--demo","six","--scene",scene]
cases.update({
    "garden-night":["--demo","disconnect","--scene","garden"],
    "garden-error":["--demo","failure","--scene","garden","--at","2800"],
    "garden-arrival":["--demo","six","--scene","garden","--at","460"],
    "orbit-completion":["--demo","completion","--scene","orbit","--at","3980"],
    "orbit-empty":["--demo","disconnect","--scene","orbit"],
    "lodge-night":["--demo","disconnect","--scene","lodge"],
})
for face,clock in [("plain","22:48"),("lake","22:48"),("sunrise","07:15")]:
    cases["clock-"+face]=["--demo","six","--clock",face,"--time",clock]
cases["clock-set"]=["--demo","six","--clock","plain","--time","unset"]
cases["saver"]=["--demo","six","--view","saver","--time","22:48"]
for view in ["terminal","stats","settings","details","scenes"]:
    cases[view]=["--demo","six","--view",view]
fail=[]
for label, options in cases.items():
    pic=Path("build")/(label+".png")
    args=options if "--demo" in options else ["--demo",label,*options]
    subprocess.run(["build/pid-sim",*args,"--screenshot",pic],stdin=subprocess.DEVNULL,check=True)
    raw=pic.read_bytes()
    assert struct.unpack(">II",raw[16:24])==(800,480)
    ref=gold/pic.name
    if "--update" in sys.argv:
        ref.write_bytes(raw)
    elif not ref.exists() or raw!=ref.read_bytes():
        fail.append(label)
if fail:
    raise SystemExit(f"Review changed frames in build/ for {fail}")
print(f"{len(cases)} reference frames verified")
