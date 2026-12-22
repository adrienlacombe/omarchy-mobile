<!-- SPDX-License-Identifier: MIT -->
# Grizzly D1 shared modem backups

Use the [trial gates](../BRINGUP-M1.md#before-every-trial). Run the free
space check on the backup volume before any reboot. Stop below 20 GB.
Keep the store and all trial data private and outside the checkout.
Use a physical owner-only directory named `nv-modem-store` on that
volume. Use absolute paths and a new backup destination every time.

```sh
python3 device/grizzly/bringup/stock-nv-store.py preflight "$work"
```

Only after separate approval and a successful guarded rescue connection,
use the updated host client with the existing private reader socket.
The reader protocol and rescue image are unchanged.

```sh
python3 device/grizzly/bringup/stock-nv-transport.py backup "$trial/nv-backup" --store "$work/nv-modem-store"
tools/nv-backup --grizzly verify "$trial/nv-backup" --store "$work/nv-modem-store"
```

The client requests both modem hashes from the guarded reader independently.
A verified cache hit needs no modem transfer. A miss needs a complete
copy with matching size and digest. If hashing is unavailable, the client
requires two matching full reads while the reader remains available.
A failed guard or a lost connection cannot establish a valid backup.
The other seven partitions always need fresh full copies and device hashes.
Stop on any error. Keep incomplete outputs private for review. Never reuse
a failed directory or override a damaged object.

The marker records each modem's logical name, digest and work-relative
path. Verification derives allowed paths from validated digests under
the explicitly supplied store. Both logical names remain in SHA256SUMS.
Use the verifier for compact copies. Generic checksum tools expect all
files in one directory and work on standalone copies.

## Offline recovery

```sh
tools/nv-backup --grizzly materialize "$trial/nv-backup" "$new_dir" --store "$work/nv-modem-store"
(cd "$new_dir" && shasum -a 256 -c SHA256SUMS)
```

This creates a verified standalone directory and never writes to the
phone. To create a compact copy from an existing standalone D1 rescue
backup, use `compact` in place of `materialize` with a new destination.
Both operations preserve their source. A compact backup depends on its
store. Keep the store out of trial cleanup and preserve a separate
verified recovery copy against disk failure.
