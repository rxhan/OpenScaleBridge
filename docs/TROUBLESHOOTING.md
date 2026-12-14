# Troubleshooting

| Symptom | Check |
| --- | --- |
| Setup network is missing | Confirm the flashed target and flash size. Provision two passphrases via the UART first. Try the UART bridge or an external UART adapter if the board's native USB is only the download port. |
| Setup AP closes after saving | Rejoin the configured Wi-Fi and use the router's device address or mDNS. If the device cannot join, wait about 45 seconds for the protected fallback AP. |
| Scale is missing or connection fails | Step on the scale, bring it closer, refresh scan results and check the exact address. Disconnect other Bluetooth clients controlling the scale and check that scan is enabled. |
| No current measurement | Confirm that the clock is synchronized and the scale emitted a current dated reading. Try again with the scale awake. Enable history only if you intend to import stored results. |
| Missing body values | Some weigh-ins emit weight only or unusable composition. Confirm a known user slot and that the scale's own display reports composition. |
| No export | Confirm user assignment, clock and profile export settings. Look for an HTTP outcome and use the ping test. After a token change explicitly review previously queued records. |
| HTTP 401/403 | Check that the selected account's token has not expired, the copied token is correct and health data permissions are in place. |
| TLS or DNS failures | Confirm station connectivity, a sane synchronized clock, configured DNS and an unrestricted HTTPS path. No insecure TLS fallback exists. |
| Queue full | Deal with unassigned/rejected/uncertain records. Eligible dated local and sent records can rotate once new records arrive. Do not factory-reset until the consequences for local measurements are understood. |
| Rejected update | Confirm the signed package, exact target and flash layout, compatible version, public key and update host. Leave the running slot in place and retry with a validated artifact. |

For a report, use **System → Download diagnostics** (or **Diagnose herunterladen**) and include your board, chip and flash size. Avoid attaching a flash dump or raw measurement log.
