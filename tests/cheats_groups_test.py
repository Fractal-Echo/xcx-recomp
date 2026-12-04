"""The Cheats tab's group rows (runtime/ui/menu.cpp kCheatGroups) against the built-in cheat list.

Each group row stands for cheats of tools/data/cheats/EC4ED46BBC4A9EBB.txt by name, so a renamed cheat would bring its
own row back silently. The group's row is drawn where its first cheat is, so the cheats come in list order and next to
each other, and no cheat is in two groups.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MENU = ROOT / 'runtime' / 'ui' / 'menu.cpp'
CHEATS = ROOT / 'tools' / 'data' / 'cheats' / 'EC4ED46BBC4A9EBB.txt'
TEXT = ROOT / 'runtime' / 'ui_text.c'


def groups():
    src = MENU.read_text(encoding='utf-8')
    table = re.search(r'kCheatGroups\[\] = \{(.*?)\n\};', src, re.S).group(1)
    out = []
    for m in re.finditer(r'\{"([^"]+)", (UI_\w+),\s*\{(.*?)\}\}', table, re.S):
        choices = re.findall(r'\{"([^"]+)", "([^"]+)"', m.group(3))
        out.append((m.group(1), m.group(2), choices))
    return out


def sections():
    """The cheat list's [Name] sections in order, labels and notes included."""
    return re.findall(r'^\[(.+)\]\s*$', CHEATS.read_text(encoding='utf-8'), re.M)


class Groups(unittest.TestCase):
    def test_table_parses(self):
        self.assertEqual(len(groups()), 10)
        for label, _, choices in groups():
            self.assertGreater(len(choices), 1, label)
            self.assertLessEqual(len(choices), 12, label)   # CHEAT_GROUP_MAX

    def test_names_in_the_cheat_list(self):
        names = set(sections())
        for label, _, choices in groups():
            for cheat, _ in choices:
                self.assertIn(cheat, names, f'{label}: {cheat}')

    def test_list_order_and_next_to_each_other(self):
        order = sections()
        for label, _, choices in groups():
            at = [order.index(cheat) for cheat, _ in choices]
            self.assertEqual(at, list(range(at[0], at[0] + len(at))), label)

    def test_no_cheat_in_two_groups(self):
        seen = {}
        for label, _, choices in groups():
            for cheat, _ in choices:
                self.assertNotIn(cheat, seen, f'{cheat} in {seen.get(cheat)} and {label}')
                seen[cheat] = label

    def test_shown_names_unique(self):
        for label, _, choices in groups():
            shown = [s for _, s in choices]
            self.assertEqual(len(shown), len(set(shown)), label)

    def test_descriptions_in_english_and_russian(self):
        text = TEXT.read_text(encoding='utf-8')
        for label, desc, _ in groups():
            self.assertGreaterEqual(text.count(f'[{desc}] ='), 2, f'{label}: {desc}')


if __name__ == '__main__':
    unittest.main()
