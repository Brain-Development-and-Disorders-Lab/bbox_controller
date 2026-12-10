# Protocols

Validation, loading, editing, and saving of protocol files. The file format is defined in [shared/README.md](../shared/README.md#protocol-files), with an example in [shared/protocols/example.json](../shared/protocols/example.json). Usage is in [dashboard/README.md](../dashboard/README.md#protocols).

## Dashboard

Implemented in `dashboard/src/lib/protocol.ts` with Zod.

### Validation

* Unknown fields are rejected at every level.
* All five parameters are required. `session_duration_min` is a positive integer. The others are non-negative integers. `water_reward_ms` is at most the device's [pulse limit](device-architecture.md#safety).
* Timeline items: `id` non-empty and unique, `repeat` a positive integer (default 1), `stage` 1 to 4 for training items.
* A training item may override only the parameters its stage uses, with the same rules. An interval item may override only `inter_trial_interval_ms`.
* `metadata.name` is not blank. `created_at` and `modified_at` are ISO 8601 datetimes.
* The timeline has at least one item.

### Loading

*Choose a protocol file...* opens a file dialog in the protocol directory. The file is validated and shown in a read-only review dialog with any errors listed. *Confirm* loads it into the device tab and is enabled only for a valid file.

### Editor

*New Protocol* opens an empty protocol with default parameters (60 min session, 0 reaction window, 0 reward retrieval, 20000 ms inter-trial interval, 100 ms water reward). *Edit Protocol* opens the loaded protocol. *New Protocol* is disabled while a protocol is loaded, and *Edit Protocol* while a session runs.

The editor changes the protocol name, the five parameters, the loop flag, and each item's parameter overrides, description, repeat count, and position. It adds and removes items. It does not change `metadata.description` or `metadata.author`, and keeps them when saving.

* *Add Trial* inserts an interval or a training stage 1 to 4 after the selected item, or at the end if none is selected. A new item has no overrides. New IDs are `interval_<n>` or `stage_<s>_<n>`, using the first unused `n`.
* A training item shows only the parameters its stage uses, and an interval only the inter-trial interval, with the protocol values as placeholders. A value entered is saved as an override. An empty field removes the override.
* *No limit* sets the reaction window or reward retrieval to 0. A field set to 0 shows as *No limit*.

### Saving

The protocol is validated, then written through a save dialog. `modified_at` and `dashboard_version` are set on every save. New protocols default to `<name>.json` in the protocol directory, with `\ / : * ? " < > |` replaced by `_`. Edited protocols default to their original path. The saved protocol becomes the tab's loaded protocol.

## Device

`parseProtocol()` in `device/src/session/protocol.cpp`:

* `format` is `bbox-protocol` and `format_version` is `1`.
* `metadata.name` and all five `parameters` are present, with `session_duration_min` at least 1.
* The timeline has at least one item. Each has an `id` and a `type` (`training` or `interval`), and training items have a `stage` from 1 to 4. `repeat` defaults to 1 and is at least 1.
* Each item's `parameters` are merged over the protocol's. The protocol's parameters and each merged set have no negative values, and `water_reward_ms` is within the [pulse limit](device-architecture.md#safety).
* Unknown fields are ignored.

A rejected protocol is logged and the message is dropped (see [Dashboard to Device](../shared/README.md#dashboard-to-device)). The device saves the protocol object as received with the session data.

The device accepts duplicate item IDs, unknown fields, and overrides of parameters a stage does not use. The dashboard rejects them.
