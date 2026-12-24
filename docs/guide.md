# Using CleanX

The interface is in French; this guide gives the French labels.

## Scan

On **Accueil**, press **Analyser** on a disk, or type a folder, or choose one with **Parcourir…**. Scanning only reads: nothing is changed. **Annuler** stops at once.

A scan stays on the disk it started from. Other disks mounted inside the folder are skipped, so nothing is counted twice.

**Résultat incomplet** means some folders could not be read, usually because they belong to another user. **Voir la liste** names them. Their contents are missing from the sizes, and CleanX refuses to clean them.

## Explore

**Analyse** shows the folders on the left and, on the right, the map, the largest files, the types and the sizes of the folder you are in.

- Click a tile, a file or a row to see it everywhere. Open a folder in the map to go inside; the path above the map leads back.
- Click a type or a size to filter the folders. Active filters appear above the tree, each with a cross to remove it.
- The search field looks at file and folder names.

By default sizes are **the space really used on the disk**. In **Réglages** you can show the size of the contents instead. The two differ for sparse files, such as virtual disks, and for very small files.

A file with several names (hard links) is counted once.

## Clean

Tick files or folders, then press **Nettoyer…**. The Nettoyage screen lists what will go, what will stay in place and why, and the space you can recover.

**Corbeille** moves the items to your desktop's trash, where you can restore them. The space is freed only when you empty the trash.

**Suppression définitive** erases for good. CleanX first reads the selected folders again, tells you if something changed since the scan, and asks you to tick a box. Files added after that confirmation opens are erased with their folder.

If a disk has no usable trash, CleanX says so and leaves the item in place. It never replaces the trash with a deletion.

### What CleanX refuses

- system folders such as `/usr`, `/etc` or `/var` (the contents of `/tmp`, `/var/tmp` and `/var/cache` are allowed)
- your home folder itself, and any folder that contains it
- mounted disks, Btrfs subvolumes, and folders that contain one
- the trash, and CleanX's own data
- the scanned folder itself, and anything the scan could not read

It recognises these places even through a link or a second mount. It does not recognise a copy or a Btrfs snapshot of them. Inside your home folder, everything you tick can be erased, `Documents` and hidden folders included: read the list.

### The report

Each item gets its own result. An item that changed since the scan is left alone. A folder that could only be partly deleted says so, and CleanX offers a new scan, because the sizes shown are no longer right.

## Keyboard

`Tab` moves between controls. In the folder tree: arrows move, open and close, `Space` ticks, `Enter` opens. `Escape` closes a dialog without doing anything.

## Your data

CleanX keeps your settings and the last 200 scans and cleanups in `$XDG_DATA_HOME/cleanx`, usually `~/.local/share/cleanx`, readable only by you. **Effacer l'historique…** in **Réglages** removes the history.

`cleanx --data FOLDER` uses another folder for that data, and for the trash.

Animations follow your desktop's reduced-motion setting when CleanX starts.

## Problems

| What you see | What to do |
|---|---|
| A disk is missing or slow to appear | A network disk may not be answering. The rest of CleanX keeps working; press **Actualiser** later. |
| "ce disque n'a pas de corbeille utilisable" | The disk does not allow a trash. Delete the item with your file manager, or choose permanent deletion. |
| "une autre fenêtre l'utilise" | Another CleanX window is writing the history. Try again. |
| "le fichier est endommagé" | The history file is damaged. CleanX still scans and cleans, and does not touch the file. Move it away to start a new one. |
