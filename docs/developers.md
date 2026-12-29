# CleanX for developers and coding agents

CleanX is written in [Blood](https://github.com/anomalyco/blood) 0.0.25. Everything below is a contract between packages: change this page in the same commit as the code.

## Set up

1. `mise install`
2. Linux: `clang lld wayland-devel libxcb-devel libxkbcommon-devel libxkbcommon-x11-devel freetype-devel harfbuzz-devel fontconfig-devel` from the distribution, and `wgpu-native` 29 (`brew install wgpu-native`, or set `WGPU_NATIVE` to its folder).
3. `tools/setup.sh` fetches Blood's own packages into `pkg/` at a pinned commit. It then applies `patches/`, our changes to the `ui` package. Never edit or commit `pkg/`: change a patch, and `tools/setup.sh` fetches everything again. On Windows they make a line of the wheel setting 32 points instead of 8, because a line is a row of our lists: the default of 3 lines moves three rows, not three quarters of one.
4. `. tools/env.sh`, then use `blood`. `tools/check.sh [package...]` checks, lints and tests.
   `tools/build.sh` makes a release build in `dist/`: `cleanx`, `cleanx-reader`, the graphics library and the licences.
5. `tools/ci.sh PART...` does a part of this from nothing on a clean `ubuntu-24.04` machine of GitHub Actions. It installs packages and writes in `/opt`: never run it on your own system. `static` checks and lints every package, `app`, `look` and `rest` test the groups of `tools/packages.sh`, and `build` runs `tools/build.sh`. Several parts share one preparation. `tools/ci-mirror.sh`, `tools/ci-package.sh` and `tools/ci-prove.sh` are for the same machine only: they need its Docker and its list of mirrors, and leave containers running.

   The programs are built on Ubuntu 24.04 because a newer system would make them need a newer glibc than the packages promise. The work starts while the packages are still being installed: the `clang` that comes first on `PATH` waits for them. It also names GCC 13, whose start-up files end up in the program, because the machine has several.

   LLVM 20 compiles everything there, in two ways. `cleanx` goes through `clang`. The tests, without optimisation, and `cleanx-reader` go through the LLVM library that Blood loads, and `clang` links them. When Blood does not find that library it uses `clang` and does not say so: `tools/ci.sh` stops if the one of the tests is missing. On Windows `clang` compiles the tests and the program.

   Run the tests as an ordinary user, because several of them check nothing for root, and without an AppArmor profile: AppArmor refuses paths longer than 8192 bytes, and the tests build longer ones. `tools/ci.sh` refuses root.

Windows: `tools/ci-windows.ps1` needs a clean GitHub Actions `windows-2025` machine, with its Visual Studio Build Tools and LLVM. `-Task test` runs the tests that apply to Windows, and only them: `blood check` and `blood lint` run on Linux. `-Task build` builds the program, packs the `.zip`, extracts it and opens the window from it. `tools/build-windows.ps1 OUTPUT` builds `CleanX/CleanX.exe`: it links the C runtime of Visual Studio into the program and refuses a build that would still need its DLL, or that holds the path of the checkout, of the compiler's cache or of your home folder. `tools/open-windows.ps1 PROGRAM OUTPUT` opens the window, scans a small folder, closes it and keeps two captures. It first hides the desktop behind a plain window, because a window that has drawn nothing can let it show through. Once the window has drawn something, or after 40 seconds, it waits six seconds more and takes the capture. A window that stopped, no longer answers or holds little more than a plain colour is refused. On a machine without a graphics card Windows draws it with WARP.

For the Linux installers, run `tools/package-linux.sh rpm OUTPUT_DIRECTORY`
with `rpmbuild`, or `tools/package-linux.sh deb OUTPUT_DIRECTORY` with
`dpkg-deb`. Both package an existing x86-64 build from `dist/`, under the version
in `cleanx/app/package.blood`, and refuse one that needs more than glibc 2.38.
They install the app and its reader together in `/usr/libexec/cleanx` as
root-owned files, with a `cleanx` command and an application-menu entry.

For the portable build, put [appimagetool](https://github.com/AppImage/appimagetool/releases)
on `PATH` and run `tools/package-linux.sh appimage OUTPUT_DIRECTORY`.
Set `APPIMAGE_RUNTIME` to use a local x86-64 type 2 runtime instead of letting
appimagetool download one. The AppImage has no privileged reader: its portable
mount or extraction directory cannot provide the root-owned installation path
that the native packages give it.

## Continuous integration and releases

`.github/workflows/test.yml` runs on each push to `main` and each pull request to `main`. Its jobs run side by side, and none waits for another:

- `linux-test` checks and lints every package, and tests them in the groups `app`, `look` and `rest` of `tools/packages.sh`.
- `linux-build` makes `dist/`, then the `.rpm`, the `.deb` and the AppImage at the same time with `tools/ci-package.sh prove`. Each package is proved as soon as it is made, on Fedora 45 or Ubuntu 24.04, by `tools/ci-prove.sh` in two containers. The bare one installs or extracts it and checks its files and libraries, so that nothing hides a missing dependency. The other already has the software Vulkan driver, installed by `tools/ci-package.sh prepare` during the build, and draws the window: a picture of a single colour is refused. The two containers share the package lists, which are fetched once. Each `dnf` works on its own copy, because two of them on one cache delete each other's packages. The packages are kept only when all three are proved.
- `windows-test` runs the tests that apply to Windows, in the same groups. The group of `history` keeps its temporary files on the second disk of the machine: `history` waits for the disk at each write, and the system disk is slow to answer.
- `windows-build` makes the `.zip` and opens the window from it. Its captures are the artifact `windows-captures`.

The Windows jobs fetch the commit with git itself, because `actions/checkout` starts dozens of processes and Windows is slow to start them.

Ubuntu's packages come from the mirror next to the machine, normally much faster than the others. `tools/ci-mirror.sh` asks it for a file eight times and leaves it for the next one if an answer takes more than a second: in one region some of its answers are so slow that a job reaches its time limit. It also names the mirrors in `http`, because a bare Ubuntu container has no certificates: `apt` checks the signature of what it gets.

The package lists, the packages, the container images and the commit on Windows are tried up to four times, with a pause, because the network can fail. The package to prove is installed only once, and no build, test or proof is ever tried again.

The four files are artifacts of the run, ready to download and try. A new package is tested on both systems without changing a list, in the group `rest` unless `tools/packages.sh` puts it in another. If it has nothing to test on Windows, name it in `tools/ci-windows.ps1` next to `access` and `reader`.

To release:

1. Change `version` in `cleanx/app/package.blood`. It is the only place that holds the version: `2.1.0`, or `2.1.0-rc.1` for a pre-release.
2. Merge into `main`.
3. Tag what is on GitHub, not your local branch, with the version after a `v`: `git fetch origin && git tag v2.1.0 origin/main && git push origin v2.1.0`.

`.github/workflows/release.yml` runs the same jobs on the tagged commit. When all of them pass, it creates the GitHub release with the four files, their `SHA256SUMS` and notes made from the merged pull requests. It publishes nothing if a job fails, if the tag is not the version, if the tag moved during the run, or if this version already has a release, a draft included.

If a release fails:

- A passing problem, such as the network: run the failed jobs again.
- `publish` stopped and left a draft: delete the draft first, then run the job again.
- A wrong tag or version: delete the tag on GitHub and in your checkout, fix, then tag again.

Each downloaded tool is pinned by its SHA-256 in `tools/`. To change the AppImage runtime, also name its commit in `packaging/linux/AppImage-runtime.txt`: `tools/ci-prove.sh` compares them.

## Packages

| Package | Role | May depend on |
|---|---|---|
| `cleanx.core` | the scanned tree, statistics, formatting; pure | nothing |
| `cleanx.windows` | files and the Recycle Bin of Windows, in C behind `Calls`; every call fails `ENOSYS` elsewhere | nothing |
| `cleanx.platform` | volumes, free space, trash | `windows` |
| `cleanx.scan` | bounded parallel scan | `core`, `walk`, `windows` |
| `cleanx.access` | reads folders that need the administrator's permission | `core`, `platform`, `scan` |
| `cleanx.reader` | the `cleanx-reader` program, the only part that runs as root | `access`, `scan`, `windows` |
| `cleanx.cleanup` | deletion rules and execution | `core`, `platform` |
| `cleanx.history` | saved summaries and settings | `core`, `bsqlite` |
| `cleanx.look` | design system and visual components, no state | `core`, `motion`, `ui` |
| `cleanx.app` | the window | all of the above, `ui` |
| `cleanx.app.tour` | every screen and state with invented data, for captures | `app` |

## `cleanx.core`

Types are in `core/model.blood`. The tree stores columns, not node objects. Children of a folder are contiguous, so a folder is `(first_child, child_count)`.

- `Builder.new(root_path: [u8], root: Entry) -> Builder`
- `Builder.add_dir(mut b, dir: NodeId, move entries: Vec<Entry>) -> NodeId` stores the contents of `dir` once and returns the id of the first child. Child `i` is `first + i`.
- `Builder.mark(mut b, dir: NodeId, gap: Gap)`
- `Builder.finish(move b) -> Tree` charges each hard-linked file once, to the link whose full path sorts first by bytes, then sums folders bottom up. A folder's size is its own size plus the sum of its children, as `du` counts; a folder that could not be read keeps its own size. Sums saturate at `u64` max. The result does not depend on the order of `add_dir` calls.
- `Builder.start_copy(b) -> Copy`, `copy_more(b, mut copy, most) -> bool` and `Copy.finish(move c) -> Tree` copy a tree that is still being built, a few thousand entries at a time, so that a lock is held only for a moment. The result is the tree of what was there when the copy started, under the ids they keep to the end. Such a tree `is_growing()`, `is_awaited(id)` is true for a folder with something below it still to be read, and `cleanx.cleanup.plan` refuses everything in it.
- `Tree` reads: `len`, `name(id) -> [u8]`, `path(id) -> Vec<u8>`, `kind`, `gap`, `identity`, `parent(id) -> Option<NodeId>`, `children(id)` (an iterator), `contains(id)`, `size(id, SizeMode) -> u64` (0 for a hard link charged elsewhere), `file_count(id)` and `dir_count(id)` (entries below `id`, where everything but a folder is a file), `gap_count()` (mount points included), `unreadable() -> Vec<NodeId>` (sorted by path).
- `Tree.remove(mut t, id, how: Removal) -> bool` returns `false` for the root and for an entry already removed; other ids stay valid. It detaches a subtree and fixes every ancestor. A hard-linked file that keeps another link in the tree moves its size to the first remaining link. The result reads the same as a tree built without that subtree. `Removal` is `Moved` (trash: every link still exists, `nlink` stays) or `Deleted` (`nlink` of the remaining links drops by the number of links removed).
- `Tree.contents(id) -> Contents { bytes, files, folders, seal }` compares two scans of the same place. `bytes` counts every hard link and `seal` depends on each identity and size, not on their order. `Entry.contents()` gives the same for one file.
- `Tree.graft(mut t, parts: Vec<Graft { at, found }>)` puts trees read later in place of the contents of the folders `at`, which must be in the tree and not inside each other. Ids of the other entries stay valid, those of the former contents of `at` do not, and the result reads the same as a scan that read everything at once. `Tree.entry(id)` gives an entry with its own size, as it was given to the builder.
- `Tree.restrict(id)` marks a folder that was read with the administrator's permission, and `is_restricted(id)` tells it. The mark does not say anything about sizes: it keeps the folder out of cleanups.
- `Tree.reclaimable(t, ids: [NodeId]) -> u64` counts the own size of selected folders and only the files whose every link is inside the selection. Nested selections count once.
- Views are `Tree` methods ending with a `SizeMode`:
  - `sorted(ids, sort: Sort, mode) -> Vec<NodeId>`: `Sort { key, descending }`, with the name to settle equal sizes.
  - `largest(under, n, mode, keep) -> Largest { ids, found }`: the `n` largest entries below `under` that `keep` accepts, and how many it accepted. With `is_named(id, folded(text))` it is the search, ignoring ASCII case. It walks the whole subtree at once; `hunt`, `Hunt.advance(t, entries, keep) -> bool` (`true` when done) and `Hunt.finish` do the same in steps.
  - `tally(groups, mode, group_of) -> Tally`: `total(tree, folder, group)` is what each group weighs below a folder, and `group(id)` the group of a file or the main one of a folder. It keeps one byte for each entry, so that opening a folder costs no walk.
- `treemap(items: [u64], w: f32, h: f32) -> Vec<Rect>` is squarified and keeps the order of `items`.
- `format_bytes(u64) -> str`, `format_duration_ms(u64) -> str`, `format_count(u64) -> str` in French, with units of a thousand written `Ko`, `Mo`, `Go`, one decimal below 100, and no-break spaces.

## `cleanx.windows`

- Paths are written with `/` everywhere in CleanX: `C:/Users/me`, `C:/`, `//server/share`. `cleanx.app` shows them with `\`, and only this package turns them into what Windows wants, without a length limit.
- `open_root(path)` follows links, as the user names a folder. `reach(path)` takes a real path and fails `ELOOP` when a link is on the way, or `ENOTSUP` when Windows cannot tell where the folder really is. Both give an `Opened`: the handle, a `Stat` and the real path. `locate(path)` gives the real path and the `Stat` of anything, as a `Found`, and keeps nothing open. Then `Handle.open(name, purpose)` opens one entry of an opened folder and never goes through a junction or a symbolic link: a link is opened itself. `Purpose` is what will be done with it: `Look` reads its `Stat`, `List` reads a folder, `Remove` erases or moves it, `Empty` reads a folder then erases it.
- `Stat.kind()` is `Dir`, `File`, `Link` or `Mount`: a folder where a disk is mounted is a `Mount`, and any junction a `Link`, even to another disk. `reach` enters a `Mount` that ends its path, because the disk there can be scanned under that name. `Stat.is_former_place()` recognises the links Windows keeps where a folder used to be (`Application Data`, `Local Settings`; the names depend on the language) by the marks Microsoft documents for them: hidden and system. OneDrive files that are not on the disk are measured without being downloaded. FAT and exFAT give no number to the top of a disk: its `Stat` then has one that no entry can have.
- `Batch.fill` and `Batch.next` read a folder block by block, with sizes, identities and link counts, and tell which entries the user may not take out of it.
- Windows gives sizes as signed numbers, and a negative one is not a size. When the answer about an entry holds one, the size in the listing of the folder takes its place if it is about the same file. Without another answer it counts for 0, as a mount point does, and nothing else changes for the entry: no `Stat` that leaves this package has a size above `std.i64.MAX`.
- `mounts()` lists every folder that leads to a disk: `C:/`, and the real path of each folder where a disk is mounted, whatever the name it was mounted under. Windows gives the names one disk at a time. When a disk goes away meanwhile, the whole list is made again, and after four failures it is an error: no disk is ever left out of the answer.
- `Handle.remove` erases the opened entry, whatever its name has become. `Handle.recycle(path, only)` moves the opened entry into the Recycle Bin of its disk and writes the notice Explorer needs to restore it, or does the same in the folder `only`. A disk without a Recycle Bin is `ENOTSUP`, and so is a disk of another computer, under its letter or as `//server/share`: nothing is erased instead. The Recycle Bin is used only on a fixed disk that keeps the rights of each file, as NTFS does. A USB stick has none, and on FAT or exFAT Explorer does not look in the folder of each user, so the entry would disappear from its view. An entry that is, or contains, a file whose data is only online is `ENOTSUP` too: the bin would receive it without its data. `FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS` and `OFFLINE` are read on the entry and on everything below it; `RECALL_ON_OPEN` only below it, because Windows gives that one only when it lists a folder. A folder below the entry that cannot be read is an error, because it could hide one.
- On Windows, whoever provides a live layer of `scan`, `platform` or `history` also needs `std.Unsafe`. It is not for the calls of this package: there, `std.os.DirFd` goes through Blood's own table of open files, which Blood counts as unsafe, and it counts what both the Linux half and the Windows half of a layer may reach. Only `main` and tests can open it. Put `provide { std.Unsafe }` right around the `provide` of the live layers and nowhere wider; no function of CleanX asks for it.
- The tests that need a real Windows disk are in the `windows_tests.blood` of `platform`, `scan` and `cleanup/live`. Mapping a network disk or attaching a disk changes the whole machine, and Blood 0.0.25 runs the tests of a package at the same time, but one package after the other: whatever does so belongs in the single test of `platform/disks`. Check that order again when Blood changes. That test is tagged `administrator`: in an ordinary terminal, leave it out with `--skip-tag administrator`.

## `cleanx.platform`

- `shareable service Volumes`: `list() -> Vec<Volume>` and `space(path: [u8]) -> Space`, both failing `PlatformError`.
- `Volume { mount_point: Vec<u8>, fs: str, kind: VolumeKind, group: str, space: Space }`. `kind` is `Local`, `Removable`, `Network` or `Virtual`; virtual file systems, bind mounts and mounts whose space cannot be read are left out of `list()`. Volumes with the same `group` share their free space (Btrfs subvolumes).
- `Space { total, used, available }`: `available` is what the user can really use.
- `shareable service Mounts`: `all() -> Vec<Vec<u8>> fails { PlatformError }` lists every mount point, virtual ones included, and is read again at each call. A table that cannot be read is a failure, never an empty list.
- `shareable service Trash`: `put(path: [u8], expect: Expected) -> Trashed fails { EntryError }`. `Expected { dev, ino, dir: bool }` describes the entry the user chose. The entry is moved without ever replacing another file, then compared with `expect`; on a mismatch it is moved back and the call fails `Changed`. There is no fallback to permanent deletion.
- `shareable service Remover`: `remove(path: [u8], expect: Expected, mut report: RemoveReport) fails { EntryError }` deletes permanently, through directory handles, never following a link or entering a mount. A folder keeps its name while it is emptied: the opened folder itself is compared with `expect`, so a folder swapped in later is never emptied. Any other entry is first renamed `.cleanx-removing-<pid>-<n>` beside itself, compared, then deleted. `RemoveReport` counts removed entries, freed bytes (a hard-linked file counts with its last link) and failures, and lists the first 1000 failures. A folder that is only partly removed is not an error: read `report.failed`; what is left is at its original path.
- `EntryError`: `Changed` (missing, replaced, or reached through a link), `HoldsMount`, `Unsupported` (no usable trash on that disk, another file system, or a file system that cannot rename without replacing), `Displaced { at }` (the entry could not go back because its name was taken; it is safe at `at`), `Os { errno }`.
- Paths given to `put` and `remove` are absolute and have no link in their parent folders, so a scan root must be resolved before it is scanned.
- `shareable service Rights`: `may_part(path, expect, how: Parting) -> bool` fails `EntryError`. It tells whether the user may take this entry out of its folder: the folder is writable and searchable, a sticky folder keeps the entries of others, and nothing is immutable or append-only. A folder must also be writable itself to be `Moved`. It says nothing about what is inside a folder to be `Erased`. On Windows it opens the entry with the right to delete it, which asks the entry and its folder at once, and `how` changes nothing. When Windows denies it, the answer is `false` before the entry could be compared with `expect`: only a replaced entry that may be deleted is `Changed`. A link that is a former place is `false` too. `Rights.Memory(kept)` refuses the listed paths.
- `shareable service Places`: `locate(path: [u8]) -> Located { path, id: Option<Expected> } fails { PlatformError }` follows links and gives the real path and identity. `id` is `.None` when nothing is there; the path is then resolved as far as it exists. Anything else that prevents identification is a failure. `Places.Memory` takes a list of `FakePlace { path, found }`; other paths are missing.
- Every service has a `.Live` layer and a `.Memory` layer for tests. The live layers need `std.os.Libc` and `PlatformSys`; `Trash.Live(place)` also needs `std.sys.Clock`: `TrashPlace.Usual { home: home_trash(os) }` uses that folder or the trash of the entry's own disk, and `TrashPlace.Only { folder }` never any other than its folder, so that an entry on another disk is `Unsupported`. Tests always pass a folder inside their `TempDir`. `Trash.Memory` and `Remover.Memory` take a list of `FakeEntry` and log what they took in `Trash.Log` and `Remover.Log`.
- `root_len(os, path)` and `above(os, path)` cut a path without going above `/`, or on Windows `C:/` or `//server/share`. `with_slashes(os, path)` turns the `\` of a Windows path into `/`: call it on every path that comes from outside, typed, given as an option or read from the environment. All three take the system as a value, so the rules of Windows are tested on Linux too.
- On Windows (`platform/windows/`), `Mounts` lists each drive and each folder where a disk is mounted, `home_trash(os)` is `.None` because each disk has its own Recycle Bin, and `Trash`, `Remover`, `Rights` and `Places` compare the volume and the file number of the opened entry. `Remover` deletes the opened entry itself, so it does not rename it first. The live layers need `cleanx.windows.Calls`.
- On macOS `Volumes` and `Mounts` exist but have never run on a real machine; `Places`, `Trash` and `Remover` fail `Unsupported`.

## `cleanx.scan`

- `run(path: [u8], opts: ScanOptions, progress: Progress) -> Outcome needs { Source, std.tasks.Tasks }` returns an `Outcome` in every case but a trap, which ends the whole process. `ScanOptions.workers` is 8 by default and at most 8; fewer start when the process may open few files.
- `path` may be any folder, a mount point included, and may go through links. The scan follows them once: `Tree.path(ROOT)` is the real path of the folder it opened, as `Trash` and `Remover` require.
- `Outcome` is `Complete(Tree)`, `Partial(Tree)`, `Cancelled` or `Failed(ScanFailure)`. `ScanFailure` is `NotFound`, `NotAFolder`, `Denied`, `VirtualFileSystem` (the root is in `/proc`, `/sys` or alike, where sizes mean nothing), `Changed` (only from `Source.reach`) or `Unreadable { errno }`.
- A folder that cannot be read, or not to its end, is marked `Unreadable` and keeps what was read; it makes the scan `Partial`. That includes a folder that disappeared or became a link after it was listed. A file that disappeared is left out.
- An entry on another mount is a `MountPoint` gap of size 0, a single file included, and does not make a scan partial. Mounts are compared by `statx` mount id; a Btrfs subvolume that is not mounted by itself is entered. On Windows they are compared by volume, and a junction is a link, never entered.
- `Progress.new()`, `counts() -> Counts { files, folders, bytes, errors }`, `cancel()` and `is_cancelled()` work from any thread. Use a new one for each scan. `bytes` counts every hard link, so it can exceed the final size. A cancel is seen after at most one block of about 1000 entries. `peek() -> Option<Tree>` copies what the running scan has found so far, and is `None` before, after, and once cancelled. `Progress` holds a lock, so it ends with `close()`.
- `shareable service Source` gives access to folders through handles, because a path can be longer than the system accepts: `root(path)`, `reach(path, expect)`, `open(parent, name)`, `read(folder, mut listing) -> bool` (one block at a time, `false` at the end), `close(folder)` and `handle_limit()`. `Source.Live` needs `std.os.Libc` and works on Linux 5.8 or later and, with `cleanx.windows.Calls`, on Windows 10 or 11; elsewhere `run` returns `Failed`. `Source.Memory(tree)` serves a `MemoryTree` with chosen errors.
- `Source.reach` opens a folder by its absolute real path without following any link, and fails `ScanFailure.Changed` when `expect` is given and another folder, or none, is there. `Source.Memory` takes the root of its tree for `/`.
- Each worker keeps the folders above its current one open, up to a fixed number, and reopens the others from the root one name at a time without following links.
- `look_again(path, opts, progress) -> SecondLook { outcome, kept, example }` is `run` for the moment before a permanent deletion. `kept` counts what the user could not erase: a filled folder that is not writable and searchable, an entry of someone else in a sticky folder, an immutable or append-only entry, and a folder whose reading is denied. On Windows it counts the entries that neither their own rights nor those of their folder let the user delete. `example` is the path of one of them. It costs one more system call per filled folder: 142 ms against 136 ms for 201,000 entries in 20,000 folders (best of 50, warm).
- `subfolders(path) -> Subfolders { path, folders }` lists the folders in one folder, for a folder chooser. `Subfolder { name, locked }` says whether this user may read it. They are sorted by name, hidden ones last. `files_in(path) -> Vec<Entry>` measures the other entries. Both fail with a `ScanFailure`.

## `cleanx.access`

What the app calls, away from the window's thread except for `locked_folders`:

- `locked_folders(tree) -> Vec<Locked { at, path, id }>`: the folders refused for lack of permission (`EACCES`, `EPERM`), none inside another. When the scan could not identify a folder, its closest known parent stands for it. Folders already asked for (`Tree.is_restricted`) are left out, so the question is not repeated. Its length is the number to show.
- `locked_root(path) -> Locked needs { Places }`: the same for a scan that ended `Failed(.Denied)`.
- `read_locked(move locked, progress: Progress) -> Reading needs { Administrator } fails { AccessError }` shows the system's password dialog and waits for the end. `AccessError` is `NoPolkit`, `Dismissed` (the dialog was closed), `NotAuthorized` (wrong password, not an administrator, or nothing to show the dialog), `Cancelled`, `CannotStart` or `Broken` (the helper stopped early or its answer is not valid). A failure gives no partial reading.
- `Progress.new()`, `cancel()`, `is_granted()` (`false` while the password dialog is open) and `counts()` work from any thread. Use a new one for each reading. A cancel is seen within 50 ms, then `read_locked` waits at most two seconds for the helper.
- `Reading.add_to(move reading, mut tree) -> Added { read, refused }` completes the tree. Other ids stay valid; the contents of the completed folders get new ones. A folder that left the tree is skipped. `Reading.into_tree(move reading) -> Tree fails { ScanFailure }` is for `locked_root`. Both mark what was read as restricted, so that no cleanup offers it.
- `Administrator.Live` needs `std.sys.Process`, `std.sys.Fs` and `std.os.Libc`. `Administrator.Memory(FakeAdministrator { tree, refusal, piece })` runs the real helper code on a `MemoryTree`.

How it works. `pkexec` starts `cleanx-reader`, a separate program whose `main` only calls `run_helper`. The helper holds only `Source`, `Wire` and `Tasks`, so code that writes, deletes, opens a file or reads the environment does not compile there. It takes no argument. It says `CLEANXR1`, reads the request on its standard input, reads each folder with `Source.reach` and `cleanx.scan.run`, and answers on its standard output in binary (`reply.blood`). It stops when its standard input closes, which also happens when CleanX is killed. After the password, CleanX has no right to signal it: closing that input is the only way to stop it. The request is written in pieces that never block, so **Arrêter** is heard even when the helper does not read.

A helper stuck on a dead mount, such as a network disk that no longer answers, cannot be stopped by the window: a user cannot signal a process of root, and the helper sees its input close only when the system call returns. The window stops waiting after two seconds, and the helper may outlive it until the mount answers.

Which file is started. `Administrator.Live` starts exactly `cleanx-reader` in the folder of the running executable, by absolute path. It must be a regular file and not a link, executable, not writable by its group or by others, and owned by root or by the current user. Its folder and every folder above must have such an owner too, and must not be writable by group or others unless the sticky bit is set, as on `/tmp`. Otherwise the reading ends with `CannotStart`. A build made with `umask 002` is refused for this reason. `tools/build-reader.sh FILE` builds it and fails if it loads anything but the C library or has a library path of its own, because such a path would let a folder of the user choose code that runs as root. The CI runs this script.

**This check does not make an unsafe folder safe.** A build kept in the user's own folder is only as safe as that folder: any program of the user can replace `cleanx-reader`, before the check or between the check and the start, and the administrator's password would then run that other program. An installed package must have `cleanx-reader`, and every folder above it, owned by root and writable only by root.

The window treats the answer as hostile: names, kinds, order, counts and identities are checked, and nothing is added before the last byte of a complete answer. Change `CLEANXR1` whenever the format changes, because CleanX can be updated while it runs.

The executable and the libraries beside it run as root once the password is given. Whoever can write to them gets the same power, so a package should install them owned by root.

Never start `Administrator.Live` in a test: it opens a password dialog.

## `cleanx.cleanup`

- `plan(tree, ids, guard: Guard) -> Plan` is pure. `Plan.items() -> [Item]` is what may be erased, `Plan.refused() -> [RefusedItem]` the rest with a `Refusal`, both in id order, and `Plan.reclaimable() -> u64` what the accepted items would really free. Only `plan` can make a `Plan`. `obstacle(tree, id, guard) -> Option<Refusal>` gives the same answer for one entry without looking below it, so it is cheap enough for the rows in view; `plan` still checks everything.
- `Guard.read(os, root, home, trash, data) -> Guard needs { Mounts, Places } fails { GuardError }` is the only way to get a `Guard`: read a new one for each plan, away from the window's thread. `os` is the system the paths belong to: with the paths of another one, it fails `Unclear` and nothing can be erased. `root` is `Tree.path(ROOT)`: with a tree that has another root, `plan` refuses everything as `PlaceChanged`. `home` is the home folder, `trash` every trash folder CleanX uses (`home_trash(os)`) and `data` CleanX's own data folder, all absolute; links in them are resolved. A place that does not exist is fine. One that exists but cannot be identified, a path with `.` or `..`, or unreadable mounts give a `GuardError` (`Unclear { path }`, `Unreadable { path, error }`, `MountsUnreadable { error }`) and nothing can be erased. It works on Linux and Windows, and always fails elsewhere.
- The guard also holds the device and inode of the home, trash, data and system folders, and of the folders above the scan root. A protected folder is therefore recognised when the scan reached it by another path: a bind mount, a link, or the top of a Btrfs disk mounted elsewhere. `at` is then its usual path. Not recognised: a snapshot or a copy, which has its own identity, and the trash of another mount (`.Trash-*`) seen by a second path.
- `locked_items(items, mode) -> Vec<RefusedItem> needs { Rights }` finds the items that cannot leave their folder (`Refusal.Locked`). `Plan.refuse(mut plan, tree, refused)` takes items out of the plan, with their reason, and counts again what it would free. The app must call both before the user confirms, away from the window's thread, and for a permanent deletion also refuse as `HoldsLocked { count, example }` each folder whose `cleanx.scan.look_again` has `kept > 0`. An item can then end `PartlyDeleted` only because of something that changed or failed later.
- A selection nested in an accepted selection is dropped. One nested in a refused selection is judged on its own.
- Paths are compared folder name by folder name, on bytes, ignoring ASCII case on macOS and Windows. `Refusal.Protected { what, relation, at }` says that the item is (`Same`), contains (`Holds`) or is inside (`Inside`) the protected place `at`, never the item inside it:

| `what` | Refused |
|---|---|
| `Mount` | the mount point and every folder above it; its contents are allowed |
| `Home` | the home folder and every folder above it; its contents are allowed |
| `TrashFolder`, `CleanxData` | the folder, everything above and everything below. `.Trash`, `.Trash-*`, `.Trashes` and `$Recycle.Bin` at the top of a mount are recognised without being in the guard |
| `Unreadable` | an entry the scan could not read, everything above and everything below: the user has not seen what is in it |
| `AdministratorOnly` | a folder read with the administrator's permission (`Tree.is_restricted`), everything above and everything below: the user could not erase it, and erasing a folder above would stop halfway |
| `Subvolume` | a folder whose device differs from its parent's, and every folder above. A Btrfs subvolume always has its own device; inode 256 alone is also an ordinary folder on ext4 or XFS |
| `SystemFolder` | see below |

- The other refusals are `ScanRoot`, `ScanUnfinished`, `NotInTree`, `UnclearPath` (not absolute, or with `.`, `..` or a NUL byte) and, from `execute` only, `MountsUnreadable`, `MountFound` (the disk reported a mount at the last moment), `PlaceUnreadable { at, error }` and `PlaceChanged { at }` (a protected folder was moved, replaced or mounted since the plan: plan again).
- System folders are in `cleanup/system.blood`. The closest one decides:
  - **The folder and everything below**, because the system or its package manager owns the contents. Linux: `/usr`, `/etc`, `/bin`, `/sbin`, `/lib*`, `/boot`, `/efi`, `/dev`, `/proc`, `/sys`, `/run`, `/var`, `/nix`, `/gnu`, `/snap`, `/ostree`, `/sysroot`. macOS: `/System`, `/Library`, `/usr`, `/private`, `/bin`, `/sbin`, `/dev`, `/cores`, `/Network` and the links `/etc`, `/tmp`, `/var`. Windows, on every drive: `Windows`, `Program Files`, `Program Files (x86)`, `ProgramData`, `Users\Default`, the links to former places (`Users\All Users`, `Users\Default User`, `Documents and Settings`), `Recovery`, `Boot`, `EFI`, `System Volume Information`, `$Recycle.Bin`, what Windows needs to start or repair itself, and the page files.
  - **Only the folder itself**, because its contents belong to users, are temporary or are add-on software. Linux: `/home`, `/root`, `/opt`, `/srv`, `/mnt`, `/media`, `/run/media`, `/tmp`, `/var/tmp`, `/var/cache` and, where `/var` holds the user folders, `/var/home`, `/var/roothome`, `/var/mnt`, `/var/opt`, `/var/srv`. macOS: `/Users`, `/Applications`, `/Volumes`, `/opt`, `/Library/Caches`, `/private/tmp`, `/private/var/tmp`, `/private/var/folders`. Windows: `Users`, `Users\Public`, `Windows\Temp`.
- `execute(plan, mode: Mode, progress: Progress) -> Report needs { Mounts, Places, Trash, Remover, std.sys.Clock }`: before each item it identifies the protected folders again, reads the mounts again and repeats the path checks, then acts with the identity found by the scan. If the mounts cannot be read, the item is `Refused`. `Mode` is `Trash` or `Permanent`; a trash that fails never leads to a deletion.
- `Progress.new()`, `Progress.cancel()` and `Progress.done()` work from another thread through a `Shared<Progress>`. Cancelling takes effect before the next item; the others end as `NotAttempted`.
- `Report { at, mode, entries }` has one `ItemReport { item, outcome, freed }` per accepted item; items refused by `plan` are only in `Plan.refused()`. `outcome` is `Trashed { at }`, `Deleted`, `PartlyDeleted { removed, failed, failures }`, `Changed`, `Refused { why }`, `Failed { why }` or `NotAttempted`. `Failure` is `Unsupported`, `Displaced { at }` (show `at`: the entry is there now), `NothingRemoved { failed, failures }` or `Os { errno }`.
- `Report.freed()` counts the bytes the remover really freed, even for an item that failed halfway. `Report.trashed()` adds the sizes the scan showed for trashed items: they still use the disk.
- `Report.gone() -> Vec<Gone { id, how }>` lists what to pass to `Tree.remove`. `Report.to_rescan() -> Vec<NodeId>` lists the folders whose contents no longer match the tree: a partly deleted folder, and the parent of a changed or displaced entry. None is inside another.
- The identity of an item is its own, not that of its contents: `Remover` also erases what was added to a folder after the scan, and the trash takes it along. Before the user confirms a permanent deletion, the app must scan the selected folders again and show the new result.
- Tests of a cleanup on the real disk are in `cleanup/live`, a separate package because the live layers need `ffi`, which `cleanup` must not have.

## `cleanx.history`

- `Store.open(path: str) -> Store`, `record_scan(ScanRecord)`, `record_cleanup(CleanupRecord)`, `recent(n) -> Vec<Event>` (newest first), `clear`, `settings`, `save_settings`. All need `{ std.sys.Fs, std.sys.Clock }` and fail `StoreError`. The folder holding the file must belong to CleanX alone: `open` closes it to other users (mode 0700). On Windows it keeps the rights of the folder above, which in `AppData\Local` are the user's alone.
- It keeps the last 200 events and never the tree. `clear` also rewrites the file, so that erased paths do not stay in free pages.
- `Store` holds only the path: each call opens the file, does one transaction and closes it. Nothing stays locked between calls. A call waits up to 5 seconds for another window, then fails `Locked`. A write waits for the disk (half a second was measured on a busy one), so never call the store from the window's thread.
- Sizes and counts are stored as signed numbers and come back as they were recorded. CleanX 2.0.0 could record on Windows a size above `std.i64.MAX`, which no disk can hold and which is negative in the file: `past_size`, in `cleanx.app`, says `taille inconnue` instead. Show a size of the history only through it.
- The caller gives the times, read from `std.sys.Clock.wall()`.
- `StoreError` is `Damaged`, `Newer { version }`, `Locked`, `Full` or `Inaccessible`. A damaged file or one from a newer version is never written to.
- To change the schema, append a step to `MIGRATIONS` in `history/schema.blood`; never edit an existing step. The number of steps is the file's `user_version`.

## `cleanx.look`

There is one theme, dark. `Look.new()` holds its colours: build it once per frame and pass it to each component. Set `WindowSpec.theme` to `.Dark`.

- Components are functions `(mut v, key, data, .., look, message)`. `data` is a struct with `variant`, `size`, `state` and `sign` fields where they make sense, all with defaults: `button(mut v, "go", "Analyser", Button { variant: .Primary }, look, msg)`. They keep no state: selection, hover on the map and the text of a field come in as arguments and go out as messages. Those that paint text themselves take their `width` in points.
- Files: `tokens` (colours, spacing, radii, type, sizes, springs), `signs`, `controls`, `display`, `charts`, `storage`. A component contains no colour, radius or duration of its own: add a token instead.

| Family | Components |
|---|---|
| `controls` | `button` (`Primary`, `Secondary`, `Ghost`, `Danger`; `Ready`, `Busy`, `Disabled`), `icon_button`, `checkbox`, `field` (`Text`, `Search`; `Ready`, `Invalid(why)`, `Disabled`), `segmented` (`works` puts a small vessel beside one choice), `tree_head`, `tree_row`, `pick_row` (an item to keep or let go: `Ticked`, `Free`, `Locked`), `folder_row` (a line of the folder chooser), `place_line` (a disk or an earlier scan with its action), `entry` (a line with a detail and a figure), `breadcrumb`, `chip` (an active filter that a click removes) |
| `display` | `words`, `fitted_words`, `paragraph` (`Words { variant, quiet }`), `scroll_mark`, `section` (a title above its content, with no surface), `setting` (a name and its effect, with the control on the right), `hairline`, `action_bar`, `banner` (`Info`, `Warning`, `Error`, `Success`), `meter` (`Accent`, `Warning`), `spinner`, `vessel`, `empty_state`, `dialog` |
| `charts` | `treemap`, `legend` |
| `storage` | `scan_progress`, `work_progress`, `confirm_dialog` |
| `signs`, `tokens` | `sign`, `app_icon`, `rolling` (a number whose digits roll) |

- There is one level of surface. Content sits on the page, and space, alignment and type size give it its structure. Only what floats or asks for a decision has a surface: `dialog` and `action_bar`. A control is filled or bare, never outlined, and `segmented` is text with a line under the choice, as wide as its words.
- `Look.fill(series)` and `Look.ink(series)` give a category colour and the text colour to write on it. `Series` is `First` to `Fifth`, then `Rest`, in a fixed order: give a category the same series everywhere. Tests check text contrast (4.5), fills against the page (3) and the distance between any two series, also as seen with red-green colour blindness.
- Crimson is the accent, so it does not mean danger by itself. Permanent deletion is the only use of `Danger`: a filled button with a light cap and a crossed bin. Moving to the trash is the `Primary` button of its screen. A screen has one crimson button.
- `confirm_dialog(.., Confirmation, look, send)` sends `Answer`. Draw it last, in a `stack` that fills the window, and focus `confirm_cancel_id` when it opens. The button stays disabled until `acknowledged`: store `Answer.Acknowledge(yes)` and start from `false` each time. It lists three items and unfolds the others on `Answer.Unfold`: `count` is the real number when `items` is already shortened. `caution` is one line for something the user must know first, empty when there is nothing.
- `vessel` and `work_progress` take a `Flow`: `Running` drips and moves, `Draining` moves while the level falls, `Stopping` calms, lowers and dims, `Still` does not move.
- `pick_row` with `gone` folds before it disappears: keep drawing it until the work ends.
- `folder_row` sends `FolderEvent`: `Open` (click), the arrows, `Leave` (Tab) and `Scroll`. It is `FOLDER_ROW_H` high, for `v.list`.
- `scroll_mark(.., offset, content, height, look, send)` is the scroll indicator of a `v.list`. It fills the `SCROLL_MARK_W` points to the right of the rows, their gap included: put it against them, without another gap. It sends `ScrollEvent`: `Wheel`, `DragStart` (`seek` is the offset to go to when the press is beside the thumb), `DragMove` (`delta` is the way made since the start, in points of the content, and `end` is the release), `DragCancel` and `Reach`. `ui` gives the keyboard to everything that can be dragged, so give it back to a row on `DragStart`, and on `Reach`, when Tab stopped there. A row sends its own wheel turns, because `ui` gives each turn to one control.
- `scan_progress` is the header of a scan and of a reading with permission: a large vessel, a figure, a sentence and **Arrêter**. `scan_level` in `cleanx.app` fills the vessel up to the used space of the volume, or up to the first folders that are done. The caller gives its words and its `level`. It is always `SCAN_PROGRESS_H` high.
- `treemap(.., items, states, marks, zoom, size, look, send)` sends `MapEvent`: `Hover`, `Pick` (arrows) and `Open` (click, Enter). It draws the first `MAX_TILES` (300) items: pass the largest ones, and put the remainder in one item. `states` says which tiles are ticked or dimmed. `MapItem.key` follows an item from one draw to the next, so that its tile moves to its new place. `Zoom.depth` counts the folders above: when it grows the map comes out of `Zoom.from`, the tile that was opened, and when it shrinks the map goes back out of the selected tile. A click already counts for the new place. The item under the pointer is named beside its tile. The map is one Tab stop: arrows move to the neighbour, Page Up and Page Down follow the size order, Home goes to the largest.
- `legend(.., entries, width, look, pick)` is the legend and the filter in one: a colour, a kind and its size, on as many lines as the width asks for. `legend_height` gives the room to keep.
- `tree_row(.., index, row, width, look, send)` is one row, `ROW_H` high, for `v.list`. It sends `RowEvent`: `Select` (click; a double click counts once), `Open` (Enter, Right), `Parent` (Left), `Point` and `Unpoint` (the pointer comes over the row, or leaves it: pass it back in `lit`), `Check` (box, Space), the moves of the usual keys, `Leave` (Tab) and `Scroll`. After a move the window scrolls to the new row and focuses `row_id(list, index)`. `RowMark` fills the first slot: a `Box`, a lock (`Locked`), three dots (`Reading`) or nothing (`Plain`). A `size` of `.None` is shown as "?", or as nothing while the folder is being read. `bar` compares a row with the longest one, in the colour of its kind, and is absent below 500 points. `key` follows an item, so that a sorted row glides to its new rank. `tree_head` takes the same width and puts its headings over the names and the sizes.
- The id of a control for `Cmds.focus` is `control_id(parent, key)`, or `field_id(parent, key)` for a field.
- Pass file names through `display_name(bytes)`: it replaces control characters and characters that reverse the text direction.

Motion uses the springs of the `motion` package with the tokens in `tokens/motion.blood`. A component starts at its value and moves when the value changes, so a bar that must fill has to be drawn at zero first. Only `spinner`, a busy button and a `Running` or `Draining` vessel move without end; at rest the window asks for no frame. All of them follow `WindowSpec.motion`: `.Reduced` jumps to the end and stops the liquid. `ui` never applies the system setting by itself, so the app must read it and pass it.

Blood refuses a closure that keeps a local value in a dialog, and a layout closure nested in the body closure of another package's function. Put the body of a section or dialog in a named function.

`cleanx.look.gallery` shows every variant, size and state with invented data. Its argument is a page: `bases`, `boutons`, `saisie`, `affichage`, `lignes`, `graphiques`, `stockage`, `suppression`. The first button plays the animations. Headless rendering presses Tab then Space, so it starts them, and a render with a few more `--frames` shows a later moment.

## `cleanx.app`

**State.** `State` (`model.blood`) is the only owner of what the window shows. The `Tree` of the last finished scan is in `State.analysis` and is never cloned. `Analysis.place` says what is shown: one folder, its contents or its largest files (`Listing`), the sort and the search. The list, the map and the path all follow it. The screen has the same `Shape` (`layout.blood`) during a scan and after it, so the rows do not move when it ends. `Analysis` keeps the rows and the chart values ready, and recomputes them in its own methods when the place or the tree changes. `barrier(id)` says why a row cannot be ticked (`Protected`, `Locked`, `Measured` for a folder read with permission, `HoldsLocked`, `OtherDisk`); `mark` checks it too. Drawing code only reads. `Job` is `Idle`, `Scanning`, `Surveying` or `Cleaning`, so two jobs cannot exist together. `Cleanup` says what the Nettoyage screen shows.

**Which system.** `main` reads it once and passes it as a value: `State.os` for what is shown, `OwnFolders.os` for what is protected. `update`, `hear` and the drawing code never ask for it, so the screens of Windows are tested on Linux. On Windows, options, typed paths and the environment may use `\` or `/`, every path is shown with `\`, a disk is named by its letter (**Disque C:**), and the folder chooser has no **Ordinateur**, because nothing is above `C:/`. `State.opens_trash` is true on Linux and Windows. `State.access.impossible` is true everywhere but on Linux: reading as an administrator is never offered there.

**Messages.**

1. A widget sends a `Msg`. `update` changes the state and may add an `Order`; it does no I/O.
2. `Desk.give` puts the order in the queue of its lane. `carry_out` (`serve.blood`) does the work and returns a `News`.
3. The window wakes up, and `hear` applies the news to the state.

Each job has a ticket. News with another ticket than the current job's is dropped, which is how late and cancelled results are ignored. Folder, guard and study requests have a number for the same reason.

**Threads.** `run` (`window.blood`) starts the helpers listed in `HELPERS`: three for `Work` (scan, second look, cleanup, guard), one each for `Study`, `Volumes`, `Folders` and `Journal`. Cancelling a scan frees the window at once and records the scan as cancelled; the helper may stay stuck on a dead disk while the other two serve the next jobs. When all three are stuck, `Desk.is_stalled` is true and the window says so. If a fork runs inline, `Desk.tend` returns at once and the window serves that lane itself, and says that it may freeze. Counts and cancelling go through `Shared<Dials>`, one for each job. `Controls` belongs to the window's thread.

**Title bar.** `frame.blood` asks the host whether the system draws the window's frame. GNOME on Wayland never does: `Frame.own` is then true, the header moves the window, a double click maximises it, and the three buttons appear. The host itself resizes from the edges. Everywhere else CleanX keeps the system's title bar.

**During a scan.** `State.growing` is a second `Analysis`, made from `Progress.peek()` on the `Study` lane, so the window's thread only swaps it in. The window asks for a look on `Tick`: the first after `FIRST_LOOK_MS`, so a short scan shows only its result, then one at a time, at most twice a second and never more than about a ninth of the time. `explore` sends navigation to the growing view when there is one; ticking, cleaning and studies use only `State.analysis`, and `plan` refuses a growing tree anyway. `Analysis.follow` carries over the place, the selection, the text, the scroll, the drag of the indicator and the pointer. While the pointer is over the list, known rows keep their order and new ones come after them; the order is right again once it leaves. A search and the largest files walk the whole folder, so when the place is one of those, a look taken for another place is asked again and a final result goes through `Order.Arrange` first. Cancelling drops the growing view and brings back the previous result, or Accueil. Old views go to `Order.Discard`, because freeing a large tree takes time.

**Search and largest files.** Both walk everything below the folder, so they run on the window's thread in steps of `HUNTED_AT_ONCE` entries, 2 to 5 ms each at a million entries. `start_rows` makes a `Hunt` (`rows.blood`) and takes the first step at once, which is enough for most folders; `Tick`, every 8 ms while `State.is_hunting`, takes the others. The previous rows stay until the hunt ends. A new request or an opened folder replaces the hunt, so no late result can exist. When a helper gives the tree back changed, its rows are already those of the new tree, and a search typed meanwhile starts then. A sort only reorders the rows. Helpers use `Tree.largest`, the same walk in one go.

**Study.** The scan's helper builds the `Analysis`. Work on it that takes more than a few milliseconds on a large tree goes to the `Study` lane: preparing the plan, taking erased items out, changing the size mode. `lend` moves the analysis there and `News.Studied` brings it back, so nothing else can use it meanwhile. `Study` never touches a disk.

**Closing.** Idle: quits. During a scan: cancels it, records it, then quits. During a cleanup: waits for the current item to end, so a disk that stops answering in the middle of an item holds the window; a cleanup still in the queue behind stuck jobs is cancelled and not waited for. The last history writes get six seconds, more than the 5 seconds a call may wait for another CleanX window. No blocked read holds the program.

**Erasing.** `read_guard` (`own_folders.blood`) is the only place that makes a `Guard`, again each time the selection is prepared. Without a guard, nothing can be erased and the screen says why. A permanent deletion first looks at the selected items again (`Order.Survey`) and compares `Contents`: size, counts and a seal of identities that does not depend on the order. Only `Cleanup.Asking`, which holds both the reviewed plan and the ticked confirmation, can start it; changing the selection leaves that state. Unticking a line of Nettoyage is the same message as ticking a row of Analyse (`Msg.Mark`): the plan is made again, and `State.spared` only keeps the line in sight. A tick that arrives while the analysis is lent waits in `State.late`, and nothing can be erased until it is applied. What is added after the dialog opens is not seen.

**Disks.** `disks_of` (`places.blood`) decides what Accueil lists, from facts and not from names: one line for each `group` of volumes, none for the group of the personal folder, for virtual ones, or for a fixed volume below 4 Go mounted inside a larger one, such as a boot partition. The list is read again each time Accueil opens or the window gets the focus back.

**Folder chooser.** `Browser` holds the typed text and two `Level`s, the current folder and the one above. A typed path is read after a pause of 200 ms, and only `Typed.Settled` can be scanned from the button. Each `Level` has its own list, so a folder of any size builds only the rows in sight. `Browser.cursor` is the row on the right that has the keyboard, or `.None` when the current folder, on the left, has it.

**Lists.** `lists.blood` builds and scrolls the list of Analyse and the two of the chooser. `scroll_origin` is where the list was when a drag of the indicator started: neither a wheel turn nor a new look ends the drag.

**Opening the trash.** `Order.OpenTrash` runs `gio open trash:///` on Linux and `explorer.exe shell:RecycleBinFolder` on Windows, always the same words, and only where the usual trash is in use: not with `--data`, not on macOS. Explorer ends with an error code even when it opened the folder, so on Windows only a program that does not start counts as a failure.

**Rescan.** Always the whole folder. A subtree cannot be replaced exactly: a hard link is counted at the first place met, which may be outside the subtree.

**Keyboard.** The list is one Tab stop: the focus is on `row_id(rows_id(), cursor)`, moves scroll first and focus after. The scroll indicator is never a stop: `Reach` brings the selected row into sight and focuses it, and `DragStart` focuses it without moving the list. The chooser does the same with `Browser.cursor` or the current folder. When the row is out of sight nothing has the focus, and an arrow brings it back. Escape closes a dialog, and a dialog opens with the focus on its cancel button.

**Reduced motion.** `Order.ReadMotion` calls `desktop_motion()` (`motion.blood`) on a helper. On Linux it asks `gsettings` for `enable-animations`, with one second to answer. On Windows it asks `ui` for the animation setting. No answer means normal motion.

**Refusals before a deletion.** `ReadGuard` also checks, on the `Work` lane, that each ticked item may leave its folder; the plan then refuses the others. Before a permanent deletion, `survey_again` looks inside each folder with `cleanx.scan.look_again`. What it refuses goes to `State.barred`, the plan is made again without it, and the look starts over on the rest before the question is asked. `barred` holds only for this attempt: cancelling, stopping, unticking or leaving the screen empties it and plans again, because the trash moves a folder in one step and its contents never stop it. When nothing is left to erase, the list comes back whole with the notice `OnlyTrash`. `whole_tests.blood` proves this on real folders.

**The question and its figures.** `Question.found` keeps the contents of each item as the question showed them. **Supprimer pour toujours** starts the same look again (`Walk.confirmed`) and compares with them, not with the scan. No difference: the deletion starts at once. A difference: the question comes back with the new figures, the box unticked. If the analysis is away on the `Study` lane when the answer arrives, the look runs once more. What arrives after this last look, while CleanX erases, goes with its folder.

**Administrator reading.** `unlock.blood` has the logic, `draw_access.blood` the line, the dialog and the page of a locked folder. `State.access` holds the locked folders, the open question and how the last reading ended. A scan that ends `Denied` asks the same question instead of showing an error; no scan asks while it runs. `Job.Unlocking` is the reading: a new scan, **Arrêter** or closing stops it, and a reply with another ticket is dropped. The answer joins the tree on the `Study` lane; if the tree is away, it waits in `Access.waiting`. `wind_up` waits for the helper to end, as it does for the journal. Folders read this way are `Barrier.Measured`: a size, a lock and no box.

**History and settings.** `Journal` (`journal.blood`) wraps `cleanx.history`. Its failures become notices and never stop a scan or a cleanup. A scan that failed is not recorded. Settings can change only after the stored ones were read, so a failed read never overwrites them.

**Options.** `cleanx [--data <folder>] [<folder to scan>]`. `--data` also moves the trash to `<folder>/Trash`. Without a screen, `--data` is required, so that a trial run never writes to the user's history or trash.

**Tests.** `rig_tests.blood` has the `Rig`: `send` a message, `settle` the orders with Memory layers. Screen tests draw the real `draw` in a `ui.Scene`; the ids they use are in `ids.blood`.

**Captures.** `cleanx.app.tour` takes a stop and a size, such as `analyse-filtre 1600x1000`, and draws the real screens on an invented disk in memory. `STOPS` lists the stops.

## Rules

- A package that depends on `cleanx.platform`, `cleanx.windows` or `ui` declares `allow_ffi: true` for it. Without it, Blood takes the right to call C away from that package everywhere in the workspace.
- Before pushing, run `tools/check.sh` without arguments: a new dependent can break a package that did not change.
- No comments in the code: names and types carry the meaning.
- States that cannot exist must not compile: prefer an enum to flags.
- Paths and names are bytes. Convert to text only to show them.
- Tests that delete anything work only inside `std.r#test.TempDir`.
- Tests are native. `--engine vm` refuses every system effect, so it only suits `core` and task-order tests. `blood test` picks it by itself for a test that takes `(seed: u64)` and has no system effect: such a test must call `attempt`, not `run`, in `cleanx.scan`.
- Never compare `st_dev` with the device in `/proc/self/mountinfo`: they differ on Btrfs. Use the mount id from `statx`.
- To run the window without a screen or a GPU: `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.x86_64.json <binary> --data <new folder> --headless-render out.png --frames 20`.
