"""Run the preferences UI comparisons against a single temporary database world."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile


def check(executable, export, game, scratch):
    command = [executable, export, game]
    env = os.environ.copy()
    env.pop('CM_AOT_MATCH_PC_PROFILE', None)
    with tempfile.TemporaryDirectory(dir=scratch, prefix='preferences-ui-') as directory:
        root = Path(directory)
        original = root / 'original'
        subprocess.run([*command, original, '--prepare'], env=env, check=True)
        compare = [*command, root / 'working', original / 'prepared.snapshot']
        subprocess.run(compare, env=env, check=True)
        env['CM_AOT_MATCH_PC_PROFILE'] = '1'
        subprocess.run([*compare, '--profile'], env=env, check=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('executable', type=Path)
    parser.add_argument('export', type=Path)
    parser.add_argument('game', type=Path)
    parser.add_argument('scratch', type=Path)
    check(**vars(parser.parse_args()))
