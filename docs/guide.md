# Using CleanX

The interface is in French; this guide gives the French labels.

## Scan

**Accueil** shows the free space of the disk that holds your personal folder. Press **Analyser mon dossier personnel**, or **Analyser** beside another disk, or **Relancer** beside an earlier scan. Scanning only reads: nothing is changed. **Arrêter** stops at once.

**Choisir un dossier…** opens a list of folders. Click a folder to go into it: its neighbours are on the left, what it contains is on the right. The shortcuts at the top lead to your personal folder, the computer and the other disks; on Windows, each disk has its letter. You can also type a path. A lock marks a folder you may not read.

Each disk appears once. Small partitions that only start the system, and second views of the same disk, are not listed; the chooser reaches them through **Ordinateur**, or on Windows when you type their path. Sizes are in Go, Mo and Ko, counted in thousands as on the box of a disk.

A scan stays on the disk it started from. Other disks mounted inside the folder are skipped, so nothing is counted twice.

**Dossiers verrouillés n’ont pas été lus** means some folders could not be read, usually because they belong to another user. **Voir la liste** names them. Their contents are missing from the sizes, and CleanX refuses to clean them.

## Explore

**Analyse** shows one folder at a time: its contents on the left, the same contents as a map on the right.

- Click a folder in the list or in the map to open it; the path above leads back. Click a file to select it in both.
- **Contenu** lists what is in the folder, **Plus gros fichiers** the largest files in it and below. Click **Nom** or **Taille** to sort, again to reverse.
- The colours under the map are kinds of files, with their sizes. Click one to list its largest files; the map dims the rest. Click it again, or its cross above the list, to see every type.
- In a long list, drag the bar on its right, or click above or below it to go straight there.
- The search field looks at the names in this folder and below.
- What cannot be cleaned has a lock instead of a box, and says why: **Protégé**, **Verrouillé**, **Accès partiel** (a locked folder is inside) or **Autre disque**.
- Some folders belong to the system or to someone else. On Linux, **Autoriser…** asks your system for an administrator’s password, then CleanX reads their names and sizes, and nothing more. It never sees the password, and these folders cannot be cleaned.
- **Se recrée tout seul** marks caches and `node_modules`: programs make them again when they need them. Nothing is ticked in advance.

You can explore while the scan is still running. Sizes then count what was found so far, and three dots mark the folders that are not finished. The boxes appear at the end. On another screen, a small vessel beside **Analyse** shows how far the scan is. If you cancel, this partial view is not kept.

By default sizes are **the space really used on the disk**. In **Réglages** you can show the size of the contents instead. The two differ for sparse files, such as virtual disks, and for very small files.

A file with several names (hard links) is counted once.

## Clean

Tick files or folders, then press **Vérifier et nettoyer**. **Nettoyage** lists what will go, with the total. Untick what you want to keep. A lock marks what will stay in place, and the line says why.

**Mettre à la corbeille** moves the items to your desktop's trash, or to the Recycle Bin on Windows, where you can restore them. The Recycle Bin takes only what is on a fixed NTFS disk: an item on a USB stick, on a FAT or exFAT disk or on a network disk stays in place, and so does an item with files that are only in OneDrive. The space is freed only when you empty the trash; **Ouvrir la corbeille** opens it afterwards.

**Supprimer définitivement…** erases for good. CleanX first reads the selected folders again, tells you if something changed since the scan, and asks you to tick a box. When you confirm, it reads them once more: if something changed meanwhile, nothing is erased and it asks again with the new figures. A folder that holds something you may not erase stays whole; you can still move it to the trash, on Windows only if you may read all of it.

If a disk has no usable trash, CleanX says so and leaves the item in place. It never replaces the trash with a deletion.

### What CleanX refuses

- system folders such as `/usr`, `/etc` or `/var` (the contents of `/tmp`, `/var/tmp` and `/var/cache` are allowed), and `Windows`, `Program Files` or `ProgramData` on Windows
- your home folder itself, and any folder that contains it
- mounted disks, Btrfs subvolumes, and folders that contain one
- the trash, and CleanX's own data
- on Windows, the hidden links it keeps for older programs, such as `Application Data`, when you tick the link itself. Erasing a folder for good also removes the links of this kind inside it, but never what they point to
- the scanned folder itself, and anything the scan could not read

It recognises these places even through a link or a second mount. It does not recognise a copy or a Btrfs snapshot of them. Inside your home folder, everything you tick can be erased, `Documents` and hidden folders included: read the list.

### The report

The report gives the total, then only what stayed in place and why. **éléments traités** unfolds the rest. An item that changed since the scan is left alone. A folder that could only be partly deleted says so, and **Actualiser l'analyse** starts a new scan, because the sizes shown are no longer right.

## Keyboard

`Tab` moves between controls. In the list: up and down move, `Enter` or right opens a folder, left goes back up, `Space` ticks. In the folder chooser: up and down change folder, right goes into the list of what it contains, left goes back up. `Escape` closes a dialog without doing anything.

## Your data

CleanX keeps your settings and the last 200 scans and cleanups in `$XDG_DATA_HOME/cleanx`, usually `~/.local/share/cleanx`, readable only by you. On Windows the folder is `%LOCALAPPDATA%\cleanx`. **Effacer…** beside **Historique** in **Réglages** removes the history.

`cleanx --data FOLDER` uses another folder for that data, and for the trash.

Animations follow your desktop's reduced-motion setting when CleanX starts.

## Problems

| What you see | What to do |
|---|---|
| A disk is missing or slow to appear | A network disk may not be answering. The rest of CleanX keeps working; come back to **Accueil** later, the list is read again each time. |
| "ce disque n'a pas de corbeille utilisable" | The disk does not allow a trash. Delete the item with your file manager, or choose permanent deletion. |
| "la Corbeille ne peut pas le recevoir" | On Windows, the item is on a USB stick, on a FAT or exFAT disk or on a network disk, or it has files that are only in OneDrive. For those, choose **Toujours conserver sur cet appareil** in Explorer first. Permanent deletion works, but it also removes the files from OneDrive. |
| "une autre fenêtre l'utilise" | Another CleanX window is writing the history. Try again. |
| "le fichier est endommagé" | The history file is damaged. CleanX still scans and cleans, and does not touch the file. Move it away to start a new one. |
