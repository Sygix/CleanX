# CleanX

**See what fills your disk, and clean it without fear.**

CleanX is being rewritten as a native application in [Blood](https://github.com/anomalyco/blood). This branch is under construction: the window is not ready yet. The previous version, in Go and React, is on [`main`](https://github.com/Sygix/CleanX/tree/main).

Ready and tested on Linux:

- a fast scan whose totals match `du`
- a move to the trash, or a permanent removal, that checks each entry before touching it
- rules that refuse system folders, mounted disks and folders that could not be read
- a private history of scans and cleanups

To build and test it, see the [developer guide](docs/developers.md).

## License

CleanX is free software under the [GNU AGPL, version 3 or later](LICENSE). It includes packages from Blood, under the MIT license, copyright 2026 Anomaly.
