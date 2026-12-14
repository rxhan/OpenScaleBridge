# RUNALYZE Personal API

The [official help](https://runalyze.com/help/article/personal-api) confirms an expiring personal token in the `token` header and authenticated `GET https://runalyze.com/api/v1/ping`. The Personal API endpoints are listed in the [official explorer](https://runalyze.com/doc/api/free). Its interactive schema was inaccessible in this session. The [example linked by RUNALYZE](https://github.com/mc74909/vitadockSync/blob/main/loadVitaDock.py) and the [current BLE Scale Sync exporter](https://raw.githubusercontent.com/KristianP26/ble-scale-sync/main/src/exporters/runalyze.ts) independently show the following write contract.

`POST https://runalyze.com/api/v1/metrics/bodyComposition` with `Content-Type: application/json`.

| Field | Encoding |
| --- | --- |
| `date_time` | UTC ISO 8601, such as `2026-01-01T00:00:00Z` |
| `weight` | Kilograms |
| `fat_percentage` | Percentage points, when present and selected |
| `water_percentage` | Percentage points, when present and selected |
| `muscle_percentage` | Percentage points, when present and selected |
| `bone_percentage` | 100 × bone kg / body kg, when present and selected |

The exporter omits missing and implausible optional metrics. The Personal API token is independent of OAuth credentials. Check the account's health-data consent settings if writes are rejected. RUNALYZE requires health-data consent for continued imports starting 1 January 2027. [RUNALYZE consent announcement](https://blog.runalyze.com/allgemein-en/health-data-consent/)

The firmware enables only verified TLS, sends no token in URLs and refuses redirects. API status is exposed without the response body. A 401/403 requires checking token expiration or permissions. A 429 uses bounded exponential backoff and numeric `Retry-After` when supplied. Explicit 5xx responses also retry. A connection failure before body delivery can retry, while a connection failure during or after attempted delivery requires review. A power cut during a POST leaves a durable uncertain state. The API has no verified idempotency key or generally available read-after-write rule for this endpoint. These measures reduce duplicates but cannot prove exactly-once delivery.

The ping test is read-only. No production request was sent during development. Verify the complete write contract, actual error formats and timestamp rendering with an authorized account before a stable release.
