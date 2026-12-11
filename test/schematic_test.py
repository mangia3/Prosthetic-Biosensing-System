"""Guard critical firmware-to-schematic links in the exported proposed netlist."""
from pathlib import Path
import json
import unittest
from xml.etree import ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
HARDWARE = ROOT/"hardware/schematic"
EXPORTS = HARDWARE/"reconciled-r1/exports"


class SchematicTests(unittest.TestCase):
    def test_erc_rules_were_retained_and_no_violations_waived(self):
        original = json.loads((HARDWARE/"exports/erc.json").read_text(encoding="utf-8"))
        revised = json.loads((EXPORTS/"erc.json").read_text(encoding="utf-8"))
        self.assertEqual(original["ignored_checks"],revised["ignored_checks"])
        self.assertIn("error",revised["included_severities"])
        self.assertIn("warning",revised["included_severities"])
        self.assertFalse(any(sheet["violations"] for sheet in revised["sheets"]))

    def test_critical_nets_and_preserved_current_limit(self):
        tree = ET.parse(EXPORTS/"reconciled-r1.xml")
        nets = {
            f"{pin.attrib['ref']}.{pin.attrib['pin']}":net.get("name")
            for net in tree.findall("./nets/net") for pin in net
        }
        for pins in (
            ("U1.28","U7.9","U3.6","U4.6"),
            ("U1.27","U7.10","U7.1","U3.1","U4.1"),
            ("U1.8","U6.5"),("U1.10","U6.4"),("U1.11","U6.3"),("U1.25","U5.10"),
            ("U1.12","FSR1.2","R9.1"),("U2.1","U7.7"),("U7.4","D1.1"),
            ("U7.3","U3.4","U1.15","BT1.2"),("U4.4","U4.5","U8.3"),
            ("U5.13","R6.2"),("U5.12","R15.1"),("R15.2","P1.1"),
            ("U5.14","R16.1"),("R16.2","P2.1"),("U5.1","R14.1"),
            ("U5.5","R17.1"),("R14.2","P1.2"),("R17.2","P2.2"),
            ("C6.1","R7.1"),("C6.2","R7.2"),
        ):
            self.assertEqual(len({nets[pin] for pin in pins}),1,pins)
        self.assertNotEqual(nets["U1.14"],nets["BT1.1"])
        self.assertNotEqual(nets["U7.4"],nets["U7.7"])
