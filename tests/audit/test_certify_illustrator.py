"""Pure test of certify_illustrator.py's exit code when its time budget ends. No Adobe."""
import argparse
import sys
import tempfile
import types
import unittest
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parents[2] / 'tools'
sys.path.insert(0, str(TOOLS))
import certify_illustrator as c  # noqa: E402


class Budget(unittest.TestCase):
    def outcome(self, code):
        """run() with two jobs, the first ending with `code` and the budget spent before the second."""
        jobs = [{'id': i, 'kind': 'census', 'runner': 'x.ps1', 'args': []} for i in ('a', 'b')]
        clock = iter([0, 1, 2, 3] + [100] * 10)
        done = types.SimpleNamespace(stdout='', stderr='', returncode=code)
        with tempfile.TemporaryDirectory() as folder, \
                mock.patch.object(c, 'ROOT', Path(folder).resolve()), mock.patch.object(c, 'HIDDEN', Path(__file__)), \
                mock.patch.object(c, 'jobs', lambda: jobs), \
                mock.patch.object(c, 'installed_build_ok', lambda build: True), \
                mock.patch.object(c, 'time', types.SimpleNamespace(time=lambda: next(clock))), \
                mock.patch.object(c.subprocess, 'run', lambda *a, **k: done):
            return c.run(argparse.Namespace(out='o', build='z', only=None, budget=10))

    def test_a_failed_job_is_reported_when_the_budget_ends(self):
        self.assertEqual(self.outcome(1), 1)
        self.assertEqual(self.outcome(0), 0)


if __name__ == '__main__':
    unittest.main()
