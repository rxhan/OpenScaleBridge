# RUNALYZE Personal API

The [official help](https://runalyze.com/help/article/personal-api) confirms an expiring personal token in the `token` header and authenticated `GET https://runalyze.com/api/v1/ping`. The Personal API endpoints are listed in the [official explorer](https://runalyze.com/doc/api/free). On 2026-12-14 the free-account Explorer exposed an OpenAPI 3.2 schema in its HTML response. It confirms the `token` header and the JSON schema and HTTP 201 response for the endpoint below. The help page separately documents the read-only ping. The schema describes numeric fields without units. The [example linked by RUNALYZE](https://github.com/mc74909/vitadockSync/blob/main/loadVitaDock.py) and the [current BLE Scale Sync exporter](https://raw.githubusercontent.com/KristianP26/ble-scale-sync/main/src/exporters/runalyze.ts) corroborate kilograms and percentage points.

The canonical schema JSON observed on that date (sorted keys, compact UTF-8) had SHA-256 `e76b85dec23f2324f7a1edb74f539083c1d250143820457d70102ac2b66f04b0`. Request the official explorer with `Accept: text/html` to inspect its embedded schema.

`POST https://runalyze.com/api/v1/metrics/bodyComposition` with `Content-Type: application/json`.

| Field | Encoding |
| --- | --- |
| `date_time` | Original timestamp in RFC 3339 UTC. RUNALYZE documents that this endpoint ignores the time of day. |
| `weight` | Kilograms |
| `fat_percentage` | Percentage points, when present and selected |
| `water_percentage` | Percentage points, when present and selected |
| `muscle_percentage` | Percentage points, when present and selected |
| `bone_percentage` | 100 × bone kg / body kg, when present and selected |

The bridge retains full second resolution in local history. Multiple readings on the same UTC date do not have distinct times in RUNALYZE under the documented API contract. The exporter omits missing and implausible optional metrics. The Personal API token is independent of OAuth credentials. Check the account's health-data consent settings if writes are rejected. RUNALYZE requires health-data consent for continued imports starting 1 January 2027. [RUNALYZE consent announcement](https://blog.runalyze.com/allgemein-en/health-data-consent/)

The firmware enables only verified TLS, sends no token in URLs and refuses redirects. API status is exposed without the response body. A 401/403 requires checking token expiration or permissions. A 429 uses bounded exponential backoff and numeric `Retry-After` when supplied. Explicit 5xx responses also retry. A connection failure before body delivery can retry, while a connection failure during or after attempted delivery requires review. A power cut during a POST leaves a durable uncertain state. The API has no verified idempotency key or generally available read-after-write rule for this endpoint. These measures reduce duplicates but cannot prove exactly-once delivery.

The ping test is read-only. No production request was sent during development. Verify live acceptance, actual error formats and calendar date rendering with an authorized account before a stable release.
