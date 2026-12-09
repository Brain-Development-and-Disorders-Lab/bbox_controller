# Protocols

How each application reads, checks, and writes protocol files. The file format itself is defined in [shared/README.md](../shared/README.md#protocol-files), with an example in [shared/protocols/example.json](../shared/protocols/example.json).

## Dashboard

Protocol handling is in `dashboard/src/lib/protocol.ts`, using Zod.

### Loading

1. *Choose a protocol file...* opens a file dialog starting in the protocol directory.
2. The file is parsed and validated, and the result is shown in a read-only review dialog with any errors listed.
3. *Confirm* loads it into the device tab. It is only enabled if the file is valid.

Files with a `format_version` above 1 get a specific error.

### Validation

* No unknown fields are allowed at any level.
* All nine parameters are required, as non-negative integers. `valve_open_ms` must not exceed the device's [pulse limit](device-architecture.md#safety).
* Timeline items: `id` non-empty and unique, `repeat` a positive integer (default 1), `stage` 1–6 for training items, `duration_ms` a non-negative integer for intervals. Training items may override any subset of parameters except `iti_minimum_ms` and `iti_maximum_ms`.
* `metadata.name` must not be blank. `created_at` and `modified_at` must be ISO 8601 datetimes.
* At least one timeline item is required.
* Each minimum/maximum pair (ITI, cue, hold) must be ordered, protocol-wide and for each training item after its overrides are applied.

### Editor

*New Protocol* opens an empty protocol with default parameters. *Edit Protocol* opens the loaded one. *New Protocol* is disabled while a protocol is loaded in the tab, and *Edit Protocol* is disabled while a session runs.

| Can edit | Cannot edit |
| --- | --- |
| Protocol name | Metadata `description` and `author` |
| The nine default parameters | |
| Training item parameter overrides | |
| Loop flag | |
| Item description, repeat count, interval duration | |
| Item order, adding and removing items | |

*Add Trial* inserts an interval (duration defaulting to the ITI minimum, or 100 ms if that field is empty) or a training stage 1–6 after the selected item, or at the end if none is selected. New IDs are `interval_<n>` or `stage_<s>_<n>`, using the first unused `n`.

The protocol parameters are disabled until the timeline has at least one item. A training item's parameter fields show the protocol parameters, except the ITI pair, as placeholders. A value entered in a field is saved as an override, and an empty field removes the override. An override of a cue or hold minimum or maximum outside the protocol's range for that pair, or an interval duration outside the ITI range, shows a warning under the field and a warning icon on the item in the timeline. The protocol can still be saved and loaded. The load dialog's timeline shows the same icons, and the device tab shows the number of warnings next to the loaded protocol.

### Saving

The protocol is validated, then written through a save dialog. `modified_at` and `dashboard_version` are set on every save. New protocols default to `<name>.json` in the protocol directory, with the characters `\ / : * ? " < > |` replaced by `_`. Edited protocols default to their original path. The saved protocol becomes the tab's loaded protocol.

## Device

`parseProtocol()` in `device/src/session/protocol.cpp`:

* Requires `format` to be `bbox-protocol` and `format_version` to be `1`.
* Requires `metadata.name` and all nine `parameters`.
* Requires at least one timeline item. Each needs an `id` and a `type` (`training` or `interval`), plus `stage` for training items or `duration_ms` for intervals. `repeat` defaults to 1 and must be at least 1.
* Requires interval `duration_ms` to be non-negative.
* Merges each item's `parameters` over the protocol's, then checks the protocol's parameters and each item's merged set: no negative values, each minimum/maximum pair (ITI, cue, hold) ordered, and `valve_open_ms` within the [pulse limit](device-architecture.md#safety).
* Ignores unknown fields.

A parse error is logged as `[Networking] Invalid message for command "session_start": <reason>`. The device saves the protocol object exactly as received with the session data.

## Validation Differences

The device checks less than the dashboard. It accepts a protocol with duplicate item IDs or unknown fields. It also accepts a training stage outside 1–6. The session is then rejected, as the stage has no implementation.
