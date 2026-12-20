# Releases

[QA](.github/workflows/qa.yml) runs `make test` on macOS for Apple Silicon and
Intel on branch pushes and pull requests. Run `make test-windows` locally in
a logged-in macOS session for the live SkyLight tests.

To check Space notifications, run Coroner with
`{"radius":24,"fullscreen":{"radius":0}}`. Enter and exit native full screen
on each display without restarting Coroner or reloading the configuration.
Only the display entering full screen should lose its corners. Check that they
return on exit, then hide and show the masks with SIGUSR1 and repeat.

## Set up signing and tap access

The [release workflow](.github/workflows/release.yml) expects a self-signed
code-signing certificate with its private key in a password-protected PKCS#12
file. Export an existing identity from Keychain Access or create one with
[rcodesign](https://github.com/indygreg/apple-platform-rs/releases/tag/apple-codesign%2F0.29.0).
Run this once, outside the repository, and enter a password when prompted.

```sh
umask 077
rcodesign generate-self-signed-certificate \
  --person-name "Coroner" --validity-days 3650 \
  --p12-file "$HOME/coroner-signing.p12"
```

Keep the certificate and password secure and reuse the identity across releases.
The binary identifier is `co.myrt.coroner`. These releases use self-signing
without Apple notarization or a Developer ID certificate.

In the Coroner repository, open **Settings → Secrets and variables → Actions**
and add the following repository secrets.

| Secret | Value |
| --- | --- |
| `CORONER_SIGNING_CERTIFICATE` | Base64 of the .p12 including its private key |
| `CORONER_SIGNING_CERTIFICATE_PASSWORD` | Password for the .p12 |
| `HOMEBREW_TAP_TOKEN` | Fine-grained token scoped to `mishamyrt/homebrew-tap` with read and write access to contents and permission to push to `main` |

For the certificate secret, copy the encoded file with
`base64 -i "$HOME/coroner-signing.p12" | pbcopy`. GitHub provides the
`GITHUB_TOKEN` used for publishing releases in the source repository.

## Publish

1. Set `VERSION` in the Makefile to a stable `X.Y.Z` release number.
2. Commit the changes on the release branch. Check that `origin` points to
   the Coroner GitHub repository and that the working tree is clean.
3. Run `make publish`. It runs the tests, creates a tag such as `v0.1.0`
   and pushes the current branch and tag atomically. If the push fails after
   tagging, fix the remote issue and retry the push with
   `git push --atomic origin HEAD "refs/tags/v$(make -s version)"`.

The workflow checks the tag against `make -s version`, builds and tests both
architectures, signs the binaries and verifies the signatures. The release
contains `coroner_vX.Y.Z_darwin_arm64.tar.gz`,
`coroner_vX.Y.Z_darwin_x86_64.tar.gz` and `SHA256SUMS`. Each archive contains
the executable, the license and the sample JSON.

The publishing job verifies the uploaded archives, generates
`Formula/coroner.rb` using [the formula generator](scripts/homebrew_formula.py)
and pushes the change to `mishamyrt/homebrew-tap`. If the tap push fails,
fix the access issue and rerun the failed job. It reuses existing assets and
skips the formula update if the tap already has a newer version.
