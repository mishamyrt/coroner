"""Exercise the release formula generator without contacting GitHub or Homebrew."""

import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from homebrew_formula import formula


class FormulaTest(unittest.TestCase):
    def test_release(self):
        with tempfile.TemporaryDirectory() as directory:
            files = {}
            for arch in ("arm64", "x86_64"):
                path = Path(directory) / f"coroner_v1.2.3_darwin_{arch}.tar.gz"
                path.write_bytes(arch.encode())
                files[path.name] = hashlib.sha256(path.read_bytes()).hexdigest()
            ruby = formula("1.2.3", "mishamyrt/coroner", directory)
            for name, digest in files.items():
                self.assertIn(f'/releases/download/v1.2.3/{name}"\n    sha256 "{digest}"', ruby)
            self.assertIn('run [opt_bin/"coroner"]', ruby)
            self.assertIn('pkgshare.install "config.example.json"', ruby)
            subprocess.run(["ruby", "-c"], input=ruby, text=True, check=True)

    def test_invalid_release(self):
        with self.assertRaises(ValueError):
            formula("1.2.3-rc1", "mishamyrt/coroner", ".")
        with self.assertRaises(ValueError):
            formula("1.2.3", "invalid", ".")
        with tempfile.TemporaryDirectory() as directory, self.assertRaises(FileNotFoundError):
            formula("1.2.3", "mishamyrt/coroner", directory)


if __name__ == "__main__":
    unittest.main()
