#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Prove the frame/TE probe writer emits exactly the audited set.

Runs the real `stock_frame_probes` from stock-composer-frame.sh against a mock
tracefs and checks the rendered kprobe lines: count, name, symbol, argument
shape per tag (Z five fields, H two 8-bit, E/C one 8-bit, default two 32-bit,
TE rows their own a.. args), plus the failure path when the tracefs write fails.
"""
import os
import re
import subprocess
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
SCRIPT = HERE / "stock-composer-frame.sh"

source = SCRIPT.read_text()
tail = source[source.index("frame_tool() {"):]
end = tail.index("\n}\n", tail.index("stock_frame_probes() {"))
probes = tail[:end + 3]

te = re.search(r"stock_te_sites='(.*?)'", source, re.S).group(1)
frame = re.search(r"stock_frame_sites='(.*?)'", source, re.S).group(1)
expected_te = [ln.split()[0] for ln in te.splitlines() if ln.split()]
expected_frame = [s.split(":")[0] for s in frame.split()]

# Verify argument shape in the rendered probes, independently of the shell table.
PUT_SITES = {
    "gte_vo_dup": ["a=%x8:x32"], "gte_vo_pending": ["a=%x8:x32"],
    "gte_vo_cancel": ["a=%x9:x32"], "gte_vo_enabled": ["a=%x8:x32"],
    **{f"gte_vo_{c}": ["a=%x0:x32"] for c in ("queue", "get", "temp", "worker_ret", "final_ret")},
    "gte_pm_active": ["a=%x0:x32"], "gte_pm_queue": [], "gte_pm_worker": [],
    **{f"gte_pc_{c}": ["a=%x1:x32"] for c in "abcdefghijklmno"},
    "gte_rp_put": ["a=%x1:x32"],
    "gte_rp_raw": ["a=%x0:x32"],
    "gte_rp_norm": ["a=%x0:x32"],
    "gte_rp_rs": ["a=%x1:x32"], "gte_rp_re": ["a=%x0:x32"],
    "gte_rp_ds": ["a=%x1:x32"], "gte_rp_de": ["a=%x0:x32"],
    "gte_rp_os": ["a=%x1:x32"], "gte_rp_oe": ["a=%x0:x32"],
}

BARE = set("FWGI")
OCTET = set("EC")
PAIR = set("LDBSPAMNORTXV")
SHAPES = {t: [] for t in BARE} | {t: ["arg"] for t in OCTET} | \
         {t: ["arg", "val"] for t in PAIR}
SHAPES["Z"] = ["word", "status", "offset", "one", "two"]
SHAPES["H"] = ["arg", "val"]


def render(root, ok=True, lose=None, bb=None):
    events = Path(root) / "kprobe_events"
    if ok:
        events.touch()
    else:
        events.mkdir()
    path = os.environ["PATH"]
    if lose:
        shim = Path(root) / "bin"
        shim.mkdir(exist_ok=True)
        (shim / "grep").write_text(
            f'#!/bin/sh\ncase " $* " in *"/{lose} "*) exit 1;; esac\nexec /usr/bin/grep "$@"\n')
        (shim / "grep").chmod(0o755)
        path = f"{shim}:{path}"
    env = {"composer_tracefs": root, "stock_te_sites": te, "stock_frame_sites": frame,
           "PATH": path}
    if bb:
        env["bb"] = bb
    script = probes + '\nstock_frame_probes\n'
    result = subprocess.run(["sh", "-c", script], env=env, text=True, capture_output=True)
    return result, (events.read_text() if ok else "")


# Pinned totals: the writer renders whatever the tables hold, so a silently
# dropped or added row needs an independent number to fail against.
assert (len(expected_te), len(expected_frame)) == (164, 21), (len(expected_te), len(expected_frame))

with tempfile.TemporaryDirectory() as tmp:
    result, text = render(tmp)
    assert result.returncode == 0, result.stderr
    lines = text.splitlines()
    assert len(lines) == 187, len(lines)

    seen_te = [ln.split()[0].split("/gte_")[1] for ln in lines if "/gte_" in ln]
    seen_frame = [ln.split()[0].split("/grc_")[1] for ln in lines if "/grc_" in ln]
    assert seen_te == expected_te, "TE registration order differs"
    assert seen_frame == expected_frame + ["pending", "mode"], "frame registration order differs"


    observed = {}
    for line in lines:
        assert re.fullmatch(r"p:grizzly_frame/(gte|grc)_[A-Za-z_]+ +\S+.*", line), line
        if "/grc_" in line:
            tag, target, *args = line.split()
            if tag.endswith("/grc_mode"):
                assert target == "drm_atomic_set_mode_prop_for_crtc" and args == ["blob=%x1:x64"]
                continue
            if tag.endswith("/grc_pending"):
                assert target == "vs_drm:dc_hw_get_be_interrupt+0x98"
                assert args == ["value=%x0:x32", "bank=%x21:x32"]
                continue
            symbol = target.split(":", 1)[1]
            assert symbol.split("+0x")[0] in {
                "vs_dc_enable", "vs_dc_commit", "dc_hw_enable_shadow_register",
                "dc_hw_start_trigger", "dc_hw_get_be_interrupt", "online_trigger",
                "vs_crtc_enable_vblank", "vs_drm_vblank_enable_work_thread",
                "vs_dc_enable_vblank", "dc_hw_enable_vblank_irqs", "dc_be_isr",
            }, symbol
            want = SHAPES[tag.split("/grc_")[1]]
            assert [a.split("=")[0] for a in args] == want, (tag, args)
            for arg in args:
                assert re.fullmatch(r"\w+=%x\d+:x(8|32|64)", arg), arg
        else:
            name, target, *args = line.split()
            tag = name.split("/")[-1]
            if tag in PUT_SITES:
                observed[tag] = args
            assert "+0x" in target, target
            for arg in args:
                assert re.fullmatch(r"[a-e]=%x\d+:x(32|64)", arg), arg

    assert observed == PUT_SITES, observed

    # A pre-populated file must not disturb the delta check, and the audited
    # count must match the tables exactly.
    with tempfile.TemporaryDirectory() as dirty:
        events = Path(dirty) / "kprobe_events"
        events.write_text("p:grizzly_frame/stale vs_drm:x+0x0\n" * 3)
        result, text = render(dirty)
        assert result.returncode == 0, result.stderr
        assert len(text.splitlines()) == 3 + 187

    count = subprocess.run(["sh", "-c", probes + '\nstock_frame_site_count'],
                           env={"stock_te_sites": te, "stock_frame_sites": frame,
                                "PATH": os.environ["PATH"]},
                           text=True, capture_output=True)
    assert count.stdout == str(187), count.stdout

    bad, _ = render(tempfile.mkdtemp(), ok=False)
    assert bad.returncode == 1, bad.returncode

    # With busybox set, the count/name helpers must go through it.
    with tempfile.TemporaryDirectory() as bbdir:
        marker = Path(bbdir) / "used"
        shim = Path(bbdir) / "bb"
        shim.write_text(f'#!/bin/sh\necho "$*" >> {marker}\nexec "$@"\n')
        shim.chmod(0o755)
        result, _ = render(tempfile.mkdtemp(), bb=str(shim))
        assert result.returncode == 0, result.stderr
        assert marker.exists() and "wc -l" in marker.read_text(), marker

    # A silently lost registration must fail on the name check, not the count.
    for name in (*PUT_SITES, "gte_rp_sync", "gte_rp_fegot", "gte_lp_enter", "gte_lp_hop", "gte_dx_read", "gte_dx_second", "gte_fs_fake", "gte_pm_begin", "gte_ph_gate", "gte_ph_write_ms", "gte_clear", "grc_pending", "grc_mode"):
        lost, text = render(tempfile.mkdtemp(), lose=name)
        assert lost.returncode == 1, lost.returncode
        assert len(text.splitlines()) == 187

    # Cleanup must disarm exactly what arming could have registered.
    with tempfile.TemporaryDirectory() as clean:
        root = Path(clean)
        (root / "kprobe_events").write_text("")
        (root / "uprobe_events").write_text("")
        ring = root / "instances/grizzly_frame"
        for sub in ("events",):
            (ring / sub).mkdir(parents=True)
        (ring / "tracing_on").write_text("1")
        (ring / "events/enable").write_text("1")
        trigger = ring / "events/power_controller/send_mail_mbfs/trigger"
        entry = ring / "events/rpm/rpm_resume/trigger"
        entry.parent.mkdir(parents=True)
        entry.write_text('stacktrace if name == "genpd:0:f600000.dc9x00"\n')
        trigger.parent.mkdir(parents=True)
        trigger.write_text("stacktrace if pm_resource_id == 515\n")
        shim = root / "bb"
        shim.write_text("#!/bin/sh\nexec \"$@\" >/dev/null 2>&1 || true\n")
        shim.chmod(0o755)
        (root / "instances").mkdir(exist_ok=True)
        body = "stock_frame_site_names() {" + source.split("stock_frame_site_names() {", 1)[1] \
            .split("\n}\n", 1)[0] + "\n}\n"
        cleanup = source.split("stock_frame_cleanup() (", 1)[1].split("\n)\n", 1)[0]
        script = (body + "stock_frame_cleanup() (\n" + cleanup + "\n)\nframe_owned=yes\n"
                  "stock_frame_cleanup\n")
        env = {"composer_tracefs": clean, "bb": str(shim), "stock_te_sites": te,
               "stock_frame_sites": frame, "PATH": os.environ["PATH"]}
        done = subprocess.run(["sh", "-c", script], env=env, capture_output=True, text=True)
        assert done.returncode == 0, done.stderr
        assert entry.read_text().strip() == "!stacktrace"
        assert trigger.read_text().strip() == "!stacktrace"
        disarmed = (root / "kprobe_events").read_text()
        for name in [f"gte_{n}" for n in expected_te] + [f"grc_{c}" for c in expected_frame]:
            assert f"-:grizzly_frame/{name}" in disarmed, name
        lines = [ln for ln in disarmed.splitlines() if ln.startswith("-:")]
        assert len(lines) == 187, lines[-3:]
        # Without ownership cleanup must leave the kernel files alone.
        (root / "kprobe_events").write_text("p:x/y z+0x1 \n")
        entry.write_text("other\n")
        trigger.write_text("foreign\n")
        env.pop("frame_owned", None)
        unowned = subprocess.run(["sh", "-c", script.replace("frame_owned=yes\n", "")],
                                 env=env, capture_output=True, text=True)
        assert unowned.returncode == 0, unowned.stderr
        assert (root / "kprobe_events").read_text() == "p:x/y z+0x1 \n"
        assert entry.read_text() == "other\n"
        assert trigger.read_text() == "foreign\n"

        uprobe = (root / "uprobe_events").read_text()
        assert "mode" in uprobe and "returned" in uprobe and "submit" in uprobe

    # Arm path: kallsyms gate, IRQ discovery, ring creation, enable order.
    with tempfile.TemporaryDirectory() as arm:
        root = Path(arm)
        (root / "kprobe_events").write_text("")
        (root / "uprobe_events").write_text("")
        (root / "instances").mkdir()
        (root / "events").mkdir()
        for sub in ("power_controller/send_mail_mbfs", "power_controller/recv_result_mbfs",
                    "rpm/rpm_resume", "rpm/rpm_status", "rpm/rpm_return_int",
                    "regmap/regmap_reg_read", "irq/irq_handler_entry", "irq/irq_handler_exit",
                    "dma_fence/dma_fence_init", "dma_fence/dma_fence_signaled"):
            (root / "events" / sub).mkdir(parents=True)
        for site in ("grizzly_binder/hal_init", "grizzly_binder/client_create",
                     "grizzly_binder/client_error_a", "grizzly_binder/client_error_b",
                     "grizzly_binder/client_ok"):
            (root / "events" / site).mkdir(parents=True)
        shim = root / "bb"
        shim.write_text("""#!/bin/sh
case "$1" in
  awk)
    case "$3" in
      /proc/kallsyms) exit 0 ;;
      /proc/interrupts) exec awk "$2" "$composer_tracefs/interrupts" ;;
    esac
    exec "$@" ;;
  mkdir) /bin/mkdir -p "$2/options" || exit 1
         /bin/cp -R "$(dirname "$2")/../events/." "$2/events/" || exit 1
         /bin/mkdir -p "$2/events/grizzly_frame" "$2/events/grizzly_frame/grc_mode"; exit 0 ;;
  rmdir) /bin/rmdir "$2"; exit $? ;;
esac
exec "$@"
""")
        shim.chmod(0o755)
        body = source[source.index("frame_tool() {"):]
        script = body + "stock_frame_arm\n"
        env = {"composer_tracefs": arm, "bb": str(shim), "stock_te_sites": te,
               "stock_frame_sites": frame, "PATH": os.environ["PATH"],
               "hal": "/grizzly-composer-root/vendor/bin/hw/x"}
        leaves = [(1, 4), (1, 9), (2, 9)] + [(2, n) for n in range(10, 29)]
        rows = [f"{439+i}: 0 0 GIA {pin} Level -dpu_multicast_aggr_{bank}@f46e0{bank*2}0 f600000.dc9x00:dpu_be@80000"
                for i, (bank, pin) in enumerate(leaves)]
        def interrupts(lines):
            (root / "interrupts").write_text("\n".join(lines) + "\n")

        for bad in (rows[1:], rows + rows[:1], rows[:3] + [rows[0].replace("439", "499")],
                    rows[:3] + [rows[3].replace("442", "439")]):
            interrupts(bad)
            assert subprocess.run(["sh", "-c", script], env=env, capture_output=True).returncode
        interrupts(rows[2::-1] + rows[3:])
        done = subprocess.run(["sh", "-c", script], env=env, capture_output=True, text=True)
        assert done.returncode == 0, done.stderr
        assert (root / "instances/grizzly_frame").is_dir()
        assert (root / "instances/grizzly_frame/tracing_on").read_text() == "1\n"
        assert (root / "instances/grizzly_frame/events/grizzly_frame/grc_mode/filter").exists()
        for event in ("send_mail_mbfs", "recv_result_mbfs"):
            vote = root / "instances/grizzly_frame/events/power_controller" / event
            assert (vote / "filter").read_text().strip() == (
                "pm_resource_id == 8 || (pm_resource_id >= 512 && pm_resource_id <= 517)")
            assert (vote / "enable").read_text().strip() == "1"
        ring = root / "instances/grizzly_frame"
        devices = ["f600000.dc9x00:dpu_be@80000", "f600000.dc9x00",
                   *(f"genpd:{i}:f600000.dc9x00" for i in range(4)),
                   "f7d8000.dsi2host", "f7c0000.dw_mipi_cdphy", "f190000.disp_smmu"]
        rpm = ring / "events/rpm"
        for event in ("rpm_resume", "rpm_status", "rpm_return_int"):
            assert (rpm / event / "filter").read_text().strip() == " || ".join(
                f'name == "{name}"' for name in devices)
            assert (rpm / event / "enable").read_text() == "1\n"
        trigger = ring / "events/power_controller/send_mail_mbfs/trigger"
        entry = rpm / "rpm_resume/trigger"
        assert set(root.rglob("trigger")) == {trigger, entry}
        assert entry.read_text().strip() == 'stacktrace if name == "genpd:0:f600000.dc9x00"'
        assert trigger.read_text().strip() == "stacktrace if pm_resource_id == 515"

        lane = root / "instances/grizzly_frame/events/regmap/regmap_reg_read"
        assert (lane / "filter").read_text().strip() == 'name == "f7d8000.dsi2host" && reg == 264'
        assert (lane / "enable").read_text().strip() == "1"
        assert len((root / "kprobe_events").read_text().splitlines()) == 187
        for event in ("irq_handler_entry", "irq_handler_exit"):
            actual = (root / f"instances/grizzly_frame/events/irq/{event}/filter").read_text()
            assert actual.strip() == " || ".join(f"irq == {n}" for n in range(439, 461))

        # Symbol rendering stays inside the owned instance. Neither
        # symbol option may silently fail while tracing continues.
        options = ring / "options"
        for name, value in (("sym-addr", "0"), ("sym-offset", "1"),
                            ("raw", "0"), ("context-info", "1")):
            assert list(root.rglob(name)) == [options / name]
            assert (options / name).read_text() == value + "\n"
        retry = body + "stock_frame_probes() { :; }\nstock_frame_enable\n"
        for knob in (options / "sym-addr", options / "sym-offset", trigger, entry,
                     options / "raw", options / "context-info",
                     rpm / "rpm_resume/filter", rpm / "rpm_status/enable"):
            saved = ring / (knob.name + ".saved")
            knob.rename(saved)
            knob.mkdir()
            (ring / "tracing_on").write_text("1\n")
            refused = subprocess.run(["sh", "-c", retry], env={**env, "composer_display_irq": "439"},
                                     capture_output=True, text=True)
            assert refused.returncode and knob.name in refused.stderr, refused
            assert (ring / "tracing_on").read_text() == "0\n"
            knob.rmdir()
            saved.rename(knob)

    # A pre-existing ring must make arm refuse (the enable would collide).
    with tempfile.TemporaryDirectory() as busy:
        root = Path(busy)
        (root / "kprobe_events").write_text("")
        (root / "uprobe_events").write_text("")
        (root / "instances").mkdir()
        for sub in ("power_controller/send_mail_mbfs", "power_controller/recv_result_mbfs",
                    "rpm/rpm_resume", "rpm/rpm_status", "rpm/rpm_return_int",
                    "regmap/regmap_reg_read", "irq/irq_handler_entry", "irq/irq_handler_exit",
                    "dma_fence/dma_fence_init", "dma_fence/dma_fence_signaled"):
            (root / "events" / sub).mkdir(parents=True)
        for site in ("hal_init", "client_create", "client_error_a",
                     "client_error_b", "client_ok", "grizzly_frame"):
            (root / f"events/grizzly_binder/{site}").mkdir(parents=True) if site != "grizzly_frame" else None
        (root / "events/grizzly_frame").mkdir()
        (root / "instances/grizzly_frame").mkdir()
        shim = (root / "bb")
        shim.write_text("#!/bin/sh\ncase \"$1\" in awk) exit 0;; esac\nexec \"$@\"\n")
        shim.chmod(0o755)
        env = {"composer_tracefs": busy, "bb": str(shim), "stock_te_sites": te,
               "stock_frame_sites": frame, "PATH": os.environ["PATH"]}
        refused = subprocess.run(["sh", "-c", source + "\nstock_frame_arm\n"],
                                 env=env, capture_output=True, text=True)
        assert refused.returncode == 1, refused.returncode

print(f"probe writer: {len(expected_te)} TE + {len(expected_frame)} frame + pending + mode rendered exactly")
