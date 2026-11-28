"""tools/dev_build.py without game files or a toolchain: the lift key and when the lift is skipped, the installer's
fallbacks when the cheats fail, the install's copies, and the decisions it shares with the installer.

    python tests/dev_build_test.py -v

The scripts dev_build runs (cheats.py, gen.py) are replaced by a stand-in that records its calls and writes what a
lift leaves behind (layout.json, a manifest).
"""
import ast
import json
import os
import shutil
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import dev_build  # noqa: E402


class FakeTools:
    """Stands in for dev_build.run: records (script, args) and exits with the code set for that script."""

    def __init__(self, codes=None):
        self.calls, self.codes = [], dict(codes or {})

    def __call__(self, python, script, args, log):
        args = [str(a) for a in args]
        self.calls.append((Path(script).name, args))
        code = self.codes.get(Path(script).name, 0)
        if isinstance(code, list):
            code = code.pop(0)
        if Path(script).name == 'gen.py' and not code:
            out = Path(args[args.index('--out') + 1])
            (out / 'main').mkdir(parents=True, exist_ok=True)
            (out / 'layout.json').write_text('[]\n')
            (out / 'main' / 'manifest.json').write_text(json.dumps({'patches': args[args.index('--patches') + 1]}))
        if Path(script).name == 'cheats.py' and not code:
            status = Path(args[args.index('--status') + 1])
            status.write_text('built\n')
            Path(args[args.index('--out') + 1]).write_text('# patches with cheats\n')
        return code, 0.0

    def scripts(self):
        return [s for s, _ in self.calls]


class DevBuildTest(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix='dev-build-'))
        self.game = self.tmp / 'game'
        (self.game / 'exefs').mkdir(parents=True)
        (self.game / 'exefs' / 'main').write_bytes(b'main')
        (self.game / 'mods').mkdir()
        self.gen = self.tmp / 'work' / 'gen'
        self.logs = self.tmp / 'work' / 'logs'
        self.logs.mkdir(parents=True)

    def tearDown(self):
        shutil.rmtree(self.tmp, ignore_errors=True)

    def lift(self, tools, force=False, game=True):
        with mock.patch.object(dev_build, 'run', tools), mock.patch.object(dev_build, 'has_emit_cache', lambda: True), \
                redirect_stdout(StringIO()) as out:
            t = dev_build.lift(sys.executable, self.game if game else self.game / 'exefs', self.gen, self.logs, force,
                               self.game if game else None)
        return t, out.getvalue()

    def test_skip_when_inputs_and_output_unchanged(self):
        tools = FakeTools()
        self.assertIsNotNone(self.lift(tools)[0])
        self.assertEqual(tools.scripts(), ['cheats.py', 'gen.py'])
        self.assertIsNone(self.lift(tools)[0])
        self.assertEqual(len(tools.calls), 2)

    def test_inputs_rekey(self):
        tools = FakeTools()
        self.lift(tools)
        (self.game / 'exefs' / 'main').write_bytes(b'main 2')
        self.assertIsNotNone(self.lift(tools)[0], 'ExeFS changed')
        cheat = self.game / 'mods' / 'a' / 'cheats' / 'x.txt'
        cheat.parent.mkdir(parents=True)
        cheat.write_text('[x]\n')
        self.assertIsNotNone(self.lift(tools)[0], 'a cheat file added')
        cheat.parent.parent.rename(self.game / 'mods' / 'b')
        self.assertIsNotNone(self.lift(tools)[0], 'the mod folder renamed (cheats.py names the patch set after it)')
        self.assertIsNone(self.lift(tools)[0])

    def test_lift_by_hand_into_the_folder(self):
        tools = FakeTools()
        self.lift(tools)
        (self.gen / 'main' / 'manifest.json').write_text('{"by": "hand"}')
        self.assertIsNotNone(self.lift(tools)[0])

    def test_same_exefs_elsewhere_hashes_the_same(self):
        other = self.tmp / 'copy'
        shutil.copytree(self.game / 'exefs', other / 'exefs')
        self.assertEqual(dev_build.digest(self.game / 'exefs'), dev_build.digest(other / 'exefs'))
        (other / 'exefs' / 'main').write_bytes(b'other')
        self.assertNotEqual(dev_build.digest(self.game / 'exefs'), dev_build.digest(other / 'exefs'))

    def test_force_lifts_every_chunk(self):
        tools = FakeTools()
        self.lift(tools)
        self.lift(tools, force=True)
        gen_args = [a for s, a in tools.calls if s == 'gen.py']
        self.assertEqual(len(gen_args), 2)
        self.assertIn('--emit-cache', gen_args[0])
        self.assertNotIn('--emit-cache', gen_args[1])

    def test_cheats_fail_build_without_them(self):
        tools = FakeTools({'cheats.py': 1})
        _, out = self.lift(tools)
        self.assertIn('without them', out)
        gen_args = [a for s, a in tools.calls if s == 'gen.py'][0]
        self.assertEqual(gen_args[gen_args.index('--patches') + 1], str(dev_build.PATCHES))
        self.assertFalse((self.gen / dev_build.STATUS).exists())

    def test_lift_fails_with_cheats_retry_without(self):
        tools = FakeTools({'gen.py': [1, 0]})
        _, out = self.lift(tools)
        self.assertIn('lifting without them', out)
        gen_args = [a for s, a in tools.calls if s == 'gen.py']
        self.assertEqual(gen_args[1][gen_args[1].index('--patches') + 1], str(dev_build.PATCHES))
        self.assertFalse((self.gen / dev_build.STATUS).exists())

    def test_lift_out_of_memory_stops(self):
        tools = FakeTools({'gen.py': dev_build.EXIT_MEMORY})
        with self.assertRaises(SystemExit) as e:
            self.lift(tools)
        self.assertIn('out of memory', str(e.exception))
        self.assertEqual(tools.scripts(), ['cheats.py', 'gen.py'])
        self.assertFalse((self.gen / dev_build.LIFT_KEY).exists())

    def test_checkout_mode_has_no_cheats_or_hook(self):
        tools = FakeTools()
        self.lift(tools, game=False)
        self.assertEqual(tools.scripts(), ['gen.py'])
        self.assertNotIn('--mod-menu-hook', tools.calls[0][1])

    def test_install(self):
        build = self.tmp / 'build'
        (build / dev_build.STATUS.parent).mkdir(parents=True)
        for name in (dev_build.EXE, 'romfs-index.bin', dev_build.STAMP, 'SDL3.dll'):
            (build / name).write_text(name)
        (self.game / dev_build.STATUS.parent).mkdir()
        (self.game / dev_build.STATUS).write_text('old')
        dev_build.install(build, self.game, [build / 'SDL3.dll'])
        for name in (dev_build.EXE, 'romfs-index.bin', dev_build.STAMP, 'SDL3.dll'):
            self.assertEqual((self.game / name).read_text(), name)
        self.assertFalse((self.game / dev_build.STATUS).exists(), "the old status describes another build's cheats")
        self.assertEqual(list(self.game.glob('*.dev-build-tmp')), [])
        if os.name == 'nt':   # a running exe cannot be replaced; an open one stands in for it
            (build / dev_build.EXE).write_text('newer')
            (build / 'romfs-index.bin').write_text('newer')
            with open(self.game / dev_build.EXE, 'rb'), self.assertRaises(SystemExit) as e:
                dev_build.install(build, self.game, [])
            self.assertIn('in use', str(e.exception))
            self.assertEqual((self.game / 'romfs-index.bin').read_text(), 'romfs-index.bin', 'nothing else copied')
            self.assertEqual(list(self.game.glob('*.dev-build-tmp')), [])

    def test_cheat_places_match_the_installer(self):
        tree = ast.parse((ROOT / 'installer' / 'steps.py').read_text(encoding='utf-8'))
        places = next(ast.literal_eval(n.value) for n in tree.body if isinstance(n, ast.Assign)
                      and any(getattr(t, 'id', None) == 'CHEAT_PLACES' for t in n.targets))
        self.assertEqual(places, dev_build.CHEAT_PLACES)


if __name__ == '__main__':
    unittest.main()
