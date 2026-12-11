"""Deterministic acquisition and archival replay regression checks."""
import hashlib
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from mock_server import Simulation
from replay_server import ARCHIVE,Replay


class FixtureTests(unittest.TestCase):
    def test_seed_cursors_and_independent_pair_times(self):
        a = Simulation(seed=4781,paused=True)
        b = Simulation(seed=4781,paused=True)
        c = Simulation(seed=4782,paused=True)
        for sim in (a,b,c):
            sim.playback(12)
        self.assertEqual(a.get("/api/history",0),b.get("/api/history",0))
        self.assertNotEqual(a.get("/api/history",0),c.get("/api/history",0))
        rows = a.get("/api/history",11)[1]
        self.assertEqual([row["t"] for row in rows],[11.5,12])
        self.assertEqual(a.get("/api/fast",599)[1][0][:2],[600,12])
        self.assertTrue(all(q["t"]<=rows[-1]["t"] for q in rows[-1]["cond"]))
        self.assertTrue(a.get("/api/info",0)[1]["simulated"])

    def test_fault_gap_and_reconnect_preserve_virtual_time(self):
        sim = Simulation(profile="faults",paused=True)
        sim.tick(804)
        snaps = list(sim.history)
        self.assertFalse(any(770<row["t"]<774 for row in snaps))
        self.assertTrue(any(any(item["sat"] for item in r["cond"]) for r in snaps))
        self.assertGreater(snaps[-1]["boot"],snaps[0]["boot"])
        self.assertEqual(snaps[-1]["t"],804)

    def test_stress_scenario_applies_step_plateau_saturation_and_gap(self):
        sim = Simulation(profile="stress",seed=4784,paused=True)
        self.assertGreater(sim.signals(325)[0]-sim.signals(324.99)[0],16)
        self.assertAlmostEqual(sim.signals(400)[1],sim.signals(480)[1])
        self.assertLess(sim.signals(580)[1],sim.signals(510)[1])
        sim.tick(580)
        self.assertTrue(any(any(q["sat"] for q in row["cond"]) for row in sim.history))
        self.assertFalse(any(565<=row["t"]<572 for row in sim.history))

    @unittest.skipUnless(ARCHIVE.is_file(),"private recording absent")
    def test_replay_integrity_and_original_annotations(self):
        manifest = json.loads(ARCHIVE.with_name("manifest.json").read_text(encoding="utf-8"))
        self.assertEqual(hashlib.sha256(ARCHIVE.read_bytes()).hexdigest(),manifest["sha256"])
        replay = Replay(paused=True)
        info = replay.get("/api/info",0)[1]
        self.assertTrue(info["recorded"])
        self.assertEqual(len(replay.samples),2473)
        self.assertEqual(len(replay.fast),1200)
        self.assertEqual(replay.get("/api/latest",0)[1]["t"],111.421)
        self.assertEqual(replay.get("/api/history",111.421)[1],[])
        replay.playback(145)
        recorded = replay.get("/api/events",0)[1]
        baseline = next(row for row in recorded if row["kind"]=="baseline")
        self.assertEqual(baseline["t"],243.324)
        self.assertEqual(baseline["thresholds"]["version"],"2.0")
        self.assertEqual(replay.get("/api/fast",0)[1],[])
        self.assertEqual(replay.control("tare")[0],409)


if __name__ == "__main__":
    unittest.main()
