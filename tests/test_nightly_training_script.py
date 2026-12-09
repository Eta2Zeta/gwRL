"""Unit tests for tools/nightly_campaign_training.sh (macOS nightly training scheduler)."""
from __future__ import annotations

import os
import plistlib
import stat
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "tools" / "nightly_campaign_training.sh"


class NightlyCampaignTrainingScriptTests(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.tmp = Path(self._tmp.name)
        self.runs_dir = self.tmp / "runs"
        self.agents_dir = self.tmp / "LaunchAgents"
        self.target = self.runs_dir / "fake-part"
        self.target.mkdir(parents=True)
        self.launched_marker = self.target / "LAUNCHED"
        self.launch_sh = self.target / "launch.sh"
        self.launch_sh.write_text(
            "#!/bin/bash\n"
            f"echo launched >> \"{self.launched_marker}\"\n"
            "echo 'keeper 999999'\n"
            "echo 'logger 999998'\n",
            encoding="utf-8",
        )
        self.launch_sh.chmod(self.launch_sh.stat().st_mode | stat.S_IXUSR)

    def tearDown(self):
        self._tmp.cleanup()

    def run_script(self, *args: str, extra_env: dict[str, str] | None = None) -> subprocess.CompletedProcess[str]:
        env = dict(os.environ)
        env.update({
            "GWRL_REPO_ROOT": str(ROOT),
            "GWRL_RUNS_DIR": str(self.runs_dir),
            "GWRL_LAUNCH_AGENTS_DIR": str(self.agents_dir),
        })
        if extra_env:
            env.update(extra_env)
        return subprocess.run(
            ["/bin/bash", str(SCRIPT), *args],
            capture_output=True,
            text=True,
            env=env,
        )

    def test_set_target_validation_and_persistence(self):
        bad = self.run_script("set-target", str(self.tmp / "does-not-exist"))
        self.assertNotEqual(bad.returncode, 0)

        no_launch = self.tmp / "no-launch"
        no_launch.mkdir()
        bad2 = self.run_script("set-target", str(no_launch))
        self.assertNotEqual(bad2.returncode, 0)

        ok = self.run_script("set-target", str(self.target))
        self.assertEqual(ok.returncode, 0, ok.stderr)
        self.assertEqual((self.runs_dir / "NIGHTLY_TARGET").read_text().strip(), str(self.target.resolve()))

    def test_render_plists_generates_valid_launchd_configs(self):
        res = self.run_script("render-plists")
        self.assertEqual(res.returncode, 0, res.stderr)

        start_plist = plistlib.loads((self.agents_dir / "com.gwrl.nightly-training-start.plist").read_bytes())
        stop_plist = plistlib.loads((self.agents_dir / "com.gwrl.nightly-training-stop.plist").read_bytes())

        self.assertEqual(start_plist["Label"], "com.gwrl.nightly-training-start")
        self.assertEqual(start_plist["StartCalendarInterval"], {"Hour": 23, "Minute": 0})
        self.assertTrue(start_plist["AbandonProcessGroup"])
        self.assertNotIn("RunAtLoad", start_plist)
        self.assertEqual(start_plist["ProgramArguments"][-1], "start")

        self.assertEqual(stop_plist["Label"], "com.gwrl.nightly-training-stop")
        self.assertEqual(stop_plist["StartCalendarInterval"], {"Hour": 5, "Minute": 0})
        self.assertFalse(stop_plist["AbandonProcessGroup"])
        self.assertNotIn("RunAtLoad", stop_plist)
        self.assertEqual(stop_plist["ProgramArguments"][-1], "stop")

    def test_time_window_guard_blocks_daytime_and_allows_nightly_window(self):
        self.assertEqual(self.run_script("set-target", str(self.target)).returncode, 0)

        for outside in ("07:45", "12:00", "22:59", "04:30"):
            res = self.run_script("start", extra_env={"GWRL_NOW_HM": outside})
            self.assertEqual(res.returncode, 0, res.stderr)
            self.assertIn("outside nightly window", res.stdout)
            self.assertFalse(self.launched_marker.exists(), f"Should not have launched at {outside}")

        for inside in ("23:00", "00:15", "04:29"):
            self.launched_marker.unlink(missing_ok=True)
            res = self.run_script("start", extra_env={"GWRL_NOW_HM": inside})
            self.assertEqual(res.returncode, 0, res.stderr)
            self.assertTrue(self.launched_marker.exists(), f"Should have launched at {inside}: {res.stdout}")

    def test_disable_failed_and_disk_guards(self):
        self.assertEqual(self.run_script("set-target", str(self.target)).returncode, 0)

        # Disabled guard
        self.assertEqual(self.run_script("disable").returncode, 0)
        res = self.run_script("start", extra_env={"GWRL_NOW_HM": "23:00"})
        self.assertEqual(res.returncode, 0)
        self.assertIn("NIGHTLY_DISABLED", res.stdout)
        self.assertFalse(self.launched_marker.exists())
        self.assertEqual(self.run_script("enable").returncode, 0)

        # FAILED sentinel guard
        (self.target / "FAILED").touch()
        res = self.run_script("start", extra_env={"GWRL_NOW_HM": "23:00"})
        self.assertEqual(res.returncode, 0)
        self.assertIn("FAILED sentinel", res.stdout)
        self.assertFalse(self.launched_marker.exists())
        (self.target / "FAILED").unlink()

        # Low-disk guard
        res = self.run_script("start", extra_env={"GWRL_NOW_HM": "23:00", "GWRL_MIN_FREE_GIB": "999999"})
        self.assertEqual(res.returncode, 0)
        self.assertIn("minimum", res.stdout)
        self.assertFalse(self.launched_marker.exists())

    def test_stop_is_idempotent_when_already_stopped(self):
        self.assertEqual(self.run_script("set-target", str(self.target)).returncode, 0)
        res = self.run_script("stop")
        self.assertEqual(res.returncode, 0, res.stderr)
        self.assertIn("already stopped", res.stdout)
        self.assertTrue((self.target / "STOP").exists())


if __name__ == "__main__":
    unittest.main()
