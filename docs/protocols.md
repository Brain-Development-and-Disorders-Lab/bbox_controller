# Protocols

Validation, loading, editing, and saving of protocol files. The file format is defined in [shared/README.md](../shared/README.md#protocol-files), with an example in [shared/protocols/example.json](../shared/protocols/example.json). Usage is in [dashboard/README.md](../dashboard/README.md#protocols).

## Dashboard

Implemented in `dashboard/src/lib/protocol.ts` with Zod.

### Validation

* Unknown fields are rejected at every level.
* `session_duration_min` is a positive integer. Durations are non-negative integers. `valve_time_ms` is at least 1 and at most the device's [pulse limit](device-architecture.md#safety).
* `stimulus` and `response.accept` are one of their listed values. The phase outputs, `keep_stimulus`, and `error_timeout.enabled` are booleans.
* `correct_lever` requires a stimulus. An enabled error timeout has a positive `duration_ms`.
* `metadata.name` is not blank. `created_at` and `modified_at` are ISO 8601 datetimes.

### Loading

*Choose a protocol file...* opens a file dialog in the protocol directory. The file is validated and shown in a read-only review dialog with any errors listed. *Confirm* loads it into the device tab and is enabled only for a valid file.

### Editor

*New Protocol* opens a protocol with a 60 min session and the first preset's stage. *Edit Protocol* opens the loaded protocol. *New Protocol* is disabled while a protocol is loaded, and *Edit Protocol* while a session runs.

The editor changes the protocol name, the session duration, and every stage setting. It does not change `metadata.description` or `metadata.author`, and keeps them when saving.

* The trial's phases are shown in the order they run, using IBL's terms: 1 Stimulus Onset, 2 Response, 3a Reward (if correct), 3b Error Timeout (if error), and 4 Inter-Trial Interval.
* The Stimulus Onset phase shows every stimulus presentation the stage can produce, equally likely: what each display shows (vertical bars, horizontal bars, or blank) and the response that is correct.
* The load dialog shows the same preview.
* *Load Preset* replaces the stage with a training stage 1 to 4, keeping the name and session duration.
* Settings that don't apply are hidden: the response window and response lights when no response is accepted, and *Keep stimulus on* without a stimulus or a lever response. Hidden settings keep their values, are saved with the protocol, and have no effect.
* *No limit* sets the response window or retrieval window to 0. A field set to 0 shows as *No limit*.
* The error timeout has an On/Off switch in its header. While it is off, its duration is hidden and kept.

### Saving

The protocol is validated, then written through a save dialog. `modified_at` and `dashboard_version` are set on every save. New protocols default to `<name>.json` in the protocol directory, with `\ / : * ? " < > |` replaced by `_`. Edited protocols default to their original path. The saved protocol becomes the tab's loaded protocol.

## Device

`parseProtocol()` in `device/src/session/protocol.cpp`:

* `format` is `bbox-protocol` and `format_version` is `2`.
* `metadata.name` and `session_duration_min` are present, with `session_duration_min` at least 1.
* Every stage field is present, with a listed value or the right type. Durations and `session_duration_min` are whole numbers within the range of `int`: a value with a fraction, including one written as `1000.0`, is rejected. Durations are not negative, and `valve_time_ms` is between 1 and the [pulse limit](device-architecture.md#safety).
* `correct_lever` requires a stimulus. An enabled error timeout has a positive `duration_ms`.
* Unknown fields are ignored. Fields the stage does not use, such as the response window when `accept` is `none`, are read but have no effect.

A rejected protocol is logged and the message is dropped (see [Dashboard to Device](../shared/README.md#dashboard-to-device)). The device saves the protocol object as received with the session data.
