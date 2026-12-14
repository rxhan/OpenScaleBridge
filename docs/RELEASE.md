# Release staging

Use numeric Semantic Versioning, with stable tags `vMAJOR.MINOR.PATCH`. CI builds and validates development images. Uploads are disabled by default. Set the repository variable `OSB_UPLOAD_DEV_ARTIFACTS` to `true` only after the binary redistribution review. The manually dispatched signed workflow stages nine signed variants in a protected `release-signing` environment. It needs a repository variable `OSB_RELEASE_PUBLIC_KEY` with the PEM public key and an environment secret `OSB_RELEASE_PRIVATE_KEY` with its corresponding P-256 private key. The workflow uploads CI artifacts only. Creating tags, publishing to a GitHub release and enabling a public repository require the owner's approval.

The local process uses the same scripts. Generate a release key once under a protected path outside the repository. Provide only its public key to the build. Do not use the test fixture public key as a release trust anchor.

```sh
export PLATFORMIO_CORE_DIR="$PWD/.platformio"
export OSB_VERSION=0.1.0
export OSB_RELEASE_REPO=OWNER/REPOSITORY
export OSB_RELEASE_PUBLIC_KEY=/path/to/release-public.pem
.venv/bin/pio run -e esp32c3-4mb
.venv/bin/python scripts/release.py --target esp32c3-4mb --version "$OSB_VERSION" \
    --build .pio/build/esp32c3-4mb --output dist --factory \
    --key /private/path/release.key --notes /path/to/short-release-notes.txt
```

Per variant the packager produces an application `.bin`, optional full `-factory.bin`, checksums, and with signing a per-variant JSON manifest and manual `.osb` update. The signature authenticates the manifest fields and the manifest binds the image digest, version, chip/flash profile and layout. The packager checks that the build metadata matches the requested version and variant. Signed packaging also checks that the private signing key corresponds to the public key embedded at build time. The application and factory images have distinct names. CI verifies the app image header and slot fit during packing. Keep GitHub manifest filenames stable and publish under the matching version tag only after review.

Before publishing a firmware release, compile the complete matrix, complete the [hardware checks](TEST_REPORT.md), test signing and both OTA sources, capture screenshots from the actual UI using synthetic data, review repository history and artifacts for secrets and personal measurements, complete the third-party redistribution review, and confirm the release description and installation instructions. A GitHub Pages installer and SBOM remain optional release follow-ups.
