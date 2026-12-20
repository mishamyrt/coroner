"""Generate the tap formula from the actual release archives (stdlib only)."""

import argparse
import hashlib
from pathlib import Path
import re


def formula(version, repository, directory):
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise ValueError("Expected a release version such as 0.1.0")
    if not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", repository):
        raise ValueError("Expected an owner/repository name")
    archives = {}
    for arch in ("arm64", "x86_64"):
        name = f"coroner_v{version}_darwin_{arch}.tar.gz"
        archives[arch] = (name, hashlib.sha256((Path(directory) / name).read_bytes()).hexdigest())
    arm_name, arm_sha = archives["arm64"]
    intel_name, intel_sha = archives["x86_64"]
    base = f"https://github.com/{repository}"
    return f'''class Coroner < Formula
  desc "Draw rounded display corners on macOS"
  homepage "{base}"
  version "{version}"
  license "MIT"

  depends_on macos: :ventura

  on_arm do
    url "{base}/releases/download/v{version}/{arm_name}"
    sha256 "{arm_sha}"
  end

  on_intel do
    url "{base}/releases/download/v{version}/{intel_name}"
    sha256 "{intel_sha}"
  end

  def install
    bin.install "coroner"
    pkgshare.install "config.example.json"
  end

  service do
    run [opt_bin/"coroner"]
    keep_alive crashed: true
    process_type :interactive
    log_path var/"log/coroner.log"
    error_log_path var/"log/coroner.log"
  end

  def caveats
    <<~EOS
      Start Coroner at login from your macOS user account without sudo:
        brew services start coroner
      Optional configuration: ~/.config/coroner/config.json
      Example: #{{opt_pkgshare}}/config.example.json
      Check changes and restart with:
        coroner --check && brew services restart coroner
    EOS
  end

  test do
    assert_equal version.to_s, shell_output("#{{bin}}/coroner --version").strip
    assert_equal "OK", shell_output("#{{bin}}/coroner --check --config #{{pkgshare}}/config.example.json").strip
  end
end
'''


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("version")
    parser.add_argument("repository")
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    print(formula(args.version, args.repository, args.directory), end="")
