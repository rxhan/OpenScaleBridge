# User guide

The dashboard shows the latest stored measurement, profile, timestamp and export and connectivity state. For setup see [installation](INSTALLATION.md).

## Connect a scale and add users

1. Open **Scale**, wake the BS 444 and refresh the results. Select its address or enter the known MAC address. The scan suggests candidates by their advertised GATT fingerprint. The firmware verifies the service when connecting.
2. Save the scale. Enable stored readings only if you intend to capture the scale's existing history. For a first live test leave that option clear.
3. Under **Users and RUNALYZE**, enter a profile name and scale profile number. Enter a range or a reference weight if that profile requires weight-based matching. Optionally enter height for derived BMI.
4. Save the user with export disabled and perform a first measurement. Confirm the association and units in **Measurements**. Slot 0 on the scale is treated as local guest.
5. Create an expiring Personal API token in the intended account. Save it privately and use **Test RUNALYZE**. The test only pings the account. Activate export and select the optional metrics after local verification. Weight is included for every export.

A known scale profile takes priority. A configured disabled profile prevents fallback. With no explicit mapping the firmware checks weight ranges. Overlaps require a usable reference for every candidate, a best match within 1 kg, and a margin of at least 1 kg to the runner-up. The last earlier stored weight for an assigned user takes precedence over their configured reference. The UI shows unassigned records for human review.

## Manage measurements and settings

Filter the measurements by person. Assign a record manually or retain it locally. A record with an uncertain delivery may already exist in RUNALYZE. Check the target account before explicitly retrying it. Reassigning or retrying after a token change binds the record to the currently selected destination.

The system page shows board and memory diagnostics, supports a credential-free settings and profile snapshot, and has controls for restart, reset and updates. Restore creates fresh local-only profiles. Existing measurement associations may need manual review. Measurements are outside the settings snapshot. A factory reset removes all local settings and records and requires serial provisioning again. See [troubleshooting](TROUBLESHOOTING.md) and [security](../SECURITY.md).
