# SPDX-License-Identifier: GPL-2.0-or-later
"""The network drives are looked at after sign-in only once one was mapped."""
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
CONF = "data/netdrive/only-with-drives.conf"


class NetDrivesCondition(unittest.TestCase):
    def test_the_condition_reaches_the_unit_of_the_entry(self):
        rules = (ROOT / "debian/rules").read_text()
        self.assertIn(f"install -D -m644 -t '$(NETDRIVES_UNIT)' {CONF}\n", rules)
        unit = re.search(r"^NETDRIVES_UNIT = debian/raye-files/usr/lib/systemd/user/app-(.+)@autostart\.service\.d$",
                         rules, re.M).group(1)
        # systemd writes "-" as \x2d in the name of the unit
        self.assertTrue((ROOT / "data/netdrive" / (unit.replace(r"\x2d", "-") + ".desktop.in")).is_file())

    def test_it_names_the_file_the_drives_are_kept_in(self):
        source = (ROOT / "src/raye/netdrive/networkdrives.cpp").read_text()
        name = re.search(r'defaultConfig = QStringLiteral\("([^"]+)"\)', source).group(1)
        self.assertIn(f"ConditionFileNotEmpty=%E/{name}\n", (ROOT / CONF).read_text())


if __name__ == "__main__":
    unittest.main()
