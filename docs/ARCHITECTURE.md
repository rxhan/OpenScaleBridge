# Architecture

The Arduino entry point owns provisioning, network state and task creation. NimBLE receives ATT indications on its host task and copies bounded frames into a FreeRTOS queue. A BLE worker discovers characteristics, accumulates a bounded measurement session and calls the persistence boundary. An independent export worker selects eligible records and executes HTTPS without holding the storage mutex. HTTPS export and GitHub update serialize their TLS sessions to reduce peak heap. The HTTP server serves gzip-embedded web assets and bounded JSON.

```mermaid
sequenceDiagram
    participant S as Scale
    participant B as BLE worker
    participant N as NVS
    participant E as Export worker
    participant R as RUNALYZE
    S->>B: Weight and composition indications
    B->>B: Validate, combine and assign
    B->>N: Commit measurement and delivery state
    E->>N: Commit Sending
    E->>R: Authenticated HTTPS POST
    R-->>E: HTTP status
    E->>N: Commit outcome and retry time
```

The domain stores weight as centikilograms, timestamp as seconds and body values with physical units and origin. Measured weight is implicit in the required weight field. Body values originate from the scale, optional BMI is bridge-derived from configured height, and absent values are omitted in the REST projection and the exporter. Source identity is the configured device address, raw scale timestamp, profile and raw weight.

Profiles have a generated ID and an export destination revision. The queue retains the owner and revision at assignment. Token changes hold old pending records until an administrator deliberately retries or reassigns them. The 256 record slots store history and queue entries together. When full, a newer trusted reading can retire the oldest dated, finalized local or sent entry. A durable per-device and scale-profile cutoff rejects replays below the retired time. Very late records at or below that cutoff are therefore skipped. Pending, rejected, uncertain, unassigned and undated records are protected from automatic retirement. When these fill the store the device reports `queue_full` and cannot add readings until entries are resolved or reset.

The storage format is a versioned NVS blob per record and a versioned configuration blob. NVS manages physical entry integrity and wear. A settings commit precedes application. A separate reset marker makes a factory reset resumable after a power cut. Incorrect record sizes or schema versions occupy quarantined slots. An incompatible configuration stops startup to preserve data for recovery. No older schema is published. A future schema update needs explicit migration before boot acceptance.
