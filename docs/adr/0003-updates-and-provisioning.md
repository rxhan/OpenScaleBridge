# ADR 0003 · Software OTA trust and local provisioning

Status · Accepted for the development baseline.

First boot receives manually chosen, separate AP and administration passphrases over serial. This provides a setup network without a shared credential or printing private setup secrets to diagnostics. Regular operation and configuration use the local browser UI. Keep administration inside a trusted network while the development firmware uses HTTP.

Release manifests bind the firmware to the layout, target, version and digest. Verify ECDSA against the embedded owner-selected key before writing the candidate image. Require a deliberate user-triggered check or upload. Baseline images leave eFuses unchanged and require explicit owner action for hardware security provisioning.
