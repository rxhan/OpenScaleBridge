# Local REST API v1

The base path is `/api/v1`. Every API request requires HTTP Basic credentials and the `X-OSB-Client: local-v1` header. The server accepts its configured hostname, mDNS hostname and current local addresses. Browser-origin cross-site requests cannot add that header without an allowed preflight. There is no CORS allowlist.

POST uses `Content-Type: application/json` and a JSON object of at most 4096 bytes, except for the signed OTA upload. Boolean values are JSON booleans. Missing write fields leave existing settings intact where documented. Explicit empty strings can erase Wi-Fi credentials or an export token. Secrets are write-only. Times are Unix seconds unless specified. A zero time is unknown. Status codes include 401 for missing credentials, 403 for rejected host or client header, 404 for unknown paths, 413 for bodies beyond the limit, 422 for rejected values, 429 for authentication rate limiting and 507 for storage failure. Ordinary operation errors are `{"error":"machine_readable_code"}`.

| Path relative to `/api/v1` | Methods | Fields and behavior |
| --- | --- | --- |
| `status` | GET | Last measurement, connectivity, export and system summary. |
| `system/info` | GET | Build facts, heap, uptime, active slot, queue occupancy and corrupt slots. |
| `network/status` | GET | Wi-Fi, access point, addresses, RSSI and clock. |
| `network/scan` | GET, POST | POST `{}` starts an asynchronous scan. GET returns up to 20 results. |
| `scales` | GET | Medisana candidates, address, name, RSSI and configured address. |
| `bluetooth/scan` | GET, POST | POST `{"enabled":true}` changes runtime scan state. GET aliases candidate discovery. |
| `config` | GET, POST | `ssid`, `wifi_password`, `ap_password`, `hostname`, `ip`, `gateway`, `subnet`, `dns`, `ntp`, `timezone`, `scale`, `history`, `queue_limit` and `log_level` (0 off, 1 warnings, 2 information, 3 debug). Changing the AP passphrase schedules a reboot. |
| `config/backup` | GET | Download network, scale and profile settings with credentials and export activation stripped. |
| `config/restore` | POST | Apply a compatible schema 1 settings object. If a `profiles` array is present, replace profiles with new IDs and exports disabled. Existing records keep their prior association. |
| `users` | GET, POST | List or upsert. For creation use `id:0`. Fields include `name`, `enabled`, `scale_user`, `min_centi_kg`, `max_centi_kg`, `last_centi_kg`, `height_cm`, `token`, `export` and `metrics` (bits 0–3 for fat, water, muscle and bone). |
| `users/delete` | POST | Delete the profile identified by `id`. |
| `measurements` | GET | List up to 20 entries using slot offset. Optional `offset` and `owner` query parameters. `next` supplies the next offset. |
| `measurements/assign` | POST | `slot`, matching raw `stamp`, and `owner` (zero for local). An ambiguous previous delivery also requires `confirm_possible_duplicate:true`. |
| `measurements/retry` | POST | Retry a record using `slot` and `stamp`. Same confirmation rule as assignment. |
| `exports/status` | GET | Pending and failed counts, last success, last HTTP status, and test status. |
| `runalyze/test` | POST | Queue a read-only API ping for profile `id`. Poll export status. |
| `system/admin` | POST | Replace admin credentials with the new `password`. |
| `system/restart` | POST | `{}` schedules a restart. |
| `system/reset` | POST | `{"confirm":"factory-reset"}` erases local data and resets provisioning. |
| `ota/status` | GET | Update state, percentage, trust status and optional release notes. |
| `ota/check` | POST | `{}` starts a user-initiated GitHub release check. |
| `ota/install` | POST | `{"version":"0.1.0"}` confirms the checked version. |
| `ota/upload` | POST | Signed `.osb` body as defined in [OTA](OTA.md). |
| `logs` | GET | Anonymized Bluetooth, capture, export and storage diagnostics and a bounded in-memory event log. |

See the companion [OpenAPI document](openapi.json) for routes and request shapes.
