# CleanX for developers and coding agents

CleanX is written in [Blood](https://github.com/anomalyco/blood) 0.0.19. Everything below is a contract between packages: change this page in the same commit as the code.

## Set up

1. `mise install`
2. Linux: `clang lld wayland-devel libxcb-devel libxkbcommon-devel libxkbcommon-x11-devel freetype-devel harfbuzz-devel fontconfig-devel` from the distribution, and `wgpu-native` 29 (`brew install wgpu-native`, or set `WGPU_NATIVE` to its folder).
3. `tools/setup.sh` fetches Blood's own packages into `pkg/` at a pinned commit. Never edit or commit `pkg/`.
4. `. tools/env.sh`, then use `blood`. `tools/check.sh [package...]` checks, lints and tests.

## Packages

| Package | Role | May depend on |
|---|---|---|
| `cleanx.core` | the scanned tree, statistics, formatting; pure | nothing |
| `cleanx.platform` | volumes, free space, trash; the only package with C calls | nothing |
| `cleanx.scan` | bounded parallel scan | `core`, `platform`, `walk` |
| `cleanx.cleanup` | deletion rules and execution | `core`, `platform` |
| `cleanx.history` | saved summaries and settings | `core`, `bsqlite` |
| `cleanx.app` | the window | all of the above, `ui` |

## `cleanx.core`

Types are in `core/model.blood`. The tree stores columns, not node objects. Children of a folder are contiguous, so a folder is `(first_child, child_count)`.

- `Builder.new(root_path: [u8], root: Entry) -> Builder`
- `Builder.add_dir(mut b, dir: NodeId, move entries: Vec<Entry>) -> NodeId` stores the contents of `dir` once and returns the id of the first child. Child `i` is `first + i`.
- `Builder.mark(mut b, dir: NodeId, gap: Gap)`
- `Builder.finish(move b) -> Tree` charges each hard-linked file once, to the link whose full path sorts first by bytes, then sums folders bottom up. A folder's size is its own size plus the sum of its children, as `du` counts; a folder that could not be read keeps its own size. Sums saturate at `u64` max. The result does not depend on the order of `add_dir` calls.
- `Tree` reads: `len`, `name(id) -> [u8]`, `path(id) -> Vec<u8>`, `kind`, `gap`, `identity`, `nlink`, `parent(id) -> Option<NodeId>`, `children(id)` (an iterator), `contains(id)`, `size(id, SizeMode) -> u64` (0 for a hard link charged elsewhere), `file_count(id)` and `dir_count(id)` (entries below `id`, where everything but a folder is a file), `gap_count()` (mount points included), `unreadable() -> Vec<NodeId>` (sorted by path).
- `Tree.remove(mut t, id, how: Removal) -> bool` returns `false` for the root and for an entry already removed; other ids stay valid. It detaches a subtree and fixes every ancestor. A hard-linked file that keeps another link in the tree moves its size to the first remaining link. The result reads the same as a tree built without that subtree. `Removal` is `Moved` (trash: every link still exists, `nlink` stays) or `Deleted` (`nlink` of the remaining links drops by the number of links removed).
- `Tree.reclaimable(t, ids: [NodeId]) -> u64` counts the own size of selected folders and only the files whose every link (`nlink`) is inside the selection. Nested selections count once.
- Views are `Tree` methods ending with a `SizeMode`:
  - `visible_rows(open: Set<NodeId>, filter: Filter, sort: Sort, mode) -> Vec<Row>`: the root is the first row, `Row { id, depth }`. A file matches when its size is within `min..=max` and `text` is in its name or in a folder above it below the root, ignoring ASCII case. Its ancestors stay visible. A filter that matches nothing gives no row.
  - `top_files(under, n, mode) -> Vec<NodeId>`, largest first.
  - `by_extension(under, n, mode) -> Vec<ExtensionShare>`, largest first, in lower case. `.bashrc` has no extension; files without one share the empty extension.
  - `size_histogram(under, mode) -> Vec<SizeBucket>`: `min` and `max` can be passed to `Filter`.
- `treemap(items: [u64], w: f32, h: f32) -> Vec<Rect>` is squarified and keeps the order of `items`.
- `format_bytes(u64) -> str`, `format_duration_ms(u64) -> str`, `format_count(u64) -> str` in French, with binary units written `Kio`, `Mio`, `Gio` and no-break spaces.

## `cleanx.platform`

- `shareable service Volumes`: `list() -> Vec<Volume> fails { PlatformError }` and `space(path: [u8]) -> Space fails { PlatformError }`.
- `Volume { mount_point: Vec<u8>, device: str, fs: str, kind: VolumeKind, group: str, space: Space }`. `kind` is `Local`, `Removable`, `Network` or `Virtual`; virtual file systems are left out of `list()`. Volumes with the same `group` share their free space (Btrfs subvolumes).
- `Space { total, used, available }`: `available` is what the user can really use.
- `shareable service Mounts`: `all() -> Vec<Vec<u8>>` lists every mount point, virtual ones included, and is read again at each call.
- `shareable service Trash`: `put(path: [u8], expect: Expected) -> Trashed fails { TrashError }`. `Expected { dev, ino, dir: bool }` describes the entry the user chose. The entry is moved without ever replacing another file, then compared with `expect`; on a mismatch it is moved back and the call fails `Changed`. There is no fallback to permanent deletion.
- `shareable service Remover`: `remove(path: [u8], expect: Expected, mut report: RemoveReport) fails { RemoveError }` deletes permanently, through directory handles, never following a link or entering a mount. `RemoveReport` counts removed entries and bytes and lists what could not be removed.
- Every service has a `.Live` layer and a `.Memory` layer for tests.

## `cleanx.scan`

- `shareable service Source`: `root(path: [u8]) -> RootInfo` and `list(path: [u8]) -> Listing`, both failing `SourceError { errno }`. `Source.Live` reads the disk, `Source.Memory` serves a fake tree with chosen errors.
- `run(path: [u8], opts: ScanOptions, progress: Progress) -> Outcome needs { Source, std.tasks.Tasks }`.
- `Outcome` is `Complete(Tree)`, `Partial(Tree)`, `Cancelled` or `Failed(ScanFailure)`. A folder that cannot be read is marked with a `Gap`; it is never a silent zero. `MountPoint` gaps are expected and do not make a scan partial.
- `Progress` holds atomics: files, folders, bytes, errors and the cancel flag. The window reads it while the scan runs.

## `cleanx.cleanup`

- `plan(tree, ids, ctx: Guard) -> Plan` is pure. It drops selections nested in another selection and refuses, with a reason: a volume root, a mount point or a folder containing one, a system folder, the home folder or a parent of it, a trash folder, CleanX's own data, the scan root, and anything under a `Gap`.
- `execute(plan, mode: Mode, progress) -> Report needs { Mounts, Trash, Remover, std.sys.Clock }` reads the mounts again and repeats the checks just before each action. `Mode` is `Trash` or `Permanent`.
- Each item ends as `Trashed`, `Deleted`, `PartlyDeleted`, `Changed`, `Refused` or `Failed`. `Report.gone()` lists the ids to pass to `Tree.remove`, with their `Removal`.

## `cleanx.history`

- `Store.open(path: str) -> Store`, `record_scan(ScanRecord)`, `record_cleanup(CleanupRecord)`, `recent(n) -> Vec<Event>` (newest first), `clear`, `settings`, `save_settings`. All need `{ std.sys.Fs, std.sys.Clock }` and fail `StoreError`.
- It keeps the last 200 events and never the tree. `clear` also rewrites the file, so that erased paths do not stay in free pages.
- `Store` holds only the path: each call opens the file, does one transaction and closes it. Nothing stays locked between calls. A call waits up to 5 seconds for another window, then fails `Locked`. A write waits for the disk (half a second was measured on a busy one), so never call the store from the window's thread.
- The caller gives the times, read from `std.sys.Clock.wall()`.
- `StoreError` is `Damaged`, `Newer { version }`, `Locked`, `Full` or `Inaccessible`. A damaged file or one from a newer version is never written to.
- To change the schema, append a step to `MIGRATIONS` in `history/schema.blood`; never edit an existing step. The number of steps is the file's `user_version`.

## Rules

- No comments in the code: names and types carry the meaning.
- States that cannot exist must not compile: prefer an enum to flags.
- Paths and names are bytes. Convert to text only to show them.
- Tests that delete anything work only inside `std.r#test.TempDir`.
- Tests are native. `--engine vm` refuses every system effect, so it only suits `core` and task-order tests.
- Never compare `st_dev` with the device in `/proc/self/mountinfo`: they differ on Btrfs. Use the mount id from `statx`.
- To run the window without a screen or a GPU: `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.x86_64.json <binary> --headless-render out.png --frames 20`.
