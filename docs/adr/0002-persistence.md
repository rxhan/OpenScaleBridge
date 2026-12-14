# ADR 0002 · Dedicated NVS queue and conservative delivery

Status · Accepted for initial implementation, physical power-loss testing pending.

Store each measurement and its delivery state in a single NVS blob in a dedicated data partition. Put settings in the default NVS partition. This avoids rewriting a monolithic JSON log and keeps pending records across A/B updates. Retire only finalized dated records with a durable replay cutoff. Never drive destructive scale commands as a consequence of receipt.

Persist a sending marker before POST. An interrupted or ambiguous operation needs review. Token changes create a new destination revision so records cannot silently cross accounts. The outcome trades automatic delivery of a rare uncertain reading for fewer duplicates and cross-account leaks.
