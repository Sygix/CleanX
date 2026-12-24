# CleanX

**See what fills your disk, and clean it without fear.**

![CleanX showing the folders, the map and the largest files of a home folder](https://github.com/user-attachments/assets/b7f9fd1f-a076-4836-82b1-db4c999f752e)

- **Exact sizes.** Totals match `du`, with hard links, sparse files and mounted disks counted correctly.
- **Everything on one screen.** Folders, map, largest files, types and sizes follow each other as you click.
- **Trash first.** Permanent deletion is a separate choice, checked again and confirmed every time.
- **Hard to misuse.** System folders, mounted disks, your home folder itself and anything the scan could not read are refused, with the reason.
- **Honest reports.** CleanX tells you what moved, what was really freed and what stayed in place.
- **Private.** No network, no account. The history stays on your computer and can be erased.

| | |
|---|---|
| ![Disks and recent activity](https://github.com/user-attachments/assets/d0c2861b-6ede-4161-bf16-da9f8c1e2d7a) | ![Files filtered by type and size](https://github.com/user-attachments/assets/27291426-b18a-413a-b918-76421f462b7a) |
| Pick a disk or any folder. | Filter by name, type or size. |
| ![Confirmation of a permanent deletion](https://github.com/user-attachments/assets/5ce852da-6877-4c2b-b3cc-31196384e54f) | |
| Nothing is erased for good without this. | |

## Try it

CleanX runs on Linux and is built from source for now. Its interface is in French.

1. Install [mise](https://mise.jdx.dev) and the libraries listed in the [developer guide](docs/developers.md#set-up).
2. Run `mise install`, then `tools/setup.sh`, then `tools/build.sh`.
3. Start `dist/cleanx`, or `dist/cleanx /a/folder` to scan it at once.

Keep backups. CleanX is young, and so is [Blood](https://github.com/anomalyco/blood), the language it is written in. macOS and Windows are not supported yet.

[User guide](docs/guide.md) · [Developer guide](docs/developers.md)

## License

CleanX is free software under the [GNU AGPL, version 3 or later](LICENSE). It includes packages from Blood, under the MIT license, copyright 2026 Anomaly.
