# Firmware updates

The layouts contain two application slots. Updates stream into the inactive slot. The running image and data partitions remain in place until the signed manifest, SHA-256, chip, slot capacity, image format and version checks pass. ESP-IDF validates the resulting image before the next boot slot is selected. An interrupted write should leave the old boot selection in place. Actual power-loss behavior and application rollback are still hardware test items. The baseline uses the Arduino framework's prebuilt bootloader and does not promise automatic health-based rollback. With a rollback-enabled bootloader, firmware startup checks persistent storage and verifies that the HTTP server and export task can start before marking the slot valid.

A build must embed a release public key for manual updates. GitHub updates also require a repository identifier. Keep the private key offline or in the protected signing environment. The firmware accepts a strictly newer stable numeric version, including the stable equivalent of its current `-dev` build.

## Manual update

In **System**, upload the matching signed `.osb` package. The browser displays upload progress. The server verifies package metadata and streams and verifies the image before rebooting. Do not select a factory image or raw app binary in this dialog.

The package starts with a two-byte little-endian manifest length, followed by UTF-8 manifest JSON and exactly `size` firmware bytes. The JSON includes `layout`, `variant`, `version`, `size`, `sha256`, `notes` and an ECDSA signature. The signed message joins those first six values in that order with LF separators and no trailing separator. SHA-256 and a P-256 public key verify the DER signature. See [release staging](RELEASE.md).

## GitHub

Select **Check GitHub releases**. The device retrieves `openscalebridge-<variant>.json` from the repository's latest release using verified HTTPS with restricted GitHub redirect hosts. It displays the signed version and notes for compatible newer firmware. When confirmed it downloads the exact named application binary from the corresponding `v<version>` tag and verifies the digest from the approved manifest. Neither periodic checks nor unattended updates are enabled. The installation flow has not been exercised against a published release.

If an image fails to boot, follow [installation recovery](INSTALLATION.md). Repeated reboot, USB-only recovery, secure boot provisioning and key rotation require explicit platform-specific procedures before production support.
