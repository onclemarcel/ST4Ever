# ST4Ever — Document 2 — SR : Software Requirements

**Project:** ST4Ever — The Revival Engine for the Timeless ATARI ST
**Document:** 2 - SR.md — living document, updated at each validated Use Case (Phase 2)
**Language:** English
**Companion documents:**
- `CLAUDE.md` — architecture decisions, coding conventions, UC list
- `3 - TC.md` — Test Cases
- `6 - UC.md` — Behavioral contracts per UC, inter-UC dependency table

> **Traceability chain:** `UFR-[AREA]-NNN → REQ-[MOD]-NNN → Impl. (function) → TC-[MOD]-NNN (in 3-TC.md)`
>
> **§4 (Detailed Component Architecture) has been removed.** Function-level design is in `.h` docstrings (R17).
> From UC22 onward, §2 REQ tables include an `Impl.` column with the implementing function(s).
> For UC1–UC21, the function↔REQ mapping is in the archived `SRTD.md §4`.

## 1. System / User Functional Requirements

Requirements at this level describe ST4Ever behaviour **from the user's
perspective only**.  They are implementation-agnostic: no module names,
no API signatures, no internal data structures.  Each UFR will be verified
through one or more test cases in Section 5.

### 1.1 Console Interface — `CON`

| ID          | Requirement                                                                                       |  UC   |
|-------------|-------------------------------------------------------------------------------------------------|------|
| UFR-CON-001 | The application shall present an interactive console with a prompt (`ST4>`).                |      UC1  |
| UFR-CON-002 | The console shall accept a text command line terminated by Enter and dispatch it immediately.  |    UC1  |
| UFR-CON-003 | The console shall remain active until the user issues the `quit` command .  | UC1  |
| UFR-CON-004 | An unrecognised command shall display an informative error and keep the console active.           |UC1  |
| UFR-CON-005 | Every command shall be invokable by its full name, or its single-letter alias. See `1 - OC.md` §1.1 for the list of console commands, their alias and CTRL command, when applicable   | UC1  |
| UFR-CON-006 | Arguments to unimplemented commands shall produce a "not yet implemented" message.                | UC1  |
| UFR-CON-007 | Command history shall be navigable with the up/down arrow keys; the most recent entry browsed then restored on DOWN past newest. | UC4.3 |
| UFR-CON-008 | Home/End keys shall move the cursor to the start/end of the input line.                            | UC4.2 |
| UFR-CON-009 | Tab shall complete the command name on the first word, file/directory names on further words; a single match inserts immediately, multiple matches cycle as ghost text. | UC4.3 |
| UFR-CON-010 | The `help` command (`h` \| `help`) shall display the list of all available commands with a one-line summary for each.         | UC1  |
| UFR-CON-011 | `help` shall ignore any arguments and warn the user if any are provided.                         | UC1  |
| UFR-CON-020 | The `quit` command (`q` \| `quit` \| CTRL+Q \| CTRL+C) shall close all open views and exit the application cleanly.                                   | UC1  |
| UFR-CON-021 | `quit` shall ignore any arguments and warn the user if any are provided.                          | UC1  |
| UFR-CON-030 | `trace on` shall open the trace console if not already visible.                                     | UC2  |
| UFR-CON-031 | `trace off` shall filter LOG_TRACE output without closing the trace view; LOG_INFO/ERROR/TODO remain visible. Use `trace` (no arg) to close. (ADAPTED P19) |  UC2 |
| UFR-CON-032 | `trace` command (`t` \| `trace` \| CTRL+T) with no argument shall toggle the trace console visibility.                               |  UC2  |
| UFR-CON-033 | The `-t` application flag shall open the trace console immediately at startup.                   | UC1  |
| UFR-CON-040 | The `dir [path]` command (`d` \| `dir` \| `CTRL+D`) shall open a file-tree view of the given (or current) directory.                        | UC3.3|
| UFR-CON-041 | The application shall support cursor movement (←/→) within the current input line.                 | UC4.2 |
| UFR-CON-042 | The application shall support character insertion at cursor position.                               | UC4.2 |
| UFR-CON-043 | The application shall support character deletion (Backspace before cursor, Delete at cursor).       | UC4.2 |
| UFR-CON-044 | ESC shall clear the current input line without executing it.                                      | UC4.2 |
| UFR-CON-045 | CTRL+C shall cancel the current input; if the buffer is empty it shall request `quit`.             | UC4.2 |
| UFR-CON-046 | CTRL shortcuts shall immediately execute the mapped command:<br>CTRL+Q = `quit`, CTRL+T = `trace`, CTRL+D = `dir`, CTRL+W = `where`, CTRL+L = `load`, CTRL+E = `edit`. | UC4.2 |
| UFR-CON-047 | `colors [on\|off]` shall toggle or force ANSI colour codes in console output; useful for terminals without VT100 or file redirection. |  UC4.3 |
| UFR-CON-048 | `--script <file>` shall execute commands from the given file line-by-line without interactive input; a missing file shall return an error and exit. |  UC4.3 |
| UFR-CON-049 | The prompt shall display `[T]` when the trace view is open and `[basename]` when a file is currently selected, so the user sees active state at a glance. |  UC4.3 |
| UFR-CON-050 | The `load` command (`l` \| `load` \| `CTRL+L`)  shall load the `dir` selected file or binary into emulated ST memory.                               |  UC7  |
| UFR-CON-060 | The `edit` command (`e` \| `edit` \| `CTRL+E`) shall open the appropriate editor view for the `dir` selected file type.                           | UC8  |
| UFR-CON-070 | The `mount [path]` command (`m` \| `mount` \| `CTRL+M`) shall emulate an Atari ST floppy drive A:\ from the given directory.             |  UC18.1 |
| UFR-CON-075  | The `image [--st\|--msa] [--bootable] [path]` command (`i` \| `image`) shall create a disk image from the currently mounted content or, when no mount view is open, from a specified directory. | UC20     |
| UFR-CON-080 | The `where` command (`w` \| `where` \| `CTRL+W`) shall display the current working directory and the currently selected file/directory.   | UC5  |
| UFR-CON-081 | The `info` command ( `n` \| `info`) shall display a status dashboard: cwd, selected file, trace state, colors state, history count, mounted disk, loaded binary. | UC5 |
| UFR-CON-082 | The `history [N]` command (`y` \| `history`) shall display the last N command history entries numbered in order (default N=10). | UC5  |
| UFR-CON-083 | The OS window/terminal title bar shall be updated automatically after each command to reflect the current cwd, selection, and trace state. | UC5 |
| UFR-CON-084 | On Tab with multiple completion candidates, the longest common prefix shall be inserted into the input buffer before cycling ghost text candidates.| UC5 |
| UFR-CON-085 | ANSI colour output shall be auto-enabled or auto-disabled based on `isatty(stdout)` at startup; `colors on/off` shall remain available to override. | UC5 |
| UFR-CON-090 | The `execute <file>` command (`x` \| `execute` \| `CTRL+X`) shall open the full execution engine with all linked views.                     | ✓ UC25A | UC25A |
| UFR-CON-092 | `st2msa [--dir p] [--all] [-r]` shall convert `.st` disk image(s) to `.msa` format; `--all` processes all `.st` files in a directory; `-r` recurses into subdirectories. | UC20A |
| UFR-CON-093 | `msa2st [--dir p] [--all] [-r]` shall convert `.msa` disk image(s) to `.st` format; `--all` processes all `.msa` files in a directory; `-r` recurses into subdirectories. | UC20A |
| UFR-CON-094 | `dir --select <path>` shall set the selected file/directory headlessly (without opening the GUI dir view); the path is validated via `file_stat()`; invalid paths shall print an error and leave the selection unchanged. | UC24E |
| UFR-CON-095 | The `script <file>` command (`r` \| `script`) shall execute commands from a text file interactively, identical to `--script` batch mode; lines starting with `#` and blank lines are skipped. | UC24E |
| UFR-CON-096 | `CTRL+O` (0x0F) shall dispatch the `mount` command instantly from the line editor, replacing the removed `CTRL+U` (umount). | UC24E |
| UFR-CON-097 | `edit -h <file>` / `edit --hex <file>` shall force the hex editor regardless of file extension; without the flag, extension-based routing remains unchanged. | UC24E |
| UFR-CON-098 | `image --dir [folder]` shall extract the currently mounted image (or a selected/specified `.st`/`.msa` file) to a local directory; if no folder is given, auto-number as `disk`/`disk2`/… in cwd. | UC24E |
| UFR-CON-106 | `image --in <src> --out <dst> [--st\|--msa\|--dir]` shall use explicit source and destination arguments; positional-only `image --msa path.st` shall print a deprecation warning and refuse. Without `--out`, defaults to `./disk.st`, `./disk.msa`, or `./disk/`. (P58) | UC24G |

### 1.2 Trace Console — `TRC`

| ID          | Requirement                                                                                                   |  UC   |
|-------------|---------------------------------------------------------------------------------------------------------------|------|
| UFR-TRC-001 | The trace console shall display log entries with colour coding by level (TRACE, INFO, ERROR, TODO).           |  UC1  |
| UFR-TRC-002 | Each entry shall be timestamped and include the emitting function name and source line number.                                   |  UC1  |
| UFR-TRC-003 | Repeated TRACE entries from the same function shall be compacted as a single `[xN]` counter entry.           | UC1  |
| UFR-TRC-004 | All log entries shall be written to `st4ever_trace.log` regardless of console visibility.                    |  UC1  |
| UFR-TRC-005 | LOG_INFO, LOG_ERROR, and LOG_TODO shall always be emitted regardless of the TRACE filter.                    | UC1  |
| UFR-TRC-006 | LOG_TRACE entries shall be suppressible independently from the other levels.                                  |  UC1  |
| UFR-TRC-007 | The trace console shall appear as a dedicated non-modal GUI window (Win32 / X11).                            |  UC4.4|
| UFR-TRC-008 | The trace window shall render log entries colour-coded by level: TRACE=grey, INFO=cyan, ERROR=red, TODO=magenta. |  UC4.4|
| UFR-TRC-009 | The trace window shall auto-scroll to the newest entry on append; manual scroll disables auto-scroll until End is pressed. |  UC4.4|
| UFR-TRC-010 | Opening the trace window shall not steal keyboard focus from the console.                                     | UC4.4|
| UFR-TRC-011 | `trace clear` shall erase all lines from the GUI trace window ring buffer without affecting the log file. (P27) | UC5  |
| UFR-TRC-012 | `trace level <all\|info\|error\|todo>` shall set a display filter on the GUI trace window; lines below the filter level shall be hidden without being removed from the ring buffer or the log file. Levels (inclusive upward): `todo`=LOG_TODO only; `error`=ERROR+TODO; `info`=INFO+ERROR+TODO; `all`=TRACE+INFO+ERROR+TODO (replaces deprecated `trace`). (P28, ADAPTED P57 UC24G) | UC5, UC24G |

### 1.3 GUI Framework — `GUI` (UC3.1 infra ✓, UC3.2 renderer, UC3.3 dir view)

| ID          | Requirement                                                                                                   |  UC     |
|-------------|---------------------------------------------------------------------------------------------------------------|--------|
| UFR-GUI-001 | Each view command shall open a dedicated non-modal window running in its own thread.                          | UC3.1  |
| UFR-GUI-002 | The console thread shall communicate with view threads via a bounded thread-safe message queue.               | UC3.1  |
| UFR-GUI-003 | A view shall notify the console of user actions (file selected, close) via a registered event callback.       | UC3.1  |
| UFR-GUI-004 | The application shall support up to 16 simultaneously open views.                                             | UC3.1  |
| UFR-GUI-005 | All 2D rendering (text, rectangles, lines) shall use Direct2D (Windows) or X11/XRender (Linux).              |  UC3.2  |
| UFR-GUI-006 | Each view's window title bar shall be updated dynamically to reflect the current context (R18).               | UC3.3  |
| UFR-GUI-007 | A newly opened view window shall automatically receive keyboard focus without requiring the user to click or alt-tab. |  UC4.1 |

### 1.4 Directory View — `DIR` (TODO UC3.3)

| ID          | Requirement                                                                                                   |  UC   |
|-------------|---------------------------------------------------------------------------------------------------------------|------|
| UFR-DIR-001 | The directory view shall display the file tree of the target path, indented and expandable.                  | UC3.3|
| UFR-DIR-002 | Left-clicking a file or pressing Space shall select it as the default argument for load, edit, image, where. | UC3.3|
| UFR-DIR-003 | A `+` / `-` control shall expand or collapse a directory node.                                               |  UC3.3|
| UFR-DIR-004 | A `..` entry at the top shall navigate to the parent directory.                                                 | UC3.3|
| UFR-DIR-005 | Right-clicking a file shall display a context menu with `load` and `edit` options.    | TODO UC7 |
| UFR-DIR-006 | Right-clicking a directory shall display a context menu with `mount` and `image` options.    | TODO UC18|
| UFR-DIR-007 | Hidden entries (names starting with `.`) shall be excluded from the directory view by default; `dir -a` shall include them. | UC4.1 |
| UFR-DIR-008 | ESC key shall close the directory view without requiring console-thread action.                              | UC4.1 |
| UFR-DIR-009 | LEFT arrow key shall collapse an expanded directory node; RIGHT arrow key shall expand a collapsed directory node (loading children lazily if needed). | UC4.1 |
| UFR-DIR-010 | SPACE shall update the default selection without modifying the expand/collapse state; ENTER shall activate the node (expand/collapse/navigate). |  UC4.1 |
| UFR-DIR-011 | The `H` key shall toggle the visibility of hidden files (entries starting with `.`) in the currently open directory view, reloading the root children with the new filter. | UC5 |
| UFR-DIR-012 | The F5 key shall refresh the directory listing from disk while preserving the current expansion state: directories that were expanded before the refresh shall remain expanded afterwards; deleted directories are silently dropped. (P22) |  UC5 |
| UFR-DIR-013 | When a file is committed via ENTER or SPACE in the dir view, a dark green secondary background (`g_dir_clrLastSel`) shall be rendered on that row in `dir_render()`, visually distinct from the navigation-cursor highlight. The indicator persists when the cursor moves; a new commit updates it. (P11) |  UC7 |
| UFR-DIR-014 | ALT+LEFT shall navigate to the previous path in the directory view's navigation history; ALT+RIGHT shall navigate to the next path. The history shall be seeded with the initial path at `dir_open()` time and updated each time the root changes via `dir_navigate_up()` or explicit navigation. The history stack is non-cyclical (max `DIR_NAV_HIST_MAX` entries). (P10) |  UC18.2 |
| UFR-DIR-015 | CTRL+SPACE shall toggle multi-selection of the currently focused **file** entry (not directories). The multi-selected set is displayed with a purple background (`g_dir_clrMultiSel`), distinct from the green last-committed indicator (P11) and the blue cursor highlight. The set holds up to `DIR_MULTI_SEL_MAX` paths. Activating CTRL+SPACE shall **clear** the single (green) selection (`szLastSelected`); activating plain SPACE shall **clear** the multi-selection set. The two modes are mutually exclusive at all times. (P14, ADAPTED P60 UC24G) | UC18.2, UC24G |

### 1.5 File System Abstraction — `FIL` (UC6)

> **Note (DOC-02):** These entries are **derived/design requirements** (platform portability abstraction). They do not map to a user-visible business story; they pin the contract between `file.h` and all callers. Parent UFR: `—` (derived). Corresponding SW requirements in §2.10.

| ID          | Requirement                                                                                                         |  UC   |
|-------------|---------------------------------------------------------------------------------------------------------------------|------|
| UFR-FIL-001 | The application shall provide a portable `file_stat()` function that returns whether a path exists, whether it is a directory, its size in bytes, and its lowercase extension (without the dot). A non-existent path shall not be an error. |  UC6 |
| UFR-FIL-002 | The application shall provide `file_open()` to open an existing file for reading, create/truncate for writing, or open/create for appending, returning an opaque handle. |  UC6 |
| UFR-FIL-003 | `file_read()` shall read up to N bytes from an open file into a caller-supplied buffer, reporting the actual byte count; a partial read at EOF shall not be an error. |  UC6 |
| UFR-FIL-004 | `file_write()` shall write exactly N bytes to an open file; a short write shall be an error. |  UC6 |
| UFR-FIL-005 | `file_close()` shall close the file, release the handle, and set the caller's pointer to NULL; calling on a NULL handle shall be a safe no-op. | UC6 |
| UFR-FIL-006 | `file_mkdir()` shall create a single directory level; calling on an already-existing directory shall succeed silently. | UC6 |
| UFR-FIL-007 | `file_list_dir()` shall enumerate directory entries via a user-supplied callback, excluding `.` and `..` always and optionally entries starting with `.`; the callback receives the full path, the entry name, and a pre-filled `file_stat_t`. | UC6 |

### 1.6 Load Command — `LOD` (UC7)

| ID          | Requirement                                                                                                         | Status   | UC   |
|-------------|---------------------------------------------------------------------------------------------------------------------|----------|------|
| UFR-LOD-001 | The `load` command shall accept a file path as argument; when no argument is given it shall fall back to the path selected via `dir`; if neither is available, it shall display an informational message and return without error. | ✓ UC7 | UC7 |
| UFR-LOD-002 | The `load` command shall detect the file type via `file_stat()` and reject directories and disk images (`.st`/`.msa`/`.stx`) with a user-readable message indicating that `mount` should be used instead. | ✓ UC7 | UC7 |
| UFR-LOD-003 | For any accepted non-PRG file, `load` shall copy the file content verbatim into emulated ST RAM at address `ST_LOAD_BASE` (0x0800) and report the load address and byte count to the user. | ✓ UC7 | UC7 |
| UFR-LOD-004 | For ATARI ST executables (`.prg`/`.ttp`/`.tos`), `load` shall validate the `0x601A` magic, load the `.text`+`.data` sections at `ST_LOAD_BASE`, apply the fixup relocation table (when abs_flag=0), and report the result including the fixup count. | ✓ UC15 | UC7/UC15 |
| UFR-LOD-005 | The `info` command shall display the currently loaded binary name, type, ST load address, and byte count; if nothing is loaded, it shall display `(none)`. | ✓ UC7 | UC7 |
| UFR-LOD-006 | For `.prg`/`.ttp`/`.tos` files, `load` shall zero the `.bss` section in ST RAM immediately after the `.data` section; the BSS area is not present in the file and must be initialised to zero regardless of prior RAM content. | ✓ UC15 | UC15 |
| UFR-LOD-007 | For relocatable PRG files (abs_flag=0), `load` shall apply the Atari ST fixup relocation table: each longword address in `.text`+`.data` pointed to by the fixup table shall be incremented by `ST_LOAD_BASE`; a fixup offset that points outside `.text`+`.data` shall cause `load` to return an error without modifying the previously loaded state. | ✓ UC15 | UC15 |
| UFR-LOD-008 | For absolute PRG files (abs_flag=1), `load` shall skip fixup processing entirely; the fixup table is absent from the file. | ✓ UC15 | UC15 |

### 1.7 Editor Views — `EDT` (UC8 text editor ✓, UC9 hex+ASCII ✓, UC10 hex+disasm ✓)

| ID          | User Functional Requirement                                                                                                                                         | Status   | UC    |
|-------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------|----------|-------|
| UFR-EDT-001 | The `edit` command on a text file (non-binary, non-image extension) shall open a D2D window showing the file content with a line-number gutter and monospace font. | ✓ UC8    | UC8   |
| UFR-EDT-002 | The editor shall support full cursor navigation: arrow keys, Home/End (line), PgUp/PgDn (screen), CTRL+Home/End (file), CTRL+←/→ (word). SHIFT+any motion extends a rectangular selection highlighted in blue. | ✓ UC8 | UC8 |
| UFR-EDT-003 | The editor shall support character insert, ENTER (split line), Backspace (delete-back or merge lines), Delete (delete-fwd or merge lines), Tab (insert tab char). CTRL+A selects all. CTRL+C/X/V uses the system clipboard. | ✓ UC8 | UC8 |
| UFR-EDT-004 | The editor shall implement 20-level CTRL+Z undo with consecutive-insert grouping: a run of printable characters typed without intervening navigation is undone as one unit. | ✓ UC8 | UC8 |
| UFR-EDT-005 | CTRL+S shall save the file via `file.h FILE_MODE_WRITE`; the title bar shall show `[*]` when unsaved changes exist and shall remove it after a successful save (R18). | ✓ UC8 | UC8 |
| UFR-EDT-006 | The `edit` command on a binary or disk-image file (`.prg/.ttp/.tos/.st/.msa/.stx`) shall display a user-readable stub message indicating that hex editing is available in UC9. | ✓ UC8 | UC8 |
| UFR-EDT-007 | `edit backup [on\|off]` shall toggle automatic backup creation on open (enabled by default at startup): opening a text file shall create `<name>_YYYYMMDD_HHMMSS.bak` in the same directory; on close the backup shall be deleted if the file content is byte-for-byte identical to the backup, or kept if modified. Both CRLF and LF-only text files shall load with all lines intact. | ✓ UC8-bak | UC8 |
| UFR-GUI-007 | The GUI event system shall transmit keyboard modifier state (CTRL, SHIFT, ALT) as bitmask flags in `gui_event_t.uData.tKey.uiMods`; CTRL+letter keys shall be forwarded as `GUI_KEY_PRINTABLE+'A'..'Z'` with `GUI_MOD_CTRL`. The system clipboard shall be accessible via `gui_clipboard_set/get_text`. | ✓ UC8 | UC8 |
| UFR-HEX-001 | The `edit` command on a binary file (`.prg/.ttp/.tos/.bin/.raw`) shall open a D2D hex+ASCII editor window (`GUI_WND_EDIT_HEX`) displaying file content as rows of 16 bytes with a 6-digit hex address column. | ✓ UC9 | UC9 |
| UFR-HEX-002 | The hex view shall display 16 bytes per row: hex pairs separated by spaces, with an extra space gap after byte 7; bytes beyond the file end shown as spaces; non-printable bytes shown as `.` in the ASCII column. | ✓ UC9 | UC9 |
| UFR-HEX-003 | The editor shall support two zones toggled by TAB: HEX zone (nibble-by-nibble editing: 0–9/A–F) and ASCII zone (byte editing: printable 0x20–0x7E); cursor color distinguishes the active zone (blue=HEX, yellow=ASCII). | ✓ UC9 | UC9 |
| UFR-HEX-004 | CTRL+S shall save the file in-place (replace-mode, fixed size); the title bar shall show `[*]` when dirty and remove it after a successful save. ESC closes with a trace log entry if dirty. | ✓ UC9 | UC9 |
| UFR-HEX-005 | The hex editor shall display a disassembly panel to the right of the ASCII column showing 68000 instructions decoded from the file content. The panel shall be toggled with F2 (default on). TAB shall cycle three zones: HEX → ASCII → DISASM → HEX. Navigation in the DISASM zone (↑↓/PgUp/PgDn) shall move by instruction and keep the hex cursor synchronised; conversely, cursor movement in HEX/ASCII shall keep the DISASM highlight synchronised. The DISASM zone is read-only. Clicking in the DISASM panel shall switch to DISASM zone and position the cursor at the clicked instruction. Mouse scroll in the DISASM zone shall scroll the disasm panel independently of the hex panel. | ✓ UC10 | UC10 |
| UFR-HEX-006 | At `edit_hex_open()` time, the hex editor shall classify every 512-byte sector of the loaded file via `sector_classify()` and store the results in `aeSecType[]`. Each row of 16 bytes shall be rendered with a distinct background tint corresponding to the sector type (boot/FAT/dir/BSS/code/packer/data), enabling the user to locate key disk structures at a glance without navigating to each one. (P46) | ✓ UC24B | UC24B |
| UFR-HEX-007 | The hex editor shall load and save a JSON annotation file colocated with the disk image (`<basename>.json`, same directory). A 2-row info band at the bottom of the window shall display the current sector's LBA, type, BPB-derived layout (FAT1/FAT2/Root/Data LBAs) in row 1, and an editable per-sector note field in row 2. CTRL+N activates note editing; CTRL+S saves both the data file and the JSON annotation. (P47+P48) | ✓ UC24C | UC24C |
| UFR-HEX-008 | BPB auto-labels (FAT1/FAT2/Root/Data) and JSON `labeled_sectors` chips displayed in band row 1 shall be rendered in link colour (cyan) and be clickable; clicking a label shall move the hex cursor to the start of the corresponding sector (`lba * 512`). `edit_hex_set_cursor_pos()` shall provide a programmatic equivalent. (P49) | ✓ UC24D | UC24D |

### 1.8 Disk Image — `DSK` (UC16 .st ✓; UC17 .msa ✓; UC20 create TODO)

| ID          | Requirement                                                                                                                                      | Status    | UC   |
|-------------|--------------------------------------------------------------------------------------------------------------------------------------------------|-----------|------|
| UFR-DSK-001 | The application shall load a standard Atari ST DD 3.5" `.st` image file (737,280 bytes) into memory and make its FAT12 content accessible.      | ✓ UC16    | UC16 |
| UFR-DSK-002 | The application shall enumerate root directory entries of a loaded `.st` image, providing name, size, and attributes for each file.              | ✓ UC16    | UC16 |
| UFR-DSK-003 | The application shall read, write, and delete files in the root directory of an in-memory `.st` image using standard FAT12 8.3 naming rules.     | ✓ UC16    | UC16 |
| UFR-DSK-004 | The application shall save a modified in-memory `.st` image back to a file, producing a valid 737,280-byte image readable by external emulators. | ✓ UC16    | UC16 |
| UFR-DSK-005 | The application shall load a `.msa` (Magic Shadow Archiver) disk image file, decompress its per-track RLE data, and expose the same `image_st_t` interface as a `.st` image. | ✓ UC17 | UC17 |
| UFR-DSK-006 | The application shall save an in-memory `image_st_t` to a `.msa` file, compressing each track with MSA RLE when the compressed form is shorter than the raw 4608-byte track. | ✓ UC17 | UC17 |
| UFR-DSK-007 | The application shall provide a safe accessor `image_st_get_disk()` that exposes the raw byte buffer of an `image_st_t` to codec modules without breaking the opaque struct encapsulation. | ✓ UC17 | UC17 |

### 1.9 Floppy Mount / Emulation — `MNT`

> UC18.1 validated 2026-06-06. UC18.2 (drag-and-drop), UC19 (umount dialog), UC20 (image creation) planned.

| ID           | Requirement                                                                                                                                        | Status       | UC       |
|--------------|----------------------------------------------------------------------------------------------------------------------------------------------------|--------------|----------|
| UFR-MNT-001  | `mount [path]` shall open a D2D GUI view showing the FAT12 root directory of the given `.st` or `.msa` image, or of a PC directory converted to an in-memory disk. | ✓ UC18.1 | UC18.1 |
| UFR-MNT-002  | The mount view shall display a left panel listing FAT root entries (name, size) and a right panel showing disk properties (source type, total files, free bytes, modified flag). | ✓ UC18.1 | UC18.1 |
| UFR-MNT-003  | The mount view shall allow the user to add files from the PC file system via `mount_view_add_file()`, and delete selected entries via the DEL key; both actions shall update the in-memory image and refresh the view. | ✓ UC18.1 | UC18.1 |
| UFR-MNT-004  | ESC or the window close button shall close the mount view. If the in-memory image is dirty (modified since open), a save dialog is offered (see UFR-MNT-008). The `umount` command was removed in UC24E (see UFR-CON-099 — REMOVED). | ✓ UC18.1, ADAPTED UC24E | UC18.1 |
| UFR-MNT-005  | The mount view right panel shall display the BPB (BIOS Parameter Block) geometry fields read-only: heads, sectors/track, tracks, and the root directory entry capacity (RDE). The left panel header shall **not** include the `/RDE` suffix; that capacity is shown only in the right panel. (P34, P36) | ✓ UC18.2 | UC18.2 |
| UFR-MNT-006  | The mount view right panel shall display a "Bootable" indicator determined by the WD1772 checksum: the sum of the 256 LE16 words of the bootsector shall equal `0x1234 mod 0x10000`. `mount_is_bootable()` returns `ST_TRUE` if so, `ST_FALSE` otherwise (including `NULL` input). (P37) | ✓ UC18.2 | UC18.2 |
| UFR-MNT-007  | The `B` key in the mount view shall extract the 512-byte bootsector from `aDisk[0..511]` to a temporary file and open it via `edit_hex_open()`. The window title shall include a heuristic description (heads/sectors/tracks, bootable flag). Only one bootsector view shall be open at a time; pressing `B` again replaces the previous view. (P38) | ✓ UC18.2 | UC18.2 |
| UFR-MNT-008  | `umount` shall offer a dialog (or accept `--st`/`--msa`/`--dir [path]` flags) to save the in-memory disk image as `.st`, `.msa`, or an extracted directory when the image is dirty; a clean image shall close without any dialog. (P35) | ✓ UC19      | UC19     |
| UFR-MNT-009  | The mount view shall display a persistent status bar at the bottom of the window showing free space in KB, file count, and a `[*] unsaved` indicator when the image has been modified. The status bar occupies the last cell row; `iVisRows` is reduced by 2 (header + status bar). (P39) | ✓ UC19      | UC19     |

| UFR-MNT-011  | ENTER on a selected file in the mount view shall extract the FAT entry to `MOUNT_FILE_TMP` and open it via `edit_hex_open()`; only one file hex view is open at a time; pressing ENTER on a new file closes the previous view first. (P41) | ✓ UC20      | UC20     |
| UFR-MNT-012  | The `F` key in the mount view shall patch bootsector word[0] so that the sum of the 256 LE16 words equals `0x1234 mod 0x10000`; the `Bootable` indicator shall update to `Yes` and the dirty flag shall be set. The operation is idempotent. (P37 write) | ✓ UC20      | UC20     |

### 1.10 Execution Engine — `EXE`

> Design ref: CLAUDE.md §1.1.7, §5 R2, §6.29; MC68000 Programmer's Reference Manual

| ID           | User/System Functional Requirement                                                                                                    | Status       | UC    |
|--------------|---------------------------------------------------------------------------------------------------------------------------------------|--------------|-------|
| UFR-EXE-001  | The CPU emulator shall fetch, decode, and execute MC68000 instructions from ST machine RAM, updating registers and SR flags per the Motorola specification. | ✓ UC22 (partial) | UC22 |
| UFR-EXE-002  | The CPU emulator shall implement the full 12-mode EA decoder: Dn, An, (An), (An)+, -(An), d16(An), d8(An,Xn), abs.W, abs.L, d16(PC), d8(PC,Xn), #imm. | ✓ UC21       | UC21  |
| UFR-EXE-003  | Byte and word writes to data registers shall preserve the unaffected upper bits; only MOVEQ and long-size operations replace all 32 bits. | ✓ UC21       | UC21  |
| UFR-EXE-004  | MOVEA shall not affect SR flags; MOVEA.W shall sign-extend the 16-bit source to 32 bits before writing An.                            | ✓ UC21       | UC21  |
| UFR-EXE-005  | The -(A7) and (A7)+ addressing modes with byte size shall adjust A7 by 2 (not 1) to maintain word alignment on the supervisor stack. | ✓ UC21       | UC21  |
| UFR-EXE-006  | The CPU emulator shall implement ADD/SUB/CMP/AND/OR/EOR/shifts with correct SR flags (N, Z, V, C, X).                                | ✓ UC22       | UC22  |
| UFR-EXE-007  | The CPU emulator shall implement BRA/Bcc/JSR/RTS/TRAP + exception vector dispatch.                                                   | ✓ UC23       | UC23  |
| UFR-EXE-008  | The execution monitor shall provide step, run, stop, and breakpoint controls with a register/memory display view.                     | ✓ UC25A (monitor+CPU) / UC25B (mem+asm) | UC25A |
| UFR-EXE-009  | The ST machine memory map shall dispatch byte/word/long reads and writes to the correct hardware region (RAM, ROM, Shifter, YM2149, MFP, ACIA) without crashing; HW register state shall be maintained coherently across read and write operations. | ✓ UC24 | UC24  |
| UFR-EXE-010  | The application shall classify any 512-byte sector from an Atari ST disk image by static analysis of its content, returning a ranked list of probable sector types (bootsector, FAT12, BSS, code, packer data, etc.) with confidence scores, without executing the sector content. | ✓ UC24A | UC24A |
| UFR-EXE-011  | The execution engine shall decode the Atari ST Shifter video frame buffer (at the CPU-visible screen base address) into a flat RGB32 pixel array, supporting all three hardware resolutions: low (320×200, 16 colours, 4 bitplanes), medium (640×200, 4 colours, 2 bitplanes) and high (640×400, 2 colours, 1 bitplane); the ST 3-bit palette entries shall be scaled to 8-bit per channel. | ✓ UC26 | UC26 |
| UFR-EXE-012  | The execution engine shall display the decoded Atari ST video output in a live D2D window (640×400) during program execution, updated after each instruction quantum; the image shall be scaled to the window size with aspect-ratio preservation and nearest-neighbour interpolation. | ✓ UC27 | UC27 |
| UFR-EXE-013  | The CPU emulator shall intercept Line-A opcodes ($Axxx) and dispatch them to an in-emulator Line-A handler without requiring a TOS ROM; LINEA_INIT ($A000) shall initialise a parameter block in ST RAM and return its address in register A0; other Line-A functions shall be stubbed as no-ops; Line-F opcodes ($Fxxx) shall raise the CPU_VEC_LINE_F exception. | ✓ UC28 | UC28 |
| UFR-EXE-014  | The CPU emulator shall intercept TRAP #1 (GEMDOS) and TRAP #14 (XBIOS) at emulator level without a TOS ROM: GEMDOS Pterm0 (fn=0) and Pterm (fn=76) shall set CPU state to CPU_STATE_STOPPED; XBIOS Vsync (fn=37) shall return immediately; XBIOS Setpalette (fn=5) shall update all 16 palette entries via the HW dispatcher; XBIOS Setcolor (fn=7) shall update one palette entry; XBIOS Setscreen (fn=3) shall update the physical screen base and/or resolution (−1 = leave unchanged); Line-A PUT_PIXEL ($A001) shall write a pixel into the bitplane frame buffer using D0=color, D1=y, D2=x. | ✓ UC29 | UC29 |

### 1.11 Design Constraints — Internal API (DOC-01)

> **Note:** These entries were listed in §1.1 (CON) through UC24F but they are **SW-level design constraints**, not user-visible behaviours. They describe internal module APIs and data structures. They have been moved here per DOC-01 review (2026-06-10). Their IDs are preserved unchanged to maintain TC.md traceability.

| ID          | Internal Design Constraint                                                                                                                        | UC      |
|-------------|---------------------------------------------------------------------------------------------------------------------------------------------------|---------|
| UFR-CON-100 | `image_st_mkdir(ptImg, szName)` shall create a FAT12 subdirectory entry in the root directory of an in-memory image, allocating one cluster initialised with `.` and `..` entries. | UC24F |
| UFR-CON-101 | `image_st_list_dir(ptImg, szDirName, ...)` shall enumerate entries in a named subdirectory; `NULL`/`""` shall behave identically to `image_st_list_root()`. | UC24F |
| UFR-CON-102 | `image_st_write_file_in_dir(ptImg, szDirName, szFileName, pData, uiSize)` shall write a file into a named subdirectory's cluster chain, finding a free slot (0x00 or 0xE5) in the cluster data. | UC24F |
| UFR-CON-103 | `mount_view_t` shall include `szCurDir[IST_NAME_MAX]`, `aszNavStack[8][IST_NAME_MAX]`, and `iNavDepth` to track in-image directory navigation state. | UC24F |
| UFR-CON-104 | In the mount view, pressing ENTER on a SUBDIR entry shall push the current dir onto the nav stack and navigate into the subdirectory; pressing LEFT or BACKSPACE shall pop the stack and navigate to the parent. | UC24F |
| UFR-CON-105 | `mount_dir_cb()` shall recurse 1 level into local subdirectories via `image_st_mkdir()` + `image_st_write_file_in_dir()`; `mount_save_image(MOUNT_SAVE_DIR)` shall extract subdirectory contents alongside root files. | UC24F |

### 1.12 DEVPAC3 Assembler — `ASM`

> Design ref: CLAUDE.md §5 R7, §6.30A; DEVPAC3 reference manual (Hisoft/HiSoft Systems)

| ID           | User/System Functional Requirement                                                                                                    | Status       | UC    |
|--------------|---------------------------------------------------------------------------------------------------------------------------------------|--------------|-------|
| UFR-ASM-001  | The application shall provide a two-pass DEVPAC3-syntax assembler that reads a `.S` source file, resolves labels and EQU constants, processes SECTION/DC/DS/EVEN/END directives, and reports errors to the caller. | ✓ UC30A | UC30A |
| UFR-ASM-002  | The assembler shall produce a valid Atari ST PRG binary with a 28-byte big-endian header (magic 0x601A, text/data/bss sizes, abs_flag), followed by the .text section, .data section, and a PRG fixup table encoding the positions of all relocatable LONG values. | ✓ UC30A | UC30A |
| UFR-ASM-003  | The assembler shall accept source files with either LF or CRLF line endings and produce bit-identical binary output regardless of the line-ending style present in the source file. | ✓ UC30B | UC30B |
| UFR-ASM-004  | The assembler shall encode the 68000 instruction subset MOVE/MOVEA/MOVEQ/LEA/CLR/SWAP using all applicable Effective Address modes; the produced binary shall be byte-identical to the output of the real DEVPAC3 assembler on an ATARI ST, as validated by the round-trip disassemble→reassemble test. | ✓ UC30B | UC30B |
| UFR-ASM-005  | The assembler shall encode the 68000 ALU + control-flow instruction subset: ADD/SUB/AND/OR (with automatic EA↔Dn direction detection), CMP/EOR (fixed direction), immediate ALU (ADDI/SUBI/CMPI/ANDI/ORI/EORI), quick (ADDQ/SUBQ, immediate 1–8), unary (NEG/NOT/TST/EXT.W/EXT.L), implied control (NOP/RTS/RTR/RTE), STOP/#SR, TRAP/#n (0–15), JMP/JSR, LINK An/#d16, UNLK An, and branches BRA/BSR/Bcc (14 conditions + BHS/BLO aliases) always in long form (4 bytes, 16-bit signed displacement). | ✓ UC30C | UC30C |
| UFR-ASM-006  | The assembler shall complete the 68000 base instruction set by encoding: shifts (ASL/ASR/LSL/LSR/ROL/ROR/ROXL/ROXR — immediate count 1–8 or register), bit operations (BTST/BCHG/BCLR/BSET — dynamic Dn or static #imm), MOVEM.W/L (register-list to/from EA, predecrement mask reversed), ADDA/SUBA (address register destination, .W and .L), MULU/MULS/DIVU/DIVS (.W source), ADDX/SUBX (Dn,Dn or -(An),-(An) only), Scc (16 conditions), DBcc (16 conditions, 16-bit displacement), EXG (three modes), and PEA (control EA only). | ✓ UC30D | UC30D |
| UFR-ASM-007  | The assembler shall produce a `.text` section byte-identical to the output of the real DEVPAC3 assembler on an ATARI ST when given a 4072-line 68000 full-instruction-set-coverage source (`SOURCE.S`). Zero byte differences shall be measured by direct comparison with the reference binary (`SOURCE.PRG`, 10 218 bytes .text). | ✓ UC30E | UC30E |

---

### 1.13 Annotation Engine — `ANN`

> Design ref: CLAUDE.md §6.UC30G; depends on `disassemble.h` (UC11–14), `annotate.h` (UC30G)

| ID           | User/System Functional Requirement                                                                                                                  | Status   | UC    |
|--------------|-----------------------------------------------------------------------------------------------------------------------------------------------------|----------|-------|
| UFR-ANN-001  | The application shall provide a 68000 disassembly annotation engine that, given a PRG/TTP binary and its linear `disasm_result_t[]` array, detects EVEN-pad misalignments (re-disassembles from the true entry point and substitutes the corrected instructions in output), labels control-flow targets (fixup addresses → `fix_`/`dat_`/`bss_`, JSR/BSR → `sub_`, Bcc/DBcc → `loc_`, BRA → `bra_`), detects prologue/epilogue/return patterns by mnemonic sequence matching, and writes a fully annotated disassembly file. | ✓ UC30G | UC30G |

---

## 2. Software Requirements

Software Requirements are technical refinements of Section 1 UFRs.  They are
formulated at API level: function contracts, return codes, data invariants.
Each REQ traces back to a parent UFR.  Where a component is not yet
user-visible (STM, CPU, DIS in UC1), the parent UFR is the execution-engine
requirement that will expose it (`UFR-EXE-*`, planned UC21–27).

### 2.1 Trace Subsystem — `trace.h` / `trace.c`

> Design ref: CLAUDE.md §1.1.10, §4.7, §6.1

| ID          | Software Requirement                                                                                               | Parent UFR               | Status        | UC   |
|-------------|--------------------------------------------------------------------------------------------------------------------|--------------------------|---------------|------|
| REQ-TRC-001 | `trace_init(bOpen)` shall open the log file and optionally show the console. Returns `ST_NO_ERROR`.                | UFR-TRC-001, UFR-CON-033 | ✓ UC1         | UC1  |
| REQ-TRC-002 | `trace_init()` called when already initialised shall return `ST_NO_ERROR` (idempotent; warning to stderr only).    | UFR-TRC-001              | ✓ UC1         | UC1  |
| REQ-TRC-003 | `trace_is_open()` shall return `ST_TRUE` immediately after `trace_init(ST_TRUE)`.                                 | UFR-TRC-001              | ✓ UC1         | UC1  |
| REQ-TRC-004 | `LOG_TRACE`, `LOG_INFO`, `LOG_ERROR`, `LOG_TODO` shall each emit one entry without crashing.                       | UFR-TRC-001, UFR-TRC-005 | ✓ UC1         | UC1  |
| REQ-TRC-005 | Consecutive `LOG_TRACE` calls from the same function shall be compacted to a single `[xN]` entry.                  | UFR-TRC-003              | ✓ UC1         | UC1  |
| REQ-TRC-006 | `trace_close()` shall return `ST_NO_ERROR` and set `trace_is_open()` to `ST_FALSE`.                               | UFR-CON-031              | ✓ UC1         | UC1  |
| REQ-TRC-007 | `trace_close()` called when already closed shall return `ST_NO_ERROR` (idempotent).                               | UFR-CON-031              | ✓ UC1         | UC1  |
| REQ-TRC-008 | `trace_open()` shall return `ST_NO_ERROR` and set `trace_is_open()` to `ST_TRUE`.                                 | UFR-CON-030              | ✓ UC1         | UC1  |
| REQ-TRC-009 | `trace_set_trace_enabled(ST_FALSE)` shall suppress `LOG_TRACE` only; INFO/ERROR/TODO unaffected.                   | UFR-TRC-006              | ✓ UC1         | UC1  |
| REQ-TRC-010 | `trace_set_trace_enabled(ST_TRUE)` shall re-activate `LOG_TRACE` output immediately.                              | UFR-TRC-006              | ✓ UC1         | UC1  |
| REQ-TRC-011 | `trace_is_trace_enabled()` shall reflect the current filter state accurately.                                     | UFR-TRC-006              | ✓ UC1         | UC1  |
| REQ-TRC-012 | `trace_shutdown()` shall flush pending entries, close the log file, and free all resources.                       | UFR-TRC-004              | ✓ UC1         | UC1  |
| REQ-TRC-013 | Trace output shall be written to `st4ever_trace.log` (always). When the GUI view is live, stderr output is suppressed; LOG_* goes to the ring buffer only. ADAPTED UC4.4: stderr was the primary output in UC1; the GUI ring buffer replaces it. | UFR-TRC-004, UFR-TRC-001 | ✓ UC1, ADAPTED UC4.4 | UC4.4 |
| REQ-TRC-014 | `trace_open()` shall call `gui_open_window(GUI_WND_TRACE)` to open the dedicated D2D trace window; `trace_close()` shall call `gui_close_window()` to close it. | UFR-TRC-007 | ✓ UC4.4 | UC4.4 |
| REQ-TRC-017 | `trace_open()` shall be idempotent when the GUI window is already open: a second call shall return `ST_NO_ERROR` without creating a second window. | UFR-TRC-007 | ✓ UC4.4 | UC4.4 |
| REQ-TRC-018 | `trace_log()` called while the GUI view is live (`g_trace_ptView != NULL`) shall append to the ring buffer and call `gui_invalidate()` under a re-entrancy guard (`g_trace_bInNotify`). | UFR-TRC-007, UFR-TRC-001 | ✓ UC4.4 | UC4.4 |
| REQ-TRC-019 | The trace ring buffer shall hold the last `TRACE_RING_SIZE` (200) lines; the oldest line is silently evicted on overflow. | UFR-TRC-007 | ✓ UC4.4 | UC4.4 |
| REQ-TRC-020 | The trace window shall auto-scroll to the newest entry after each append when `bAutoScroll == ST_TRUE`; user scroll-up shall set `bAutoScroll = ST_FALSE`; pressing End shall set it back to `ST_TRUE`. | UFR-TRC-009 | ✓ UC4.4 | UC4.4 |
| REQ-TRC-021 | The trace window shall not steal keyboard focus on open: the `GUI_WND_TRACE` type shall bypass the `AttachThreadInput` / `SetForegroundWindow` block in `win_wnd_thread()`. | UFR-TRC-010 | ✓ UC4.4 | UC4.4 |
| REQ-TRC-022 | ESC in the trace window shall call `gui_request_close(hWnd)` (non-blocking); ↑/↓/PgUp/PgDn/Home/End and mouse wheel shall scroll the view content. | UFR-TRC-009 | ✓ UC4.4 | UC4.4 |
| REQ-TRC-015 | Each log entry shall be formatted as `HH:MM:SS [LEVEL] function:line  message` — timestamp from system clock (`localtime`/`strftime`), level tag, emitting function (`__func__`), source line (`__LINE__`). | UFR-TRC-002 | ✓ UC1 | UC1 |
| REQ-TRC-016 | `line_cmd_trace("off")` shall call `trace_set_trace_enabled(ST_FALSE)` without calling `trace_close()`; the trace view shall remain open. Calling `trace off` twice shall be harmless. (P19) | UFR-CON-031 | ✓ P19 | P19 |
| REQ-TRC-023 | `trace_clear()` shall lock the ring buffer mutex, reset `iHead`, `iCount`, and `iScrollOff` to 0, unlock, and call `gui_invalidate()`. If the trace window is not open, it shall return `ST_NO_ERROR` immediately (no-op). The log file shall not be affected. | UFR-TRC-011 | ✓ UC5 | UC5 |
| REQ-TRC-024 | `trace_set_view_level(eMinLevel)` shall update the global `g_trace_eViewMinLevel` and the `eViewMinLevel` field of the active `trace_view_t` (if open), then call `gui_invalidate()`. The filter shall apply to rendering only; the ring buffer and log file receive all entries regardless of level. | UFR-TRC-012 | ✓ UC5 | UC5 |
| REQ-TRC-025 | `trace_get_view_level()` shall return the current `g_trace_eViewMinLevel` value. The global default is `LOG_LEVEL_TRACE` (show all). The level shall persist across `trace_close()` / `trace_open()` cycles: `trace_open()` shall copy `g_trace_eViewMinLevel` into the new `trace_view_t.eViewMinLevel`. | UFR-TRC-012 | ✓ UC5 | UC5 |
| REQ-TRC-026 | In `trace_render()`, for each line in the ring buffer, if `eLevel < ptView->eViewMinLevel` the line shall be skipped without consuming a screen row. The screen row counter shall advance only for lines that pass the filter. | UFR-TRC-012 | ✓ UC5 | UC5 |

### 2.2 Console Line Reader — `line.h` / `line.c`

> Design ref: CLAUDE.md §1.1 (table commandes validées + sous-sections dir/load/edit…), §5 R5

| ID           | Software Requirement                                                                                    | Parent UFR               | Status   | UC   |
|--------------|---------------------------------------------------------------------------------------------------------|--------------------------|----------|------|
| REQ-CON-001  | `line_init(NULL)` shall return `ST_ERROR` without modifying any state.                                 | UFR-CON-001              | ✓ UC1    | UC1  |
| REQ-CON-002  | `line_init(ptCtx)` shall set `ptCtx->bRunning = ST_TRUE`.                                              | UFR-CON-001              | ✓ UC1    | UC1  |
| REQ-CON-003  | `line_init(ptCtx)` shall populate `ptCtx->szCwd` with the current working directory (non-empty).       | UFR-CON-001              | ✓ UC1    | UC1  |
| REQ-CON-004  | `line_shutdown(NULL)` shall return `ST_ERROR` without modifying any state.                             | UFR-CON-001              | ✓ UC1    | UC1  |
| REQ-CON-005  | `line_shutdown(ptCtx)` shall set `ptCtx->bRunning = ST_FALSE`.                                        | UFR-CON-001              | ✓ UC1    | UC1  |
| REQ-CON-006  | `line_run()` shall dispatch `help` / `h` / CTRL+H to the help handler.                                | UFR-CON-010              | ✓ UC1    | UC1  |
| REQ-CON-007  | `line_run()` shall dispatch `quit` / `q` / CTRL+Q / CTRL+C to the quit handler and exit the loop.    | UFR-CON-020              | ✓ UC1    | UC1  |
| REQ-CON-008  | `line_run()` shall dispatch `trace on/off/toggle` to the trace command handler.                       | UFR-CON-030..032         | ✓ UC2    | UC2  |
| REQ-CON-009  | All unimplemented commands shall dispatch to `line_cmd_stub()` and emit `LOG_TODO`.                    | UFR-CON-006              | ✓ UC1    | UC1  |
| REQ-CON-010  | `line_run()` shall support cursor movement (←/→/Home/End), Backspace/Delete, and CTRL shortcuts via the rich line editor when stdin is a TTY. | UFR-CON-008, UFR-CON-041..046 | ✓ UC4.2 | UC4.2 |
| REQ-CON-015  | `line_run()` shall fall back to plain `fgets()` input when `console_set_raw()` returns `ST_ERROR` (non-TTY: CI, pipes). | UFR-CON-001 | ✓ UC4.2 | UC4.2 |
| REQ-CON-016  | `line_run()` shall call `console_restore()` after the main loop when raw mode was active.             | UFR-CON-001              | ✓ UC4.2  | UC4.2 |
| REQ-CON-017  | `line_read_rich()` shall browse history with ↑/↓: UP stores the current edit buffer in `szSavedInput` and fetches entries from most-recent toward oldest; DOWN moves toward newest; pressing DOWN past the newest restores `szSavedInput`. | UFR-CON-007 | ✓ UC4.3 | UC4.3 |
| REQ-CON-018  | TAB on the first word shall call `line_complete_cmd_query()`; TAB on subsequent words shall call `line_complete_path_query()`. One candidate → immediate suffix insertion. Multiple candidates → P23bis: first TAB inserts the longest common prefix of all candidates; subsequent TABs cycle ghost text. Any non-TAB key clears ghost. | UFR-CON-009, UFR-CON-084 | ✓ UC4.3, P23bis UC5 | UC5 |
| REQ-CON-019  | `line_history_add()` shall silently ignore empty strings and exact duplicates of the most-recent entry. The ring buffer is capped at `LINE_HISTORY_MAX` (64); the oldest entry is evicted when full. | UFR-CON-007 | ✓ UC4.3 | UC4.3 |
| REQ-CON-020  | `line_init()` shall call `line_history_load(NULL)` to restore history from `$HOME/.st4ever_history`; `line_shutdown()` shall call `line_history_save(NULL)` to persist it. A missing file on load shall return `ST_NO_ERROR` (first-run case). | UFR-CON-007 | ✓ UC4.3 | UC4.3 |
| REQ-CON-021  | `line_cmd_colors()` shall toggle `g_line_bColors` when called without argument; `colors on/off` shall force the value. All ANSI output shall be gated by `c_*()` static-inline functions that return `""` when colors are disabled. | UFR-CON-047 | ✓ UC4.3 | UC4.3 |
| REQ-CON-022  | When `szScriptFile[0] != '\0'`, `line_run()` shall open the file and dispatch each non-blank, non-comment line through `line_parse_cmd()` + `line_dispatch()` without entering raw mode. A missing file shall return `ST_ERROR`. | UFR-CON-048 | ✓ UC4.3 | UC4.3 |
| REQ-CON-023  | `line_set_selected(ptCtx, szPath)` and `line_get_selected(ptCtx, szBuf, uiBufLen)` shall acquire `ptCtx->ptSelectedMutex` before accessing `szSelected`; `set_selected(ptCtx, NULL)` shall clear the field. | UFR-DIR-002 | ✓ UC4.3 | UC4.3 |
| REQ-CON-024  | `line_build_prompt()` shall prepend `[T]` when `trace_is_open() == ST_TRUE` and `[basename]` when `szSelected` is non-empty; both are included, neither, or just one depending on state. | UFR-CON-049 | ✓ UC4.3 | UC4.3 |
| REQ-CON-025  | `line_cmd_where()` shall print `ptCtx->szCwd` and the result of `line_get_selected()` to stdout; if no file is selected, it shall print `(none)`. Extra arguments shall trigger a warning and be ignored. | UFR-CON-080 | ✓ UC5 | UC5 |
| REQ-CON-026  | `line_cmd_info()` shall print a dashboard covering: cwd, selected file, trace state (open/closed + LOG_TRACE on/off), colors state (on/off), history entry count, mounted disk (stub: "(none)"), and loaded binary (stub: "(none)"). Extra arguments shall trigger a warning. | UFR-CON-081 | ✓ UC5 | UC5 |
| REQ-CON-027  | `line_cmd_history([N])` shall print the last `min(N, count)` history entries numbered from 1. Without an argument, N defaults to 10. A non-positive or non-numeric N shall produce a warning and no output. If history is empty, it shall print `(no history)`. | UFR-CON-082 | ✓ UC5 | UC5 |
| REQ-CON-028  | `line_update_console_title(ptCtx)` shall update the OS window/terminal title to `"ST4Ever vX.Y.Z \| cwd [\| sel: basename] [\| T]"`. On Windows it shall call `SetConsoleTitleA()`; on Linux it shall emit ANSI OSC `\033]0;...\007`. A NULL `ptCtx` shall not crash (minimal title with no cwd). The function shall be called at `line_run()` start and after every `line_dispatch()` call. | UFR-CON-083 | ✓ UC5 | UC5 |
| REQ-CON-029  | `line_init()` shall detect stdout TTY status via `_isatty(_fileno(stdout))` (Windows) or `isatty(STDOUT_FILENO)` (Linux) and set `g_line_bColors` accordingly: `ST_TRUE` for a live terminal, `ST_FALSE` for a pipe or file. `colors on/off` shall remain available to override. | UFR-CON-085 | ✓ UC5 | UC5 |
| REQ-CON-030  | `line_cmd_trace()` shall accept the sub-command `clear` (calls `trace_clear()`, prints confirmation) and `level <trace\|info\|error>` (calls `trace_set_view_level()`, prints confirmation). Unknown first arguments shall produce a warning listing all valid sub-commands. | UFR-TRC-011, UFR-TRC-012 | ✓ UC5 | UC5 |
| REQ-CON-031  | `line_complete_cmd_query()` shall include `"info"` and `"history"` in its candidate set, matching on both the full name and the single-letter shortcut (`"n"` and `"y"` respectively). | UFR-CON-009 | ✓ UC5 | UC5 |
| REQ-CON-032  | `line_cmd_st2msa()` and `line_cmd_msa2st()` shall dispatch to `line_cmd_convert()` with the appropriate source/destination extension pair. `line_cmd_convert()` shall: without `--all`, convert the single file given as argument or selected via `dir` (warn if no selection); with `--all`, scan the directory (from `--dir`, selection, or cwd) and convert every matching file. Files with the wrong extension shall produce a warning and `ST_NO_ERROR` (non-fatal). | UFR-CON-092, UFR-CON-093 | ✓ UC20A | UC20A |
| REQ-CON-033  | `line_conv_one(szSrc, szDst, szSrcExt, szDstExt)` shall verify the source extension via `file_stat().szExt`; `.st` → `image_st_load` + `image_msa_save`; `.msa` → `image_msa_load` + `image_st_save`; on failure it shall close any partially-loaded image and return `ST_ERROR` without leaving a corrupted destination file. | UFR-CON-092, UFR-CON-093 | ✓ UC20A | UC20A |
| REQ-CON-034  | `line_conv_rec_cb` shall have the `file_list_fn` signature (`void`, `const file_stat_t *`); it shall recurse into subdirectories if `bRecurse == ST_TRUE`; individual file failures shall increment `iFailed` without aborting the batch. | UFR-CON-092, UFR-CON-093 | ✓ UC20A | UC20A |
| REQ-CON-035  | `line_cmd_dir()` shall accept a `--select <path>` flag: validate the path with `file_stat()`; on success call `line_set_selected(ptCtx, szSelPath)` + `line_update_console_title()` and return `ST_NO_ERROR` without opening the dir GUI view; on missing path arg or non-existent path print error and return `ST_NO_ERROR`. | UFR-CON-094 | ✓ UC24E | `line_cmd_dir()` |
| REQ-CON-036  | `line_cmd_script()` (`CMD_SCRIPT`, alias `r`) shall require exactly one argument; with no argument it shall print a usage warning and return `ST_NO_ERROR`; with one argument it shall call `line_exec_script(ptCtx, argv[1])` and propagate its return via `line_print_error` on failure. `line_exec_script(ptCtx, szPath)` shall open `szPath`, execute each non-comment non-blank line via `line_dispatch()`, and return `ST_ERROR` if the file cannot be opened. | UFR-CON-095 | ✓ UC24E | `line_cmd_script()`, `line_exec_script()` |
| REQ-CON-037  | `CON_KEY_CTRL_O` (0x0F) shall be defined in `console.h`; in `line_read_rich()` it shall dispatch `"mount"` via `line_shortcut()`, replacing the removed `CON_KEY_CTRL_U`. | UFR-CON-096 | ✓ UC24E | `line_read_rich()` |
| REQ-CON-038  | `line_cmd_edit()` shall parse `-h`/`--hex` flags before the filename; when present, `bForceHex = ST_TRUE` shall bypass extension detection and call `edit_hex_open()` unconditionally; without the flag, extension routing is unchanged. | UFR-CON-097 | ✓ UC24E | `line_cmd_edit()` |
| REQ-CON-039  | `line_cmd_image()` with `--dir [folder]` shall: (1) compute the destination directory (`folder` if given, else auto-number `disk`/`disk2`/… in cwd); (2) if a mount view is open, call `mount_save_image(MOUNT_SAVE_DIR, dest)`; (3) else if a `.st`/`.msa` file is selected or specified, open it via `mount_view_open()` + `mount_save_image(MOUNT_SAVE_DIR, dest)` + `mount_view_close()`; (4) else print a warning. | UFR-CON-098 | ✓ UC24E | `line_cmd_image()` |
| REQ-CON-040  | `CMD_UMOUNT` shall not exist in `cmd_id_t`; `line_cmd_umount()` shall not exist; the string `"umount"` shall not appear in `g_line_aCmds[]`; `line_complete_cmd_query("umount", ...)` shall return 0. | UFR-CON-099 (REMOVED) | ✓ UC24E | `line.h`, `line.c` |
| REQ-CON-041  | `line_cmd_trace()` `level` sub-command shall accept `all\|info\|error\|todo`; `all` maps to `LOG_LEVEL_TRACE` (show everything); `info` maps to `LOG_LEVEL_INFO`; `error` maps to `LOG_LEVEL_ERROR`; `todo` maps to `LOG_LEVEL_TODO`. The canonical display string for `LOG_LEVEL_TRACE` shall be `"all"`. Unknown level strings shall emit a warning listing all valid values. (P57) Impl: `line_cmd_trace()` | UFR-TRC-012 | ✓ UC24G | `line.c` |
| REQ-CON-042  | `line_cmd_image()` shall accept `--in <src>` (explicit source path: directory or `.st`/`.msa` file) and `--out <dest>` (explicit output path) flags. When `--in` is absent, source priority is: open mount view → `line_get_selected()`. When `--out` is absent, the destination is auto-named (`disk.st`, `disk.msa`, or `disk/`). A positional path argument without `--in`/`--out` shall emit a deprecation warning and be rejected. (P58) Impl: `line_cmd_image()`, `line_is_disk_path()` | UFR-CON-106 | ✓ UC24G | `line.c` |

### 2.3 ST Machine Emulator — `ST.h` / `ST.c`

> Design ref: src/ST.h (memory map 24-bit address space), CLAUDE.md §5 R6, R9
> Parent UFR: UFR-EXE-001 (init/shutdown), UFR-EXE-009 (memory map dispatch, UC24)

| ID           | Software Requirement                                                                                    | Parent UFR    | Status        | UC    |
|--------------|---------------------------------------------------------------------------------------------------------|---------------|---------------|-------|
| REQ-STM-001  | `st_init(NULL, *)` shall return `ST_ERROR`.                                                             | — (see UC25)  | ✓ UC1         | UC1   |
| REQ-STM-002  | `st_init(ptMachine, *)` shall set `ptMachine->bPoweredOn = ST_TRUE`.                                   | — (see UC25)  | ✓ UC1         | UC1   |
| REQ-STM-003  | `st_init()` shall initialise the video resolution to `ST_RES_LOW`.                                     | — (see UC25)  | ✓ UC1         | UC1   |
| REQ-STM-004  | `st_write_byte(NULL,…)` and `st_read_byte(NULL,…)` shall return `ST_ERROR`.                            | — (see UC25)  | ✓ UC1         | UC1   |
| REQ-STM-005  | `st_read_byte(…, NULL)` shall return `ST_ERROR`.                                                       | — (see UC25)  | ✓ UC1         | UC1   |
| REQ-STM-006  | Byte read/write at a valid RAM address shall produce an exact round-trip.                               | — (see UC25)  | ✓ UC1         | UC1   |
| REQ-STM-007  | Word read/write shall preserve 68000 big-endian byte order.                                            | — (see UC25)  | ✓ UC1         | UC1   |
| REQ-STM-008  | Long read/write shall preserve 68000 big-endian byte order.                                            | — (see UC25)  | ✓ UC1         | UC1   |
| REQ-STM-009  | Word access to an odd address shall return `ST_ERROR` (68000 address error).                           | — (see UC25)  | ✓ UC1         | UC1   |
| REQ-STM-010  | Long access to an odd address shall return `ST_ERROR` (68000 address error).                           | — (see UC25)  | ✓ UC1         | UC1   |
| REQ-STM-011  | Any 32-bit address passed to `st_read/write_byte` shall be masked to 24 bits (`& 0xFFFFFF`) before dispatch. Access to address ≥ `ST_RAM_SIZE` shall not crash; behaviour depends on the target region. Impl: `st_read_byte()`, `st_write_byte()` | UFR-EXE-009  | ✓ UC24        | UC24  |
| REQ-STM-012  | Reads from unmapped regions (not RAM, ROM, or any HW register block) shall return 0xFF (`ST_NO_ERROR`). Writes to unmapped regions shall be silently ignored (`ST_NO_ERROR`). Writes to the ROM area (0xF80000–0xFDFFFF) shall return `ST_ERROR` (bus error). Impl: `st_write_byte()`, `st_read_byte()` | UFR-EXE-009  | ✓ UC24        | UC24  |
| REQ-STM-013  | `st_shutdown(NULL)` shall return `ST_ERROR`.                                                           | UFR-EXE-001  | ✓ UC1         | UC1   |
| REQ-STM-014  | `st_shutdown(ptMachine)` shall set `ptMachine->bPoweredOn = ST_FALSE`.                                 | UFR-EXE-001  | ✓ UC1         | UC1   |
| REQ-STM-015  | `st_init()` shall initialise `aShifterRegs[ST_VID_SYNC_MODE]` to `0x02` (50 Hz European default). Impl: `st_init()` | UFR-EXE-009  | ✓ UC24        | UC24  |
| REQ-STM-016  | `st_write_byte()` to any Shifter offset (0xFF8200–0xFF827F) shall store the byte in `aShifterRegs[offset]` AND update the corresponding derived field: screen base bytes update `uiScreenBase`; palette bytes update `auPalette[]`; resolution byte updates `uiResolution`. Impl: `shifter_write_byte()` | UFR-EXE-009  | ✓ UC24        | UC24  |
| REQ-STM-017  | The ST colour palette shall be stored at byte offset `ST_VID_PALETTE` (0x40) from 0xFF8200, i.e. 0xFF8240–0xFF825F. `ST_VID_PALETTE = 0x40u`. Each 16-bit colour entry is big-endian: even offset = hi byte, odd offset = lo byte. Impl: `shifter_write_byte()`, `ST.h` | UFR-EXE-009  | ✓ UC24        | UC24  |
| REQ-STM-018  | Writing to 0xFF8800 shall set `uiYmRegSel = value & 0x0F` (register latch). Writing to 0xFF8802 shall store the value in `auYmRegs[uiYmRegSel]` (data write). Reading from 0xFF8800 shall return `auYmRegs[uiYmRegSel]` (data read). Impl: `ym2149_write_byte()`, `ym2149_read_byte()` | UFR-EXE-009  | ✓ UC24        | UC24  |
| REQ-STM-019  | Reads and writes to the MFP 68901 region (0xFFFA00–0xFFFA3F) shall be stored/retrieved from `aMfpRegs[offset]` without crashing. No interrupt logic is implemented. Impl: `mfp_read_byte()`, `mfp_write_byte()` | UFR-EXE-009  | ✓ UC24        | UC24  |
| REQ-STM-020  | Reads and writes to the ACIA 6850 region (0xFFFC00–0xFFFC07) shall be stored/retrieved from `aAcia[offset]` without crashing. Impl: `acia_read_byte()`, `acia_write_byte()` | UFR-EXE-009  | ✓ UC24        | UC24  |
| REQ-STM-021  | Reads from the ROM area (0xF80000–0xFDFFFF) shall return `aRom[offset]` if `bRomLoaded == ST_TRUE` and the offset is < `ST_ROM_SIZE`; otherwise 0xFF shall be returned. Impl: `st_read_byte()` | UFR-EXE-009  | ✓ UC24        | UC24  |
| REQ-STM-022  | Writes to the ROM area (0xF80000–0xFDFFFF) shall return `ST_ERROR` (bus error). `st_write_word/long` shall propagate this `ST_ERROR` to the caller. Impl: `st_write_byte()` | UFR-EXE-009  | ✓ UC24        | UC24  |
| REQ-STM-023  | `st_read_byte(NULL,…)` shall return `ST_ERROR`; `st_write_byte(NULL,…)` shall return `ST_ERROR`. `st_read_word/long(…, NULL)` shall return `ST_ERROR`. Unaligned word/long accesses shall return `ST_ERROR`. | UFR-EXE-001  | ✓ UC24        | UC24  |

### 2.4 CPU 68000 Emulator — `CPU.h` / `CPU.c`

> Design ref: CLAUDE.md §5 R2; MC68000 Programmer's Reference Manual
> Parent UFR: UFR-EXE-001..008 (§1.10)

| ID          | Software Requirement                                                                                                                          | Parent UFR    | Status        | UC    |
|-------------|-----------------------------------------------------------------------------------------------------------------------------------------------|---------------|---------------|-------|
| REQ-CPU-001 | `cpu_init(NULL, *)` and `cpu_init(*, NULL)` shall return `ST_ERROR`.                                                                         | UFR-EXE-001   | ✓ UC1         | UC1   |
| REQ-CPU-002 | `cpu_init()` shall read the initial SSP from the reset vector at address `0x000000`.                                                          | UFR-EXE-001   | ✓ UC1         | UC1   |
| REQ-CPU-003 | `cpu_init()` shall read the initial PC from the reset vector at address `0x000004`.                                                           | UFR-EXE-001   | ✓ UC1         | UC1   |
| REQ-CPU-004 | `cpu_init()` shall set the SR supervisor bit (`CPU_SR_S`) and interrupt mask to 7 (`SR = 0x2700`).                                           | UFR-EXE-001   | ✓ UC1         | UC1   |
| REQ-CPU-005 | `cpu_init()` shall set `eState = CPU_STATE_RUNNING`.                                                                                          | UFR-EXE-001   | ✓ UC1         | UC1   |
| REQ-CPU-006 | `cpu_step(NULL, *, *)` and `cpu_step(*, NULL, *)` shall return `ST_ERROR`.                                                                    | UFR-EXE-001   | ✓ UC1         | UC1   |
| REQ-CPU-007 | `cpu_step()` shall fetch the opcode word at the current PC and return it in `ptResult->uiOpcode`.                                            | UFR-EXE-001   | ✓ UC1         | UC1   |
| REQ-CPU-008 | Stub: `cpu_step()` advances PC by 2; ADAPTED UC21: `cpu_step()` advances PC by the full instruction length (opcode + extension words).       | UFR-EXE-001   | ADAPTED(UC21) | UC21  |
| REQ-CPU-009 | `cpu_step()` shall decode and execute MOVE.B/W/L, MOVEA.W/L, MOVEQ, LEA, CLR.B/W/L, SWAP.                                                   | UFR-EXE-001   | ✓ UC21        | UC21  |
| REQ-CPU-010 | `cpu_step()` shall decode and execute ADD/ADDA/ADDI/ADDQ/ADDX, SUB/SUBA/SUBI/SUBQ/SUBX, CMP/CMPA/CMPI/CMPM, AND/ANDI, OR/ORI, EOR/EORI, shifts/rotations, with correct SR flags N/Z/V/C/X. | UFR-EXE-006   | ✓ UC22        | UC22  |
| REQ-CPU-011 | `cpu_step()` shall decode and execute BRA/BSR/Bcc (short+long), JMP, JSR/RTS/RTR/RTE, TRAP, LINK/UNLK + exception vector dispatch.          | UFR-EXE-007   | ✓ UC23        | UC23  |
| REQ-CPU-012 | `cpu_ea_read()` shall implement all 12 EA modes; (An)+ shall increment An after the read; -(An) shall decrement An before.                   | UFR-EXE-002   | ✓ UC21        | UC21  |
| REQ-CPU-013 | For (A7)+ and -(A7) with byte size, A7 shall be adjusted by 2 (not 1) to preserve word alignment.                                           | UFR-EXE-005   | ✓ UC21        | UC21  |
| REQ-CPU-014 | `cpu_ea_write()` with Dn destination and byte size shall preserve bits 31–8; with word size shall preserve bits 31–16.                       | UFR-EXE-003   | ✓ UC21        | UC21  |
| REQ-CPU-015 | MOVE with An destination shall be decoded as MOVEA and shall not modify SR flags.                                                             | UFR-EXE-004   | ✓ UC21        | UC21  |
| REQ-CPU-016 | MOVEA.W shall sign-extend the 16-bit source value to 32 bits before writing the address register.                                            | UFR-EXE-004   | ✓ UC21        | UC21  |
| REQ-CPU-017 | MOVEQ shall sign-extend the 8-bit immediate in bits 7–0 of the opcode to 32 bits and write the full Dn; bit 8 of the opcode must be 0.       | UFR-EXE-001   | ✓ UC21        | UC21  |
| REQ-CPU-018 | CLR shall write 0 to the destination EA and unconditionally set N=0, Z=1, V=0, C=0.                                                          | UFR-EXE-001   | ✓ UC21        | UC21  |
| REQ-CPU-019 | LEA shall use control-mode EA only (modes 2/5/6/7.0/7.1/7.2/7.3) and write the computed address to An without modifying SR.                 | UFR-EXE-001   | ✓ UC21        | UC21  |
| REQ-CPU-020 | SWAP shall exchange bits 31–16 and bits 15–0 of Dn, then set N and Z from the 32-bit result and clear V and C.                              | UFR-EXE-001   | ✓ UC21        | UC21  |
| REQ-CPU-021 | MOVE/CLR shall set N from bit `MSB(size)` of the result, Z if the result equals 0, and clear V and C.                                        | UFR-EXE-001   | ✓ UC21        | UC21  |
| REQ-CPU-022 | `cpu_flags_add(src,dst,res,sz)`: C = unsigned carry (res < src \|\| res < dst); V = both operands same sign and result different sign; X = C; N/Z from masked result. | UFR-EXE-006   | ✓ UC22        | UC22  |
| REQ-CPU-023 | `cpu_flags_sub(src,dst,res,sz)` (dst−src=res): C = borrow (src > dst unsigned); V = operands different signs and result sign ≠ dst; X = C; N/Z from masked result. | UFR-EXE-006   | ✓ UC22        | UC22  |
| REQ-CPU-024 | ADDX/SUBX/NEGX shall use Z "not-cleared-if-zero" semantics: Z is only cleared when the result is non-zero, never set by these instructions. | UFR-EXE-006   | ✓ UC22        | UC22  |
| REQ-CPU-025 | NEG(0) shall produce result=0, C=0, Z=1 (no borrow when subtracting 0 from 0). | UFR-EXE-006   | ✓ UC22        | UC22  |
| REQ-CPU-026 | ADDA/SUBA shall not modify SR flags; they operate on the full 32-bit An. CMPA shall compute flags using the full 32-bit An as destination. | UFR-EXE-006   | ✓ UC22        | UC22  |
| REQ-CPU-027 | MULU.W shall perform unsigned 16×16→32 multiplication into Dn. MULS.W shall perform signed 16×16→32 multiplication. Both set N/Z, clear V/C. | UFR-EXE-006   | ✓ UC22        | UC22  |
| REQ-CPU-028 | DIVU/DIVS shall place the quotient in bits 15–0 of Dn and the remainder in bits 31–16. Division by zero shall be a non-fatal LOG_TODO (UC23 exception). | UFR-EXE-006   | ✓ UC22        | UC22  |
| REQ-CPU-029 | Shift count 0 in the immediate field of group-E instructions shall be interpreted as 8. Register-mode shift count shall use `Dn & 63`. | UFR-EXE-006   | ✓ UC22        | UC22  |
| REQ-CPU-030 | ASR shall preserve the MSB (sign extension) at each step. LSR shall insert 0. Both update C and X from the last bit shifted out. | UFR-EXE-006   | ✓ UC22        | UC22  |
| REQ-CPU-031 | RO(L/R) shall rotate without affecting X; ROX(L/R) shall rotate through X, updating both C and X from the transferred bit. | UFR-EXE-006   | ✓ UC22        | UC22  |
| REQ-CPU-032 | BRA (cc=0) shall branch unconditionally by the signed displacement; BSR (cc=1) shall push the return PC on the supervisor stack then jump; disp8=0 means fetch a word extension for the displacement. Impl: `cpu_exec_branch()` | UFR-EXE-007   | ✓ UC23        | UC23  |
| REQ-CPU-033 | Bcc (cc=2..15) shall branch if the 68000 condition is true (using N, Z, V, C flags per the MC68000 condition code table); not-taken Bcc shall advance PC past the displacement word only. Impl: `cpu_exec_branch()`, `cpu_eval_cc()` | UFR-EXE-007   | ✓ UC23        | UC23  |
| REQ-CPU-034 | JMP shall transfer control to the EA computed address without saving a return address; JSR shall push the PC of the instruction following the JSR onto the supervisor stack (as a long-word), then jump to the EA. Impl: `cpu_exec_misc4e()` | UFR-EXE-007   | ✓ UC23        | UC23  |
| REQ-CPU-035 | RTS shall pop a long-word from the supervisor stack into PC. RTR shall pop a word into the CCR (low byte of SR), then pop a long-word into PC, preserving the supervisor/interrupt bits of SR. Impl: `cpu_exec_misc4e()` | UFR-EXE-007   | ✓ UC23        | UC23  |
| REQ-CPU-036 | RTE shall pop a word into SR then pop a long-word into PC from the supervisor stack; the exception frame layout is [SP+0..+1]=SR, [SP+2..+5]=PC (big-endian). Impl: `cpu_exec_misc4e()` | UFR-EXE-007   | ✓ UC23        | UC23  |
| REQ-CPU-037 | NOP shall advance PC by 2 and leave all registers and flags unchanged. Impl: `cpu_exec_misc4e()` | UFR-EXE-007   | ✓ UC23        | UC23  |
| REQ-CPU-038 | STOP shall load the word extension into SR and set `eState = CPU_STATE_STOPPED`; subsequent `cpu_step()` calls on a non-RUNNING CPU shall return `ST_NO_ERROR` as a no-op. Impl: `cpu_exec_misc4e()` | UFR-EXE-007   | ✓ UC23        | UC23  |
| REQ-CPU-039 | TRAP #n shall invoke `cpu_raise_exception()` with vector address `CPU_VEC_TRAP(n)` (0x0080 + 4n). Impl: `cpu_exec_misc4e()` | UFR-EXE-007   | ✓ UC23        | UC23  |
| REQ-CPU-040 | `cpu_raise_exception()` shall: (1) save current SR; (2) if in user mode swap auAn[7]↔uiSSP and set CPU_SR_S; (3) push PC as long-word on supervisor stack; (4) push saved SR as word on supervisor stack; (5) read handler address from vector table and load into PC. On SSP underflow `eState = CPU_STATE_HALTED`. Impl: `cpu_raise_exception()` | UFR-EXE-007   | ✓ UC23        | UC23  |
| REQ-CPU-041 | LINK An,#disp shall push An as a long-word on the supervisor stack, copy SP to An, then add the signed word displacement to SP. Impl: `cpu_exec_misc4e()` | UFR-EXE-007   | ✓ UC23        | UC23  |
| REQ-CPU-042 | UNLK An shall copy An to SP, then pop the long-word at the new SP into An. Impl: `cpu_exec_misc4e()` | UFR-EXE-007   | ✓ UC23        | UC23  |
| REQ-CPU-043 | DBcc (group 0x5, size=3, mode=1) shall decrement Dn.W; if the condition is false AND Dn.W ≠ −1 then branch by the signed word displacement (base = address of extension word); fall-through when the condition is true or the counter reaches −1. Impl: `cpu_exec_group5()` | UFR-EXE-007   | ✓ UC23        | UC23  |
| REQ-CPU-044 | Scc (group 0x5, size=3, mode≠1) shall write 0xFF to the destination byte EA if the 68000 condition is true, 0x00 if false; SR flags shall not be modified. Impl: `cpu_exec_group5()` | UFR-EXE-007   | ✓ UC23        | UC23  |
| REQ-CPU-045 | MOVEM opcode space (0x4880/0x48C0/0x4C80/0x4CC0) shall be dispatched after the EXT check (same upper byte) to avoid false matches on mode=0 EA. Impl: `cpu_exec_misc4()`, `cpu_exec_movem()` | UFR-EXE-007   | ✓ UC23-bis    | UC23-bis |
| REQ-CPU-046 | MOVEM.L regs,-(An) shall use the reversed register mask (bit 0=A7…bit 7=A0, bit 8=D7…bit 15=D0), pre-decrement An for each set bit, and write the pre-snapshotted register value. Impl: `cpu_exec_movem()` | UFR-EXE-007   | ✓ UC23-bis    | UC23-bis |
| REQ-CPU-047 | MOVEM.L (An)+,regs shall use the standard register mask (bit 0=D0…bit 7=D7, bit 8=A0…bit 15=A7), post-increment An for each set bit. Impl: `cpu_exec_movem()` | UFR-EXE-007   | ✓ UC23-bis    | UC23-bis |
| REQ-CPU-048 | MOVEM to/from control EA (not pre-decrement or post-increment) shall compute the EA address once then advance sequentially by iStep per register. Impl: `cpu_exec_movem()` | UFR-EXE-007   | ✓ UC23-bis    | UC23-bis |
| REQ-CPU-049 | MOVEM.W loads shall sign-extend each 16-bit memory value to 32 bits before storing in the destination register. Impl: `cpu_exec_movem()` | UFR-EXE-007   | ✓ UC23-bis    | UC23-bis |
| REQ-CPU-050 | ADDA.W (iDir=0, iSzCode=3 in group D) shall read a 16-bit source EA, sign-extend it to 32 bits, and add to An without modifying SR. SUBA.W (iDir=0, iSzCode=3 in group 9) shall do the same but subtract. Impl: `cpu_exec_groupD()`, `cpu_exec_group9()` | UFR-EXE-007   | ✓ UC23-bis    | UC23-bis |

### 2.5 GUI Framework — `gui.h` / `gui.c` / `win_gui.c`

> Design ref: CLAUDE.md §5 R4, §6.3; gui_backend.h (internal interface)

| ID           | Software Requirement                                                                                          | Parent UFR   | Status   | UC     |
|--------------|---------------------------------------------------------------------------------------------------------------|--------------|----------|--------|
| REQ-GUI-001  | `gui_init()` shall register the Win32 WNDCLASS "ST4EverView" (or open X11 display on Linux).                 | UFR-GUI-001  | ✓ UC3.1  | UC3.1  |
| REQ-GUI-002  | `gui_init()` called when already initialised shall return `ST_NO_ERROR` (idempotent).                         | UFR-GUI-001  | ✓ UC3.1  | UC3.1  |
| REQ-GUI-003  | `gui_open_window(NULL, *)` and `gui_open_window(*, NULL)` shall return `ST_ERROR`.                            | UFR-GUI-001  | ✓ UC3.1  | UC3.1  |
| REQ-GUI-004  | `gui_open_window()` shall spawn a dedicated thread and return only after the HWND is live.                    | UFR-GUI-001  | ✓ UC3.1  | UC3.1  |
| REQ-GUI-005  | `gui_close_window(NULL)` shall return `ST_ERROR`.                                                             | UFR-GUI-001  | ✓ UC3.1  | UC3.1  |
| REQ-GUI-006  | `gui_close_window()` shall post WM_CLOSE and join the window thread before returning.                         | UFR-GUI-001  | ✓ UC3.1  | UC3.1  |
| REQ-GUI-007  | `gui_shutdown()` without prior `gui_init()` shall return `ST_NO_ERROR` (safe no-op).                         | UFR-GUI-001  | ✓ UC3.1  | UC3.1  |
| REQ-GUI-008  | `gui_shutdown()` shall close all open windows before releasing platform resources.                            | UFR-GUI-001  | ✓ UC3.1  | UC3.1  |
| REQ-GUI-009  | `gui_msg_create(NULL, *)` shall return `ST_ERROR`.                                                            | UFR-GUI-002  | ✓ UC3.1  | UC3.1  |
| REQ-GUI-010  | `gui_msg_create(*, 0)` shall return `ST_ERROR` (zero capacity rejected).                                      | UFR-GUI-002  | ✓ UC3.1  | UC3.1  |
| REQ-GUI-011  | `gui_msg_post()` shall preserve events in strict FIFO order.                                                  | UFR-GUI-002  | ✓ UC3.1  | UC3.1  |
| REQ-GUI-012  | `gui_msg_post()` to a full queue shall return `ST_ERROR` without blocking.                                    | UFR-GUI-002  | ✓ UC3.1  | UC3.1  |
| REQ-GUI-013  | `gui_msg_get(bBlock=ST_FALSE)` on an empty queue shall return `ST_ERROR` immediately.                         | UFR-GUI-002  | ✓ UC3.1  | UC3.1  |
| REQ-GUI-014  | `gui_msg_destroy()` shall free all resources and set the handle to NULL.                                      | UFR-GUI-002  | ✓ UC3.1  | UC3.1  |
| REQ-GUI-015  | The WndProc shall translate WM_PAINT / WM_KEYDOWN / WM_CHAR / WM_MOUSE* / WM_MOUSEWHEEL / WM_SIZE → gui_event_t. | UFR-GUI-003 | ✓ UC3.1 | UC3.1 |
| REQ-GUI-016  | The renderer shall use Direct2D / DirectWrite (Windows) or X11/XRender (Linux).                              | UFR-GUI-005  | ✓ UC3.2   | UC3.2 |
| REQ-GUI-017  | `gui_set_title(NULL, *)` and `gui_set_title(*, NULL)` shall return `ST_ERROR`.                               | UFR-GUI-006  | ✓ UC3.3   | UC3.3 |
| REQ-GUI-018  | `gui_set_title(hWnd, szTitle)` shall update the OS window title bar via the platform backend.                | UFR-GUI-006  | ✓ UC3.3   | UC3.3 |
| REQ-GUI-019  | `gui_request_close(NULL)` shall return `ST_ERROR`.                                                           | UFR-GUI-001  | ✓ UC4.1   | UC4.1 |
| REQ-GUI-020  | `gui_request_close(hWnd)` shall post `WM_CLOSE` asynchronously without joining the window thread; `gui_close_window()` shall handle the join correctly even if the window was already destroyed by a prior close request. | UFR-GUI-001 | ✓ UC4.1 | UC4.1 |
| REQ-GUI-021  | The Win32 window thread shall call `SetForegroundWindow()` and `SetFocus()` after `ShowWindow()` so the new view receives keyboard input immediately. | UFR-GUI-007 | ✓ UC4.1 | UC4.1 |
| REQ-GUI-022  | `gui_event_t.uData.tKey.uiMods` shall carry modifier bitmask flags: `GUI_MOD_CTRL=0x01`, `GUI_MOD_SHIFT=0x02`, `GUI_MOD_ALT=0x04`; the three flags shall be distinct and non-overlapping. | UFR-GUI-007 | ✓ UC8 | UC8 |
| REQ-GUI-023  | `WM_KEYDOWN` shall set `uiMods` from `GetKeyState(VK_CONTROL/SHIFT/MENU)` on all navigation events; existing views that ignore `uiMods` shall behave identically (field initialised to 0 by `memset`). | UFR-GUI-007 | ✓ UC8 | UC8 |
| REQ-GUI-024  | `WM_CHAR` control codes 1–26 shall be forwarded as `GUI_KEY_PRINTABLE+'A'..'Z'` with `uiMods=GUI_MOD_CTRL`, enabling views to dispatch CTRL+letter actions without separate VK handling. | UFR-GUI-007 | ✓ UC8 | UC8 |
| REQ-GUI-025  | `gui_clipboard_set_text(NULL)` shall return `ST_ERROR`. `gui_clipboard_set_text(szText)` shall place a NUL-terminated copy of `szText` on the system clipboard. | UFR-GUI-007 | ✓ UC8 | UC8 |
| REQ-GUI-026  | `gui_clipboard_get_text(NULL, N)` and `gui_clipboard_get_text(buf, 0)` shall return `ST_ERROR`; `szBuf` shall always be NUL-terminated on return (empty string on failure). | UFR-GUI-007 | ✓ UC8 | UC8 |
| REQ-GUI-027  | On Windows, `gui_clipboard_set_text` + `gui_clipboard_get_text` shall perform a correct round-trip. On Linux, both shall be stubs returning `ST_ERROR` (TODO UC8-Linux). | UFR-GUI-007 | ✓ UC8 | UC8 |

### 2.7 2D Renderer — `renderer.h` / `renderer.c` / `win_D2D.c`

> Design ref: CLAUDE.md §5 R1; Direct2D COM pure C (COBJMACROS + INITGUID required)

| ID           | Software Requirement                                                                                           | Parent UFR   | Status   | UC     |
|--------------|----------------------------------------------------------------------------------------------------------------|--------------|----------|--------|
| REQ-RND-001  | `renderer_create(NULL, *)` or `renderer_create(*, NULL)` shall return `ST_ERROR`.                             | UFR-GUI-005  | ✓ UC3.2  | UC3.2  |
| REQ-RND-002  | `renderer_create()` shall allocate a D2D render target bound to the window HWND and return `ST_NO_ERROR`.     | UFR-GUI-005  | ✓ UC3.2  | UC3.2  |
| REQ-RND-003  | `renderer_begin_draw(NULL)` and `renderer_end_draw(NULL)` shall return `ST_ERROR`.                            | UFR-GUI-005  | ✓ UC3.2  | UC3.2  |
| REQ-RND-004  | All draw primitives (`fill_rect`, `draw_rect`, `draw_line`, `draw_text`, `draw_bitmap`) shall return `ST_ERROR` when renderer handle is NULL. | UFR-GUI-005 | ✓ UC3.2 | UC3.2 |
| REQ-RND-005  | `renderer_resize()` shall recreate the HwndRenderTarget to match the new window dimensions.                   | UFR-GUI-005  | ✓ UC3.2  | UC3.2  |
| REQ-RND-006  | `renderer_destroy(NULL)` shall be a safe no-op; a valid handle shall release all COM resources.               | UFR-GUI-005  | ✓ UC3.2  | UC3.2  |
| REQ-RND-007  | `renderer_get_font_metrics()` shall return the monospace cell width and height in pixels.                     | UFR-GUI-005  | ✓ UC3.2  | UC3.2  |

---

### 2.8 Directory View — `dir.h` / `dir.c`

> Design ref: CLAUDE.md §1.1.3, §5 R18, §6.5

| ID           | Software Requirement                                                                                           | Parent UFR   | Status   | UC     |
|--------------|----------------------------------------------------------------------------------------------------------------|--------------|----------|--------|
| REQ-DIR-001  | `dir_open(path, NULL, *)` or `dir_open(path, *, NULL)` shall return `ST_ERROR`.                               | UFR-DIR-001  | ✓ UC3.3  | UC3.3  |
| REQ-DIR-002  | `dir_open(NULL path, ptCtx, pptView)` shall resolve to the current working directory (non-fatal fallback).    | UFR-DIR-001  | ✓ UC3.3  | UC3.3  |
| REQ-DIR-003  | `dir_open(non-existent path, …)` shall return `ST_NO_ERROR` with an empty tree (`iFlatCount == 0`).          | UFR-DIR-001  | ✓ UC3.3  | UC3.3  |
| REQ-DIR-004  | After `dir_open()`, `ptView->ptRoot != NULL` and `szRootPath` shall be non-empty.                             | UFR-DIR-001  | ✓ UC3.3  | UC3.3  |
| REQ-DIR-005  | `dir_open()` shall scan only the root's immediate children; sub-directories are loaded lazily at first expand.| UFR-DIR-001  | ✓ UC3.3  | UC3.3  |
| REQ-DIR-006  | `dir_close(NULL)` shall return `ST_ERROR`; `dir_close(&NULL)` shall return `ST_NO_ERROR` (idempotent).       | UFR-DIR-001  | ✓ UC3.3  | UC3.3  |
| REQ-DIR-007  | After `dir_close()`, the window thread shall be joined and `*pptView` shall be set to NULL.                   | UFR-DIR-001  | ✓ UC3.3  | UC3.3  |
| REQ-DIR-008  | ENTER or left-click on a directory node shall toggle expand/collapse, loading children lazily on first expand.| UFR-DIR-003  | ✓ UC3.3  | UC3.3  |
| REQ-DIR-009  | The `..` row shall navigate to the parent directory when activated.                                           | UFR-DIR-004  | ✓ UC3.3  | UC3.3  |
| REQ-DIR-010  | Activating a file (ENTER/SPACE) shall write its full path to `ptLineCtx->szSelected`.                        | UFR-DIR-002  | ✓ UC3.3  | UC3.3  |
| REQ-DIR-011  | The window title shall be updated to `"ST4Ever - Dir: <path>"` at open and on each navigation.               | UFR-GUI-006  | ✓ UC3.3  | UC3.3  |
| REQ-DIR-012  | Arrow keys (↑↓ PgUp/PgDn Home End) shall move selection and guarantee it remains visible (scroll-to-sel).    | UFR-DIR-001  | ✓ UC3.3  | UC3.3  |
| REQ-DIR-013  | Mouse wheel scroll shall update `iScrollOffset` clamped to `[0, max(0, iFlatCount+1 − iVisRows)]`.           | UFR-DIR-001  | ✓ UC3.3  | UC3.3  |
| REQ-CON-011  | `line_run()` shall dispatch `dir` / `d` / CTRL+D to `line_cmd_dir()`.                                        | UFR-CON-040  | ✓ UC3.3  | UC3.3  |
| REQ-DIR-014  | `dir_open()` shall accept a `bShowHidden` boolean parameter; when `ST_FALSE`, directory entries whose name starts with `.` shall be excluded from the scan; `.` and `..` pseudo-entries are always excluded. | UFR-DIR-007 | ✓ UC4.1 | UC4.1 |
| REQ-DIR-015  | `line_cmd_dir()` shall parse a `-a` flag (in any position among arguments) and pass `bShowHidden=ST_TRUE` to `dir_open()`. | UFR-DIR-007 | ✓ UC4.1 | UC4.1 |
| REQ-DIR-016  | With `bShowHidden=ST_FALSE`, `iFlatCount` shall reflect only non-hidden entries; with `bShowHidden=ST_TRUE`, all non-pseudo entries shall be counted. Both calls shall succeed with `ST_NO_ERROR`. | UFR-DIR-007 | ✓ UC4.1 | UC4.1 |
| REQ-DIR-017  | ESC key in `dir_handle_key()` shall call `gui_request_close(hWnd)` (non-blocking); the window thread may continue until the OS destroys the window. | UFR-DIR-008 | ✓ UC4.1 | UC4.1 |
| REQ-DIR-018  | LEFT arrow on an expanded directory node shall collapse it and rebuild the flat list; on a collapsed directory or a file: no-op. RIGHT arrow on a collapsed directory shall lazy-load children if needed, expand it, and rebuild the flat list; on an expanded directory or a file: no-op. | UFR-DIR-009 | ✓ UC4.1 | UC4.1 |
| REQ-DIR-019  | SPACE on `iSelectedFlat >= 0` shall write the node's full path to `ptLineCtx->szSelected` without modifying expand/collapse state; SPACE on the `..` row (`iSelectedFlat == -1`) shall be a no-op. | UFR-DIR-010 | ✓ UC4.1 | UC4.1 |
| REQ-DIR-020  | After `ShowWindow()`, the Win32 window thread shall call `SetForegroundWindow()` and `SetFocus()` so the view receives keyboard input immediately. | UFR-GUI-007 | ✓ UC4.1 | UC4.1 |
| REQ-DIR-021  | In `dir_handle_key()`, the `H`/`h` printable key shall toggle `ptView->bShowHidden`, call `dir_node_reload_children(ptRoot, bShowHidden)`, rebuild the flat list, and reset `iSelectedFlat = -2` and `iScrollOffset = 0`. (P21) | UFR-DIR-011 | ✓ UC5 | UC5 |
| REQ-DIR-023  | When a file node is committed via ENTER (`dir_activate_sel()`) or SPACE, `dir_view_t.szLastSelected` shall be updated with the node's full path; `dir_render()` shall draw `g_dir_clrLastSel` (dark green) on the matching row before the nav-highlight; directories and the `..` row shall never set `szLastSelected`; an empty `szLastSelected` means no green indicator. (P11) | UFR-DIR-013 | ✓ UC7 | UC7 |
| REQ-DIR-024  | `dir_open()` shall seed `aszNavHistory[0]` with the initial root path; `iNavHistHead = 0`, `iNavHistCount = 1`. On each navigation that changes the root path (navigate-up or explicit navigate), `dir_nav_history_push()` shall append the new path before calling `dir_navigate_to()`. `dir_navigate_to()` shall not push by itself. | UFR-DIR-014 | ✓ UC18.2 | UC18.2 |
| REQ-DIR-025  | ALT+LEFT in `dir_handle_key()` (detected via `uiMods & GUI_MOD_ALT`): if `iNavHistHead > 0`, decrement `iNavHistHead` and call `dir_navigate_to(aszNavHistory[iNavHistHead])`. ALT+RIGHT: if `iNavHistHead < iNavHistCount - 1`, increment `iNavHistHead` and call `dir_navigate_to(...)`. At the boundary: no-op. | UFR-DIR-014 | ✓ UC18.2 | UC18.2 |
| REQ-DIR-026  | CTRL+SPACE in `dir_handle_key()` (detected via `uiMods & GUI_MOD_CTRL`): if the focused entry is a file (not a directory, not `..`), call `dir_toggle_multi_sel(ptView, szPath)` and redraw. `dir_toggle_multi_sel()` adds the path if not present and `iMultiSelCount < DIR_MULTI_SEL_MAX`; removes it with shift-down if already present. Directories are never added to the multi-sel set. | UFR-DIR-015 | ✓ UC18.2 | UC18.2 |
| REQ-DIR-027  | `dir_render()` shall draw a purple layer (`g_dir_clrMultiSel`) on each file row whose path is in `aszMultiSel[]`, between the green P11 layer and the blue cursor layer. `dir_open()` shall initialise `iMultiSelCount = 0`. | UFR-DIR-015 | ✓ UC18.2 | UC18.2 |
| REQ-DIR-028  | **Exclusive selection (P60 UC24G):** when CTRL+SPACE activates multi-selection and `szLastSelected` is non-empty, `szLastSelected` shall be cleared and `line_set_selected()` called with `""` before toggling the multi-sel entry. Conversely, when plain SPACE activates single-selection and `iMultiSelCount > 0`, `aszMultiSel[]` and `iMultiSelCount` shall be zeroed before writing `szLastSelected`. The two modes are mutually exclusive at all times; `dir_render()` shall never simultaneously draw both green and purple backgrounds on the same row. | UFR-DIR-015 | ✓ UC24G | UC24G |
| REQ-DIR-022  | In `dir_handle_key()`, `GUI_KEY_F5` shall call `dir_refresh_tree()`, which: (1) collects all currently-expanded dir paths via DFS into a stack-local array (max 256); (2) reloads the root's direct children; (3) for each saved path, navigates the new tree component-by-component, loading children and setting `bExpanded=ST_TRUE` at each level; missing components (dir deleted) are silently ignored. The flat list is rebuilt and the existing selection is clamped to valid range. (P22) | UFR-DIR-012 | ✓ UC5 | UC5 |

---

### 2.9 Console Raw Input — `console.h` / `win_console.c` / `lx_console.c`

> Design ref: CLAUDE.md §5 R5, R21; UC4.2

| ID           | Software Requirement                                                                                          | Parent UFR              | Status   | UC     |
|--------------|---------------------------------------------------------------------------------------------------------------|-------------------------|----------|--------|
| REQ-RAW-001  | `console_set_raw()` on a pipe handle (mintty) shall return `ST_NO_ERROR` without changing any mode.          | UFR-CON-041..046        | ✓ UC4.2  | UC4.2  |
| REQ-RAW-002  | `console_set_raw()` on a Win32 console handle (cmd.exe) shall remove ENABLE_PROCESSED/LINE/ECHO_INPUT.       | UFR-CON-041..046        | ✓ UC4.2  | UC4.2  |
| REQ-RAW-003  | `console_set_raw()` on non-TTY stdin shall return `ST_ERROR`.                                                 | UFR-CON-001             | ✓ UC4.2  | UC4.2  |
| REQ-RAW-004  | `console_set_raw()` shall be idempotent: a second call shall return `ST_NO_ERROR` (no-op).                    | UFR-CON-041..046        | ✓ UC4.2  | UC4.2  |
| REQ-RAW-005  | `console_restore()` shall be idempotent: calling without prior `set_raw` shall return `ST_NO_ERROR`.          | UFR-CON-041..046        | ✓ UC4.2  | UC4.2  |
| REQ-RAW-006  | `console_restore()` shall restore the original Win32 console mode (cmd.exe path only).                        | UFR-CON-041..046        | ✓ UC4.2  | UC4.2  |
| REQ-RAW-007  | `console_read_key(NULL)` shall return `ST_ERROR`.                                                             | UFR-CON-041..046        | ✓ UC4.2  | UC4.2  |
| REQ-RAW-008  | `console_read_key()` without active raw mode shall return `ST_ERROR` and set `*piKey = CON_KEY_EOF`.          | UFR-CON-041..046        | ✓ UC4.2  | UC4.2  |
| REQ-RAW-009  | Byte value `0x7F` shall be decoded as `CON_KEY_BACKSPACE` (mintty pipe path).                                 | UFR-CON-043             | ✓ UC4.2  | UC4.2  |
| REQ-RAW-010  | VT100 sequences `\033[A..D`, `\033[H`, `\033[F` shall decode to UP/DOWN/RIGHT/LEFT/HOME/END.                  | UFR-CON-041, UFR-CON-008| ✓ UC4.2  | UC4.2  |
| REQ-RAW-011  | VT100 sequences `\033[3~`, `\033[5~`, `\033[6~` shall decode to DELETE, PAGE_UP, PAGE_DOWN.                   | UFR-CON-043             | ✓ UC4.2  | UC4.2  |
| REQ-RAW-012  | Bare ESC (no continuation within 50 ms) shall decode to `CON_KEY_ESC`.                                       | UFR-CON-044             | ✓ UC4.2  | UC4.2  |
| REQ-RAW-013  | Win32 VK_BACK shall decode to `CON_KEY_BACKSPACE`; VK_DELETE to `CON_KEY_DELETE` (cmd.exe path).             | UFR-CON-043             | ✓ UC4.2  | UC4.2  |
| REQ-RAW-014  | stdin EOF or ReadFile failure shall return `ST_ERROR` with `*piKey = CON_KEY_EOF`.                            | UFR-CON-003             | ✓ UC4.2  | UC4.2  |

---

### 2.10 File System Abstraction — `file.h` / `file.c`

> Design ref: CLAUDE.md §6.11; CRT fopen/fread/fwrite + POSIX opendir/readdir/stat

| ID           | Software Requirement                                                                                                                         | Parent UFR  | Status   | UC   |
|--------------|----------------------------------------------------------------------------------------------------------------------------------------------|-------------|----------|------|
| REQ-FIL-001  | `file_stat(NULL, *)` and `file_stat(*, NULL)` shall return `ST_ERROR`.                                                                      | UFR-FIL-001 | ✓ UC6    | UC6  |
| REQ-FIL-002  | `file_stat()` on a non-existent path shall return `ST_NO_ERROR` with `ptStat->bExists == ST_FALSE`; no LOG_ERROR shall be emitted.          | UFR-FIL-001 | ✓ UC6    | UC6  |
| REQ-FIL-003  | `file_stat()` on an existing file shall fill `bExists=TRUE`, `bIsDir=FALSE`, `uiSize` (bytes), and `szExt` (lowercase extension without the dot, or `""` if none). On a directory: `bIsDir=TRUE`, `uiSize=0`. | UFR-FIL-001 | ✓ UC6 | UC6 |
| REQ-FIL-004  | `file_open(NULL, *, *)` and `file_open(*, *, NULL)` shall return `ST_ERROR`.                                                                | UFR-FIL-002 | ✓ UC6    | UC6  |
| REQ-FIL-005  | `file_open()` with `FILE_MODE_READ` on a non-existent path shall return `ST_ERROR` and LOG_ERROR.                                           | UFR-FIL-002 | ✓ UC6    | UC6  |
| REQ-FIL-006  | `file_open()` with `FILE_MODE_WRITE` shall create the file or truncate it; `FILE_MODE_APPEND` shall create or open for appending.           | UFR-FIL-002 | ✓ UC6    | UC6  |
| REQ-FIL-007  | `file_read(NULL, *, *, *)`, `file_read(*, NULL, *, *)`, and `file_read(*, *, *, NULL)` shall return `ST_ERROR`.                            | UFR-FIL-003 | ✓ UC6    | UC6  |
| REQ-FIL-008  | `file_read()` with `uiLen == 0` shall return `ST_NO_ERROR` with `*puiRead == 0`.                                                            | UFR-FIL-003 | ✓ UC6    | UC6  |
| REQ-FIL-009  | `file_read()` at end-of-file shall return `ST_NO_ERROR` with `*puiRead == 0`; a partial read (short of `uiLen` without `ferror`) is also `ST_NO_ERROR`. | UFR-FIL-003 | ✓ UC6 | UC6 |
| REQ-FIL-010  | `file_read()` with `ferror()` set shall return `ST_ERROR`.                                                                                  | UFR-FIL-003 | ✓ UC6    | UC6  |
| REQ-FIL-011  | `file_write(NULL, *, *)` and `file_write(*, NULL, *)` shall return `ST_ERROR`; `file_write(*, *, 0)` shall return `ST_ERROR`.              | UFR-FIL-004 | ✓ UC6    | UC6  |
| REQ-FIL-012  | `file_write()` with a short write (fwrite returns < uiLen) shall return `ST_ERROR`.                                                        | UFR-FIL-004 | ✓ UC6    | UC6  |
| REQ-FIL-013  | `file_close(NULL)` shall return `ST_ERROR`; `file_close(&NULL)` shall return `ST_NO_ERROR` (idempotent safe no-op).                        | UFR-FIL-005 | ✓ UC6    | UC6  |
| REQ-FIL-014  | `file_close()` shall call `fclose()`, `free()` the handle, and set `*pptFile = NULL` before returning.                                     | UFR-FIL-005 | ✓ UC6    | UC6  |
| REQ-FIL-015  | `file_mkdir(NULL)` shall return `ST_ERROR`.                                                                                                 | UFR-FIL-006 | ✓ UC6    | UC6  |
| REQ-FIL-016  | `file_mkdir()` on an already-existing directory shall return `ST_NO_ERROR` (EEXIST silently accepted).                                      | UFR-FIL-006 | ✓ UC6    | UC6  |
| REQ-FIL-017  | `file_list_dir(NULL, *, *, *)` and `file_list_dir(*, *, NULL, *)` shall return `ST_ERROR`.                                                 | UFR-FIL-007 | ✓ UC6    | UC6  |
| REQ-FIL-018  | `file_list_dir()` on a path that cannot be opened with `opendir()` shall return `ST_ERROR`.                                                 | UFR-FIL-007 | ✓ UC6    | UC6  |
| REQ-FIL-019  | `file_list_dir()` shall never pass `.` or `..` to the callback.                                                                             | UFR-FIL-007 | ✓ UC6    | UC6  |
| REQ-FIL-020  | When `bShowHidden == ST_FALSE`, `file_list_dir()` shall exclude entries whose name starts with `.`.                                          | UFR-FIL-007 | ✓ UC6    | UC6  |
| REQ-FIL-021  | The callback shall receive: `szFull` (full path = `szDir/szName`), `szName` (entry name only), and `ptStat` (pre-filled via `file_stat()`). | UFR-FIL-007 | ✓ UC6    | UC6  |
| REQ-FIL-022  | The `file_t` handle type shall be opaque: defined only in `file.c`; callers must not access the underlying `FILE *` directly.               | UFR-FIL-002 | ✓ UC6    | UC6  |
| REQ-FIL-023  | `file_open()` with an out-of-range `file_mode_t` value (not READ/WRITE/APPEND) shall return `ST_ERROR` without touching the filesystem.     | UFR-FIL-002 | ✓ UC6/UC31 | UC6/UC31 |
| REQ-FIL-024  | `file_mkdir()` shall return `ST_ERROR` when the backend reports a failure other than `EEXIST` (e.g. the parent directory does not exist).   | UFR-FIL-006 | ✓ UC6/UC31 | UC6/UC31 |

### 2.11 Load Command — `load.h` / `load.c`

> Design ref: CLAUDE.md §1.1.4, §6.12; depends on `file.h` (UC6) and `ST.h` (UC1)

| ID           | Software Requirement                                                                                                                               | Parent UFR  | Status   | UC   |
|--------------|----------------------------------------------------------------------------------------------------------------------------------------------------|-------------|----------|------|
| REQ-LOD-001  | `load_init(NULL)` shall return `ST_ERROR`; `load_init(ptMachine)` shall store the machine pointer and reset state to bLoaded=FALSE, eType=NONE.   | UFR-LOD-001 | ✓ UC7    | UC7  |
| REQ-LOD-002  | `load_get_state()` shall always return a non-NULL pointer to the internal `load_state_t`; it is valid for the program lifetime.                    | UFR-LOD-001 | ✓ UC7    | UC7  |
| REQ-LOD-003  | `load_file(NULL)` shall return `ST_ERROR`; calling `load_file()` before `load_init()` shall return `ST_ERROR`.                                    | UFR-LOD-001 | ✓ UC7    | UC7  |
| REQ-LOD-004  | `load_file()` on a non-existent path shall return `ST_ERROR` with `LOG_ERROR`.                                                                    | UFR-LOD-002 | ✓ UC7    | UC7  |
| REQ-LOD-005  | `load_file()` on any file that is not a directory, not a disk image, and not a PRG-type extension shall copy the content verbatim to `aRam[ST_LOAD_BASE..]` and set `eType = LOAD_TYPE_BINARY`. | UFR-LOD-003 | ✓ UC7 | UC7 |
| REQ-LOD-006  | After a successful `load_file()`, the state shall reflect `bLoaded=TRUE`, the actual file path in `szPath`, `uiLoadAddr = ST_LOAD_BASE`, and `uiSize` equal to the number of bytes loaded into RAM. | UFR-LOD-003 | ✓ UC7 | UC7 |
| REQ-LOD-007  | `load_file()` on a `.prg`/`.ttp`/`.tos` path shall read the 28-byte PRG header, validate the `0x601A` magic, read `uiTextSize + uiDataSize` bytes at `ST_LOAD_BASE`, and set `eType = LOAD_TYPE_PRG`. | UFR-LOD-004 | ✓ UC7 | UC7 |
| REQ-LOD-008  | A PRG file whose first two bytes differ from `0x601A` shall cause `load_file()` to return `ST_ERROR` with `LOG_ERROR`; the previous load state shall not be modified. | UFR-LOD-004 | ✓ UC7 | UC7 |
| REQ-LOD-009  | A new successful `load_file()` call shall replace the entire previous load state atomically.                                                       | UFR-LOD-001 | ✓ UC7    | UC7  |
| REQ-LOD-010  | `load_file()` on a directory shall return `ST_ERROR` with `LOG_ERROR` ("use mount").                                                              | UFR-LOD-002 | ✓ UC7    | UC7  |
| REQ-LOD-011  | `load_file()` on a path whose lowercase extension is `st`, `msa`, or `stx` shall return `ST_ERROR` with `LOG_ERROR` ("use mount").                | UFR-LOD-002 | ✓ UC7    | UC7  |
| REQ-LOD-012  | `load_file()` on a file whose size exceeds `ST_LOAD_MAX_SIZE` (= `ST_RAM_SIZE − 0x0800`) shall return `ST_ERROR`.                                | UFR-LOD-003 | ✓ UC7    | UC7  |
| REQ-LOD-013  | `load_shutdown()` shall set the machine pointer to NULL and reset state to bLoaded=FALSE; calling it when already shut down shall return `ST_NO_ERROR` (idempotent). | UFR-LOD-001 | ✓ UC7 | UC7 |
| REQ-LOD-014  | `line_cmd_load()` shall call `file_stat()` before `load_file()` to produce user-friendly console messages for directory/image rejection; on success it shall print the load address and byte count; `line_update_console_title()` shall be called after success. | UFR-LOD-001..005 | ✓ UC7 | UC7 |
| REQ-LOD-015  | `load_do_prg()` shall read the 28-byte PRG header fields in big-endian order: `uiTextSize` at offset 2, `uiDataSize` at offset 6, `uiBssSize` at offset 10, `uiSymSize` at offset 14, `uiAbsFlag` at offset 26. | UFR-LOD-004 | ✓ UC15 | UC15 |
| REQ-LOD-016  | After loading `.text`+`.data`, `load_do_prg()` shall skip `uiSymSize` bytes via `load_skip_bytes()` to position the file cursor at the start of the fixup table. | UFR-LOD-004 | ✓ UC15 | UC15 |
| REQ-LOD-017  | When `uiAbsFlag == 0`, `load_do_prg()` shall call `load_apply_fixups()`; when `uiAbsFlag != 0`, fixup processing shall be skipped and `uiFixupCount` shall remain 0. | UFR-LOD-007, UFR-LOD-008 | ✓ UC15 | UC15 |
| REQ-LOD-018  | `load_do_prg()` shall zero `uiBssSize` bytes in ST RAM at `ST_LOAD_BASE + uiTextSize + uiDataSize` if `uiBssSize > 0`, regardless of prior RAM content. | UFR-LOD-006 | ✓ UC15 | UC15 |
| REQ-LOD-019  | `load_state_t` for a PRG load shall expose `uiTextSize`, `uiDataSize`, `uiBssSize` (values from the header, 0 for LOAD_TYPE_BINARY) and `uiFixupCount` (number of fixups applied, 0 for abs or no-fixup). `uiSize` shall equal `uiTextSize + uiDataSize + uiBssSize`. | UFR-LOD-004, UFR-LOD-006 | ✓ UC15 | UC15 |
| REQ-LOD-020  | `load_apply_fixups()` shall read the first 4-byte big-endian offset; a value of 0 shall mean "no fixups" and return immediately with ST_NO_ERROR. For each subsequent fixup: validate `uiOffset + 4 <= uiContentSize` (else ST_ERROR), read the longword from `aRam[ST_LOAD_BASE + uiOffset]`, add `ST_LOAD_BASE`, write back big-endian, increment `*puiCount`, read next byte: `0x00`=end, `0x01`=advance 254, else advance N. | UFR-LOD-007 | ✓ UC15 | UC15 |
| REQ-LOD-021  | A fixup offset that causes `uiOffset + 4 > uiContentSize` shall cause `load_apply_fixups()` to return `ST_ERROR` with `LOG_ERROR`; the previously-loaded state shall not be modified (state update in `load_do_prg()` happens only after successful fixup application). | UFR-LOD-007 | ✓ UC15 | UC15 |
| REQ-LOD-022  | EOF during fixup table traversal without an explicit `0x00` terminator shall be treated as end-of-list (break); `uiFixupCount` reflects the fixups actually applied before EOF. | UFR-LOD-007 | ✓ UC15 | UC15 |

---

### 2.12 Text Editor — `edit_txt.h` / `edit_txt.c`

> Design ref: CLAUDE.md §1.1.5, §6.13; depends on `file.h` (UC6), `gui.h` (UC3.1), `renderer.h` (UC3.2)

| ID           | Software Requirement                                                                                                                                | Parent UFR  | Status   | UC   |
|--------------|----------------------------------------------------------------------------------------------------------------------------------------------------|-------------|----------|------|
| REQ-EDT-001  | `edit_txt_open(NULL, *, *)`, `(*, NULL, *)`, `(*, *, NULL)` shall return `ST_ERROR` without modifying `*pptView`. | UFR-EDT-001 | ✓ UC8 | UC8 |
| REQ-EDT-002  | `edit_txt_open()` on a non-existent file shall return `ST_ERROR` and leave `*pptView == NULL`. | UFR-EDT-001 | ✓ UC8 | UC8 |
| REQ-EDT-003  | An empty (zero-byte) file shall load as `iLineCount == 1` with one empty string; the line buffer shall never be empty after a successful open. | UFR-EDT-001 | ✓ UC8 | UC8 |
| REQ-EDT-004  | File content shall be split on `\n`; `\r\n` sequences shall be normalised by stripping `\r`; lines longer than `EDIT_TXT_MAX_LINE_LEN − 1` bytes shall be truncated silently. | UFR-EDT-001 | ✓ UC8 | UC8 |
| REQ-EDT-005  | Tab characters shall expand to the next `EDIT_TXT_TAB_WIDTH` (4) display column stop; non-tab characters shall map 1:1 from byte offset to display column. | UFR-EDT-002 | ✓ UC8 | UC8 |
| REQ-EDT-006  | `etxt_byte_col_from_disp(szLine, etxt_display_len(szLine, iByteCol))` shall return `iByteCol` for all valid byte positions (round-trip invariant). | UFR-EDT-002 | ✓ UC8 | UC8 |
| REQ-EDT-007  | `line_cmd_edit()` on an extension in `{prg, ttp, tos, st, msa, stx}` shall display a stub message and return `ST_NO_ERROR` without opening a window (hex editor deferred to UC9). | UFR-EDT-006 | ✓ UC8 | UC8 |
| REQ-EDT-008  | CTRL+Z shall restore the most recent undo snapshot; if no snapshot exists, CTRL+Z shall be a no-op. | UFR-EDT-004 | ✓ UC8 | UC8 |
| REQ-EDT-009  | The undo ring shall hold `EDIT_TXT_UNDO_LEVELS` (20) snapshots; when full, the oldest entry shall be silently overwritten. | UFR-EDT-004 | ✓ UC8 | UC8 |
| REQ-EDT-010  | Consecutive printable-character insertions shall be grouped into a single undo level; any navigation key (arrow, Home, End, PgUp/Dn) or structural operation (ENTER, Backspace, Delete, Tab, paste) shall break the current group and start a new one on the next insert. | UFR-EDT-004 | ✓ UC8 | UC8 |
| REQ-EDT-011  | CTRL+S shall write the file via `file_open(FILE_MODE_WRITE)`; after a successful save `bDirty` shall be `ST_FALSE` and the window title shall no longer contain `[*]`. | UFR-EDT-005 | ✓ UC8 | UC8 |
| REQ-EDT-012  | `gui_clipboard_set_text(NULL)` → `ST_ERROR`; `gui_clipboard_get_text(NULL, N)` and `(buf, 0)` → `ST_ERROR`; `szBuf` shall always be NUL-terminated on return (empty string on any failure). | UFR-EDT-003, UFR-GUI-007 | ✓ UC8 | UC8 |
| REQ-EDT-013  | `GUI_MOD_CTRL`, `GUI_MOD_SHIFT`, and `GUI_MOD_ALT` shall be distinct power-of-two bitmask values with no overlap; they shall be combinable by bitwise OR. | UFR-GUI-007 | ✓ UC8 | UC8 |
| REQ-EDT-014  | `etxt_load()` shall correctly handle both CRLF (`\r\n`) and LF-only (`\n`) files: every line break shall produce a separate entry in `aszLines[]`; the end-of-buffer sentinel (`\0`) shall be detected *before* overwriting the current byte, so that the LF→NUL substitution never prematurely terminates line parsing. (Refines REQ-EDT-004; fixes BUG-10.) | UFR-EDT-001 | ✓ UC8-bak | UC8 |
| REQ-EDT-015  | When `edit_txt_get_backup()` returns `ST_TRUE`, `edit_txt_open()` shall create `<szPath>_YYYYMMDD_HHMMSS.bak` before loading the file content; failure to create the backup shall log a warning and not prevent the open from succeeding. | UFR-EDT-007 | ✓ UC8-bak | UC8 |
| REQ-EDT-016  | On `GUI_EVT_CLOSE`, if `szBackupPath` is non-empty and the current file content is byte-for-byte identical to the backup, the backup file shall be deleted; if the contents differ, the backup shall be retained. | UFR-EDT-007 | ✓ UC8-bak | UC8 |
| REQ-EDT-017  | `edit_txt_set_backup(bEnabled)` shall set a module-level flag; `edit_txt_get_backup()` shall return the current value of that flag. The flag defaults to `ST_TRUE` at application startup. | UFR-EDT-007 | ✓ UC8-bak | UC8 |

### 2.13 Hex Editor — `edit_hex.h` / `edit_hex.c`

> Design ref: CLAUDE.md §1.1.5, §6.14, §6.15; depends on `file.h` (UC6), `gui.h` (UC3.1), `renderer.h` (UC3.2), `disassemble.h` (UC1 stub → UC11–14 real)

| ID           | Software Requirement                                                                                                                                | Parent UFR  | Status   | UC   |
|--------------|----------------------------------------------------------------------------------------------------------------------------------------------------|-------------|----------|------|
| REQ-HEX-001  | `edit_hex_open(NULL, *, *)`, `(*, NULL, *)`, `(*, *, NULL)` shall return `ST_ERROR` without modifying `*pptView`. | UFR-HEX-001 | ✓ UC9 | UC9 |
| REQ-HEX-002  | `edit_hex_open()` on a non-existent file shall return `ST_ERROR` and leave `*pptView == NULL`. | UFR-HEX-001 | ✓ UC9 | UC9 |
| REQ-HEX-003  | Layout constants shall be: `EDIT_HEX_BYTES_PER_ROW=16`, `EDIT_HEX_HEX_CHARS=49`, `EDIT_HEX_ADDR_CHARS=7`, `EDIT_HEX_MAX_SIZE=16 MB`. | UFR-HEX-002 | ✓ UC9 | UC9 |
| REQ-HEX-004  | The hex row builder shall place byte i (0≤i<8) at string offset `i*3` and byte i (8≤i<16) at offset `i*3+1`; bytes beyond `uiSize` shall be rendered as spaces. | UFR-HEX-002 | ✓ UC9 | UC9 |
| REQ-HEX-005  | Position 24 in the hex row string shall always be a space (gap between byte-group 0–7 and byte-group 8–15). | UFR-HEX-002 | ✓ UC9 | UC9 |
| REQ-HEX-006  | A partial last row (fewer than 16 bytes) shall pad the hex and ASCII columns with spaces for the missing positions. | UFR-HEX-002 | ✓ UC9 | UC9 |
| REQ-HEX-007  | `HEX_ZONE_HEX` and `HEX_ZONE_ASCII` shall be distinct enum values. | UFR-HEX-003 | ✓ UC9 | UC9 |
| REQ-HEX-008  | HEX zone: typing a valid hex digit (0–9/A–F/a–f) shall overwrite the current nibble and advance the cursor (high→low within a byte, then to the next byte's high nibble). | UFR-HEX-003 | ✓ UC9 | UC9 |
| REQ-HEX-009  | ASCII zone: typing a printable character (0x20–0x7E) shall overwrite the current byte and advance the cursor by one byte. | UFR-HEX-003 | ✓ UC9 | UC9 |
| REQ-HEX-010  | CTRL+S shall write the entire `pData` buffer to file via `file_open(FILE_MODE_WRITE)`; after a successful save `bDirty` shall be `ST_FALSE` and the window title shall no longer contain `[*]`. | UFR-HEX-004 | ✓ UC9 | UC9 |
| REQ-HEX-011  | Disasm panel constants shall be: `EDIT_HEX_DISASM_CACHE_LINES=512`, `EDIT_HEX_DISASM_PANEL_CHARS=48`, `EDIT_HEX_DISASM_SEP_CHARS=3`, `EDIT_HEX_DISASM_ADDR_CHARS=8`, `EDIT_HEX_DISASM_PREBUF_BYTES=512`. | UFR-HEX-005 | ✓ UC10 | UC10 |
| REQ-HEX-012  | `HEX_ZONE_DISASM` shall be a third distinct zone value (2) in `edit_hex_zone_t`; existing values `HEX_ZONE_HEX=0` and `HEX_ZONE_ASCII=1` shall be unchanged. | UFR-HEX-005 | ✓ UC10 | UC10 |
| REQ-HEX-013  | `disasm_range()` called on the file buffer with `uiAddr = uiStartByte` shall return instruction results whose `.uiAddr` fields form a monotonically increasing sequence matching the byte offsets consumed. | UFR-HEX-005 | ✓ UC10 | UC10 |
| REQ-HEX-014  | The disasm cache shall be rebuilt (via `ehex_disasm_cache_update()`) after any cursor movement in HEX or ASCII zone and after any byte edit. The cache window shall start at `max(0, uiCursor − PREBUF_BYTES) & ~1`. | UFR-HEX-005 | ✓ UC10 | UC10 |
| REQ-HEX-015  | Moving the cursor in the DISASM zone shall update `uiCursor` to the start byte of the selected instruction and call `ehex_scroll_to_cursor()` to keep the hex panel in sync. | UFR-HEX-005 | ✓ UC10 | UC10 |
| REQ-HEX-016  | Moving the cursor in HEX or ASCII zone shall call `ehex_disasm_find_cursor()` to update `iDisasmCursorIdx` and `ehex_disasm_scroll_to_cursor()` to keep the disasm panel in sync. | UFR-HEX-005 | ✓ UC10 | UC10 |
| REQ-HEX-017  | F2 shall toggle `bShowDisasm`; if the active zone is `HEX_ZONE_DISASM` when F2 is pressed, the zone shall revert to `HEX_ZONE_HEX`. | UFR-HEX-005 | ✓ UC10 | UC10 |
| REQ-HEX-018  | TAB shall cycle zones HEX → ASCII → DISASM (if `bShowDisasm`) → HEX; when `bShowDisasm` is FALSE TAB shall toggle between HEX and ASCII only. | UFR-HEX-005 | ✓ UC10 | UC10 |
| REQ-HEX-019  | Mouse scroll in `HEX_ZONE_DISASM` shall update `iDisasmScrollRow`; in any other zone it shall update `iScrollRow` (hex panel). Both shall be clamped to valid range. | UFR-HEX-005 | ✓ UC10 | UC10 |
| REQ-HEX-020  | `edit_hex_open()` shall allocate `atDisasmCache` heap and set `bShowDisasm=TRUE`; `edit_hex_close()` shall free it. If the allocation fails, `bShowDisasm` shall be `ST_FALSE` and the window shall still open. | UFR-HEX-005 | ✓ UC10 | UC10 |
| REQ-HEX-021  | `sector_type_name(eType)` shall return a non-NULL, non-empty static string for every value 0..(SECTOR_TYPE_COUNT-1); an out-of-range value shall return `"unknown"` without crash. (Used by hex editor tint table to guarantee no silent gap.) Impl: `sector_type_name()` | UFR-HEX-006 | ✓ UC24B | UC24B |
| REQ-HEX-022  | The sector count stored in `edit_hex_view_t.iSecCount` shall equal `floor(uiSize / SA_SECTOR_SIZE)`; a file smaller than one sector shall produce `iSecCount = 0`; a zero-size file shall also produce `iSecCount = 0`. Impl: `edit_hex_open()` | UFR-HEX-006 | ✓ UC24B | UC24B |
| REQ-HEX-023  | `sector_features_extract(NULL, *, *)` and `sector_features_extract(*, *, NULL)` shall return `ST_ERROR`; `sector_db_create(NULL)` shall return `ST_ERROR`. These robustness contracts are relied upon by the tint classification pass at open time. Impl: `sector_features_extract()`, `sector_db_create()` | UFR-HEX-006 | ✓ UC24B | UC24B |
| REQ-HEX-024  | `image_annot_json_path(szImg, szOut, uiLen)` shall derive the JSON annotation path by replacing the last `.` extension of `szImg` with `.json`; if `szImg` has no extension, `.json` shall be appended; if `szImg` is NULL, `szOut[0]` shall be set to `'\0'`; if `uiLen` is too small, the function shall not overflow the buffer. Impl: `image_annot_json_path()` | UFR-HEX-007 | ✓ UC24C | UC24C |
| REQ-HEX-025  | `image_annot_create(pptA)` shall heap-allocate an `image_annot_t` with `iSectorCount=0` and `iSectorCap > 0`; `image_annot_destroy(pptA)` shall free all memory and set `*pptA = NULL`. Both shall return `ST_ERROR` if their pointer parameter is NULL. Impl: `image_annot_create()`, `image_annot_destroy()` | UFR-HEX-007 | ✓ UC24C | UC24C |
| REQ-HEX-026  | `image_annot_set_sector(ptA, iLba, szType, szNotes)` shall create a new `annot_sector_t` entry if `iLba` is not present, or update the existing entry if it is. Passing `szNotes = NULL` shall store an empty note without crash. `image_annot_get_sector(ptA, iLba)` shall return a const pointer to the matching entry, or NULL if not found. Both shall return `ST_ERROR` / NULL if `ptA` is NULL. Impl: `image_annot_set_sector()`, `image_annot_get_sector()` | UFR-HEX-007 | ✓ UC24C | UC24C |
| REQ-HEX-027  | `image_annot_save(ptA, szPath)` shall write a well-formed JSON file encoding `szFilename`, `szNotes`, and all `labeled_sectors[]` entries. `image_annot_load(szPath, ptA)` shall parse the file and populate `ptA`; if the file is absent, `ST_ERROR` shall be returned without modifying `ptA`'s existing state. A save-then-load round-trip shall reproduce the original `szFilename`, `szNotes`, sector count, and all per-sector `szType`/`szNotes` fields exactly. Impl: `image_annot_save()`, `image_annot_load()` | UFR-HEX-007 | ✓ UC24C | UC24C |
| REQ-HEX-028  | The info band shall occupy exactly `HEXED_BAND_ROWS` (2) text rows at the bottom of the hex editor window. `HEX_ZONE_BAND_NOTE` shall be a fourth distinct value (3) in `edit_hex_zone_t`; the existing zone values (HEX=0, ASCII=1, DISASM=2) shall be unchanged. Impl: `ehex_render_band()`, `edit_hex_zone_t` | UFR-HEX-007 | ✓ UC24C | UC24C |
| REQ-HEX-029  | `HEXED_BAND_MAX_LABELS` shall be between 4 and 16 (inclusive). The label-tracking arrays `aiBandLabelX[]`, `aiBandLabelLba[]`, and `aszBandLabelText[][12]` in `edit_hex_view_t` shall each have exactly `HEXED_BAND_MAX_LABELS` entries. Impl: `edit_hex.h` constants and struct | UFR-HEX-008 | ✓ UC24D | UC24D |
| REQ-HEX-030  | `HEX_ZONE_BAND_NOTE` shall equal 3; all four zone enum values (HEX=0, ASCII=1, DISASM=2, BAND_NOTE=3) shall remain distinct after UC24D additions. Impl: `edit_hex_zone_t` | UFR-HEX-008 | ✓ UC24D | UC24D |
| REQ-HEX-031  | `edit_hex_set_cursor_pos(ptView, uiOffset)` shall: (a) return `ST_ERROR` if `ptView` is NULL; (b) set `uiCursor = 0` if `uiSize == 0`; (c) clamp `uiOffset` to `uiSize - 1` if `uiOffset >= uiSize`; (d) reset `eZone` to `HEX_ZONE_HEX` and `iNibble` to 0; (e) call `ehex_scroll_to_cursor()` and `gui_invalidate()`. Impl: `edit_hex_set_cursor_pos()` | UFR-HEX-008 | ✓ UC24D | UC24D |

---

### 2.14 Disk Image — `image_st.h` / `image_st.c`

> Design ref: CLAUDE.md §1.1.6, §6.21; depends on `file.h` (UC6)

| ID           | Software Requirement                                                                                                                                                                                                                          | Parent UFR  | Status   | UC   |
|--------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|-------------|----------|------|
| REQ-IST-001  | `image_st_create(NULL)` shall return `ST_ERROR`. `image_st_create(&p)` shall allocate, zero, and format a blank 737,280-byte image: BPB at boot sector offset +11 (BPS=512, SPC=2, RES=1, NFATS=2, RDE=112, TS=1440, MEDIA=0xF9, SPF=5, SPT=9, HEADS=2); FAT1 and FAT2 cluster 0 = IST_FAT_MEDIA_BYTE (0xFF9), cluster 1 = 0xFFF; root directory zeroed. | UFR-DSK-001 | ✓ UC16 | UC16 |
| REQ-IST-002  | `image_st_close(NULL)` shall return `ST_ERROR`. `image_st_close(&NULL)` shall return `ST_NO_ERROR` (idempotent no-op). After a successful close, `*pptImg` shall be NULL and the heap block freed. | UFR-DSK-001 | ✓ UC16 | UC16 |
| REQ-IST-003  | `image_st_load(NULL,*)` or `image_st_load(*,NULL)` shall return `ST_ERROR`. Loading a non-existent or unreadable file shall return `ST_ERROR`. If `file_read()` delivers fewer than IST_DISK_SIZE bytes, `image_st_load()` shall return `ST_ERROR`. | UFR-DSK-001 | ✓ UC16 | UC16 |
| REQ-IST-004  | After successful `file_read()`, `image_st_load()` shall validate the BPB: the bytes-per-sector field (offset +0x0B, LE16) must equal 512 and the total-sectors field (offset +0x13, LE16) must equal 1440; any divergence shall return `ST_ERROR`. | UFR-DSK-001 | ✓ UC16 | UC16 |
| REQ-IST-005  | `image_st_save(NULL,*)` or `image_st_save(*,NULL)` shall return `ST_ERROR`. On success the output file shall contain exactly IST_DISK_SIZE bytes. | UFR-DSK-004 | ✓ UC16 | UC16 |
| REQ-IST-006  | `image_st_list_root()` shall return `ST_ERROR` if any pointer parameter is NULL or `iMaxEntries` ≤ 0. It shall skip deleted entries (first byte = 0xE5) and volume-label entries (`IST_ATTR_VOLNAME` set). Enumeration shall stop at the first unused entry (first byte = 0x00). | UFR-DSK-002 | ✓ UC16 | UC16 |
| REQ-IST-007  | `image_st_read_file()` shall return `ST_ERROR` if `ptImg` or `pBuf` is NULL, or if `uiSize > uiBufSize`. It shall return `ST_ERROR` if any cluster in the FAT12 chain is out of range (< IST_CLUSTER_FIRST or ≥ IST_CLUSTER_FIRST + IST_DATA_CLUSTERS) or if the chain ends (≥ IST_FAT_EOC) before `uiSize` bytes have been delivered. | UFR-DSK-003 | ✓ UC16 | UC16 |
| REQ-IST-008  | `image_st_write_file()` shall return `ST_ERROR` if `ptImg` or `szName` is NULL, or if `pData` is NULL and `uiSize > 0`. The name shall be validated as 8.3 (base 1–8 chars, extension 0–3 chars) and normalised to uppercase; an invalid name shall return `ST_ERROR`. | UFR-DSK-003 | ✓ UC16 | UC16 |
| REQ-IST-009  | If a file with the same 8.3 name (case-insensitive) already exists, `image_st_write_file()` shall free its FAT chain and mark its directory entry deleted (0xE5) before allocating the replacement; the root entry count visible through `image_st_list_root()` shall remain unchanged. | UFR-DSK-003 | ✓ UC16 | UC16 |
| REQ-IST-010  | `image_st_write_file()` shall return `ST_ERROR` if the disk is full (no free cluster) or the root directory is full (no free or deleted slot). On disk-full, all partially-allocated clusters shall be freed before returning `ST_ERROR`. | UFR-DSK-003 | ✓ UC16 | UC16 |
| REQ-IST-011  | `image_st_delete_file()` shall return `ST_ERROR` if `ptImg` or `szName` is NULL or if the file is not found. On success the full FAT12 chain shall be freed (all entries set to IST_FAT_FREE) and the directory entry first byte set to 0xE5. | UFR-DSK-003 | ✓ UC16 | UC16 |
| REQ-IST-012  | `image_st_free_bytes()` shall return `ST_ERROR` if any pointer is NULL. On success `*puiFreeBytes` shall equal the count of IST_FAT_FREE (0x000) entries in FAT1 for clusters IST_CLUSTER_FIRST through IST_CLUSTER_FIRST+IST_DATA_CLUSTERS−1, multiplied by IST_SPC × IST_BPS. | UFR-DSK-004 | ✓ UC16 | UC16 |
| REQ-IST-030  | `image_st_mkdir(NULL, *)` or `image_st_mkdir(*, NULL)` shall return `ST_ERROR`. The name shall be validated as 8.3 (base 1–8 chars, extension 0–3 chars); an invalid name shall return `ST_ERROR`. A duplicate name (case-insensitive match in root dir) shall return `ST_ERROR`. The root directory entry shall have `IST_ATTR_SUBDIR` set, and the allocated cluster shall be initialised with `.` (cluster=self) and `..` (cluster=0) entries; remaining slots shall be zeroed. | UFR-CON-100 | ✓ UC24F | `image_st_mkdir()` |
| REQ-IST-031  | `image_st_list_dir(NULL,*,*,*,*)` or `image_st_list_dir(*,*,NULL,*,*)` or `image_st_list_dir(*,*,*,0,*)` or `image_st_list_dir(*,*,*,*,NULL)` shall return `ST_ERROR`. With `szDirName` NULL or `""`, the function shall delegate to `image_st_list_root()`. Otherwise the named entry must exist and have `IST_ATTR_SUBDIR`; absence or a non-directory match shall return `ST_ERROR`. Dot entries, volume labels and deleted entries shall be skipped. Enumeration shall stop at the first 0x00 entry. | UFR-CON-101 | ✓ UC24F | `image_st_list_dir()` |
| REQ-IST-032  | `image_st_write_file_in_dir()` shall return `ST_ERROR` if `ptImg`, `szDirName`, or `szFileName` is NULL, if `pData` is NULL and `uiSize > 0`, if either name is not valid 8.3, or if the named directory is not found. It shall walk the subdirectory cluster chain to find a free slot (first byte 0x00 or 0xE5) before allocating data clusters; a full cluster with no free slot shall return `ST_ERROR` (single-cluster subdirectories only in UC24F). | UFR-CON-102 | ✓ UC24F | `image_st_write_file_in_dir()` |
| REQ-IST-033  | `mount_view_t.szCurDir` shall be an empty string at `mount_view_open()` time; `iNavDepth` shall be 0. ENTER on a SUBDIR entry shall copy `szName` to `aszNavStack[iNavDepth]`, increment `iNavDepth`, copy `szName` to `szCurDir`, and call `mount_refresh()`. LEFT/BACKSPACE shall decrement `iNavDepth`, restore `szCurDir` from the stack (or clear it for root), and call `mount_refresh()`. Navigation shall be a no-op when `iNavDepth == 0` for LEFT/BACKSPACE. | UFR-CON-103, UFR-CON-104 | ✓ UC24F | `mount_view_t`, `mount_handle_key()` |
| REQ-IST-034  | `mount_dir_cb()` shall detect local subdirectories (`ptStat->bIsDir == ST_TRUE`); for each it shall call `image_st_mkdir()` on the subdirectory name, then enumerate its files via `file_list_dir()` and call `image_st_write_file_in_dir()` for each. Errors (mkdir, write_in_dir) shall be logged and continue the loop non-fatally. Nesting depth is limited to 1 level. | UFR-CON-105 | ✓ UC24F | `mount_dir_cb()` |
| REQ-IST-035  | `mount_save_image(MOUNT_SAVE_DIR, ...)` shall, for each SUBDIR entry in the snapshot, create a local subdirectory via `file_mkdir()`, call `image_st_list_dir()`, and extract each sub-entry via `image_st_read_file()` + `file_write()`. Root files are extracted as before. Errors during subdir extraction shall be logged and continue non-fatally. | UFR-CON-105 | ✓ UC24F | `mount_save_image()` |

---

### 2.15 MSA Codec — `image_msa.h` / `image_msa.c`

> Design ref: CLAUDE.md §6.23; depends on `image_st.h` (UC16) + `file.h` (UC6)

| ID           | Software Requirement                                                                                                                                                                                                                           | Parent UFR  | Status   | UC   |
|--------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|-------------|----------|------|
| REQ-MSA-001  | `image_msa_load(NULL,*)` or `image_msa_load(*,NULL)` shall return `ST_ERROR`. A nonexistent or unreadable `.msa` file shall return `ST_ERROR`. | UFR-DSK-005 | ✓ UC17 | UC17 |
| REQ-MSA-002  | `image_msa_save(NULL,*)` or `image_msa_save(*,NULL)` shall return `ST_ERROR`. | UFR-DSK-006 | ✓ UC17 | UC17 |
| REQ-MSA-003  | A round-trip (save then load) shall produce an `image_st_t` with identical FAT12 content: same root directory entries, same file sizes, same byte-for-byte file content. | UFR-DSK-005 | ✓ UC17 | UC17 |
| REQ-MSA-004  | A blank `image_st_t` saved to `.msa` shall produce a file smaller than IST_DISK_SIZE / 10 (compression ratio ≥ 10× for a zeroed disk). | UFR-DSK-006 | ✓ UC17 | UC17 |
| REQ-MSA-005  | Files containing the escape byte (0xE5) shall round-trip exactly; `imsa_compress()` shall always encode 0xE5 as an escape sequence (even count=1), and `imsa_decompress()` shall reconstruct them correctly. | UFR-DSK-005 | ✓ UC17 | UC17 |
| REQ-MSA-006  | `image_msa_load()` shall reject files with: wrong magic (≠ 0x0E0F), SPT == 0, sides > 1, first > last, or last ≥ IST_TRACKS. All shall return `ST_ERROR`; `*pptImg` shall remain NULL. | UFR-DSK-005 | ✓ UC17 | UC17 |
| REQ-MSA-007  | `imsa_decompress()` shall return `ST_ERROR` if: a run overflow occurs (count would exceed output buffer), a truncated escape sequence is detected (< 3 bytes remaining), or the total output is not exactly `uiOutLen` bytes. | UFR-DSK-005 | ✓ UC17 | UC17 |
| REQ-MSA-008  | `imsa_compress()` shall return 0 if the compressed output would equal or exceed `uiOutMax` bytes; the caller shall then write the raw track at `data_length == IMSA_TRACK_BYTES`. | UFR-DSK-006 | ✓ UC17 | UC17 |
| REQ-MSA-009  | When saving, each track shall be written as 2 bytes `data_length` (big-endian) followed by `data_length` bytes of data; if `data_length == IMSA_TRACK_BYTES` the data is raw; otherwise it is MSA-RLE encoded. | UFR-DSK-006 | ✓ UC17 | UC17 |
| REQ-MSA-010  | `image_st_get_disk(NULL,*)` or `image_st_get_disk(*,NULL)` shall return `ST_ERROR`. On success, `*ppDisk` shall point to the internal `aDisk[]` array of the image and remain valid until `image_st_close()`. | UFR-DSK-007 | ✓ UC17 | UC17 |

---

### 2.16 Disassembler — `disassemble.h` / `disassemble.c`

> Design ref: CLAUDE.md §5 R7; DEVPAC3 syntax reference
> Parent UFR: `UFR-HEX-005` (UC10 disasm panel) and `UFR-EXE-*` (UC25 execution engine).

| ID          | Software Requirement                                                                                     | Parent UFR    | Status        | UC    |
|-------------|----------------------------------------------------------------------------------------------------------|---------------|---------------|-------|
| REQ-DIS-001 | `disasm_range(NULL buf, …)` shall return `ST_ERROR`.                                                    | — (see UC10)  | ✓ UC1         | UC1   |
| REQ-DIS-002 | `disasm_range(…, NULL ptResults, …)` shall return `ST_ERROR`.                                            | — (see UC10)  | ✓ UC1         | UC1   |
| REQ-DIS-003 | `disasm_range(…, NULL puiLines)` shall return `ST_ERROR`.                                               | — (see UC10)  | ✓ UC1         | UC1   |
| REQ-DIS-004 | `disasm_range()` with `uiBufLen = 0` shall return `ST_NO_ERROR` and write 0 lines.                     | — (see UC10)  | ✓ UC1         | UC1   |
| REQ-DIS-005 | Stub: any opcode shall produce a `DC.W $XXXX` fallback (`bValid = ST_FALSE`). ADAPTED(UC11): instructions decoded in UC11 now set `bValid = ST_TRUE`; unrecognised opcodes still fall through to DC.W. | — | ADAPTED(UC11) | UC11 |
| REQ-DIS-006 | Shall decode MOVE.B/W/L, MOVEA.W/L, MOVEQ, LEA, PEA, CLR.B/W/L, SWAP, EXG (Dx/Dy, Ax/Ay, Dx/Ay) to DEVPAC3 format with correct mnemonic, operands, and `iWordCount`. | UFR-HEX-005 | ✓ UC11 | UC11 |
| REQ-DIS-010 | `disasm_fmt_ea()` shall support all 12 EA modes: Dn, An, (An), (An)+, -(An), d16(An), d8(An,Xn), abs.W (sign-extended to 24-bit display), abs.L, d16(PC) (computed EA), d8(PC,Xn), #imm (.B/.W/.L). | UFR-HEX-005 | ✓ UC11 | UC11 |
| REQ-DIS-011 | For abs.W mode (7.0): the 16-bit extension word shall be sign-extended to 32 bits and masked to 24 bits for display; negative values shall appear as `$FFxxxx.W`, positive as `$xxxx.W`. | UFR-HEX-005 | ✓ UC11 | UC11 |
| REQ-DIS-012 | For d16(PC) and d8(PC,Xn): the effective address displayed shall be calculated as `(address_of_extension_word + displacement) & 0xFFFFFF`. | UFR-HEX-005 | ✓ UC11 | UC11 |
| REQ-DIS-013 | MOVE.B to An (destination mode=001, size=B) shall produce a DC.W fallback (`bValid=ST_FALSE`). MOVEA.W/L (destination mode=001, size=W/L) shall use mnemonic `MOVEA.W`/`MOVEA.L`. | UFR-HEX-005 | ✓ UC11 | UC11 |
| REQ-DIS-014 | CLR with size field=11 (bits 7-6 = 11) shall produce a DC.W fallback. PEA with non-control EA mode (Dn, An, (An)+, -(An), #imm) shall produce a DC.W fallback. | UFR-HEX-005 | ✓ UC11 | UC11 |
| REQ-DIS-015 | Shall decode ADD/ADDA/ADDI/ADDQ/ADDX and SUB/SUBA/SUBI/SUBQ/SUBX with correct size suffix, operands, and word count. | UFR-HEX-005 | ✓ UC12 | UC12 |
| REQ-DIS-016 | Shall decode CMP/CMPA/CMPI/CMPM; CMPM uses (An)+,(An)+ syntax. | UFR-HEX-005 | ✓ UC12 | UC12 |
| REQ-DIS-017 | Shall decode MULU.W/MULS.W/DIVU.W/DIVS.W with `.W` size suffix; source is always word-sized EA; destination is Dn. | UFR-HEX-005 | ✓ UC12 | UC12 |
| REQ-DIS-018 | Shall decode AND/ANDI/OR/ORI/EOR/EORI; immediate forms use `#$imm` source then EA destination; CCR/SR detected and named. | UFR-HEX-005 | ✓ UC12 | UC12 |
| REQ-DIS-019 | Shall decode NOT/NEG/NEGX/TST with correct size suffix; size=3 → DC.W. EXT.W and EXT.L on Dn. | UFR-HEX-005 | ✓ UC12 | UC12 |
| REQ-DIS-020 | ADDQ/SUBQ: 3-bit immediate field (0 means 8) displayed as decimal; size=3 → DC.W (Scc/DBcc). | UFR-HEX-005 | ✓ UC12 | UC12 |
| REQ-DIS-021 | ADDX/SUBX: register form `Dx,Dy` and memory form `-(Ax),-(Ay)` distinguished by bit3 of opcode. | UFR-HEX-005 | ✓ UC12 | UC12 |
| REQ-DIS-022 | For group 0xC (AND/MULU/MULS + EXG) and group 0x8 (OR/DIVU/DIVS): ABCD/SBCD patterns (bit8=1, sz=B, mode≤1) → DC.W. | UFR-HEX-005 | ✓ UC12 | UC12 |
| REQ-DIS-023 | IMMI instructions (ADDI/SUBI/CMPI/ANDI/ORI/EORI): immediate source words precede destination EA extension words in the instruction stream. | UFR-HEX-005 | ✓ UC12 | UC12 |
| REQ-DIS-007 | Shall decode ADD / SUB / CMP / MULU / DIVS / AND / OR / EOR / NOT / NEG.                              | UFR-HEX-005   | ✓ UC12        | UC12  |
| REQ-DIS-008 | Shall decode ASL/ASR/LSL/LSR/ROL/ROR/ROXL/ROXR (register immediate, register Dn, and memory .W forms) and BTST/BCHG/BCLR/BSET (static #imm and dynamic Dn forms). | UFR-HEX-005 | ✓ UC13 | UC13 |
| REQ-DIS-009 | Shall decode BRA/BSR/Bcc (short and long displacement), JMP/JSR (all control EA modes), NOP/RTS/RTR/RTE, TRAP #N, LINK An/UNLK An. | UFR-HEX-005 | ✓ UC14 | UC14 |
| REQ-DIS-024 | **ADAPTED:UC15A** — Register-form shift/rotate (immediate count): format `1110 cccc d ss 0 tt rrr` (**bit5=0** = immediate); count field=0 → displayed as #8; direction bit: 1=left, 0=right; size field: 00=.B, 01=.W, 10=.L; type: 00=AS, 01=LS, 10=ROX, 11=RO; operands `#N,Dn`. *UC13 tests used inverted opcodes (bit5=1); corrected in UC15A.* | UFR-HEX-005 | ✓ UC15A | UC15A |
| REQ-DIS-025 | **ADAPTED:UC15A** — Register-form shift/rotate (register count): format `1110 cccc d ss 1 tt rrr` (**bit5=1** = register); count field = Dn number (no "0 means 8" rule); operands `Dn,Dn`. *UC13 tests used inverted opcodes (bit5=0); corrected in UC15A.* | UFR-HEX-005 | ✓ UC15A | UC15A |
| REQ-DIS-026 | Memory-form shift/rotate: format `1110 xxx 11 EA` (bits 7-6 = 11 selects memory form); always `.W`; mnemonic indexed by bits 10-8 (0=ASR..7=ROL); bit 11 set → DC.W; EA mode 0 (Dn) or mode 1 (An) → DC.W; extension words consumed for abs.W addressing. | UFR-HEX-005 | ✓ UC13 | UC13 |
| REQ-DIS-027 | Static bit ops (BTST/BCHG/BCLR/BSET #imm): opcode `0000 1000 op EA` + extension word #bit; op field indexes BTST/BCHG/BCLR/BSET; An mode (mode=1) → DC.W; `iWordCount = 2 + EA_ext_words`; operands `#N,EA`. | UFR-HEX-005 | ✓ UC13 | UC13 |
| REQ-DIS-028 | Dynamic bit ops (BTST/BCHG/BCLR/BSET Dn): opcode `0000 Dn 1 op EA`; An mode → DC.W; `iWordCount = 1 + EA_ext_words`; operands `Dn,EA`. | UFR-HEX-005 | ✓ UC13 | UC13 |
| REQ-DIS-029 | `disasm_range()` shall advance by `iWordCount*2` bytes per instruction across UC13 opcodes (shift+bit ops of varying word counts) and decode all instructions in a mixed stream correctly. | UFR-HEX-005 | ✓ UC13 | UC13 |
| REQ-DIS-030 | Invalid shift/bit encodings shall produce DC.W: memory shift to Dn/An destination; memory shift with bit11 set; static/dynamic bit op to An destination. | UFR-HEX-005 | ✓ UC13 | UC13 |
| REQ-DIS-031 | NOP (0x4E71), RTE (0x4E73), RTS (0x4E75), RTR (0x4E77): 1-word instructions, empty operands, `bValid=ST_TRUE`. | UFR-HEX-005 | ✓ UC14 | UC14 |
| REQ-DIS-032 | TRAP #N (0x4E40-0x4E4F): vector N in low nibble, displayed as decimal; 1 word, operands `#N`. | UFR-HEX-005 | ✓ UC14 | UC14 |
| REQ-DIS-033 | LINK An,#disp16 (0x4E50-0x4E57 + ext): 2 words; displacement signed, displayed as `#$N` (positive/zero) or `#-$N` (negative). UNLK An (0x4E58-0x4E5F): 1 word. | UFR-HEX-005 | ✓ UC14 | UC14 |
| REQ-DIS-034 | JSR (0x4E80-0x4EBF) and JMP (0x4EC0-0x4EFF): EA must be a control mode; Dn (mode=0), An (mode=1), (An)+ (mode=3), -(An) (mode=4), #imm (mode=7,reg=4) → DC.W. | UFR-HEX-005 | ✓ UC14 | UC14 |
| REQ-DIS-035 | BRA (cond=0x0) and BSR (cond=0x1): disp8=0xFF → DC.W (68020+); disp8=0x00 → long form (2 words, mnemonic without `.S`); disp8 other → short form (1 word, mnemonic with `.S`). | UFR-HEX-005 | ✓ UC14 | UC14 |
| REQ-DIS-036 | Branch target address = `(instruction_addr + 2 + displacement) & 0x00FFFFFF`; displayed as `$XXXXXX` (6 hex digits). | UFR-HEX-005 | ✓ UC14 | UC14 |
| REQ-DIS-037 | Bcc (conditions 2-15): same short/long/0xFF rules as BRA/BSR; mnemonics from `g_aszBcc[16]` table (BHI, BLS, BCC, BCS, BNE, BEQ, BVC, BVS, BPL, BMI, BGE, BLT, BGT, BLE). | UFR-HEX-005 | ✓ UC14 | UC14 |
| REQ-DIS-038 | `disasm_range()` shall walk a realistic mixed control-flow stream (MOVE + TST + BEQ.S + NOP + BRA.S + RTS) correctly, with addresses advancing per `iWordCount`. | UFR-HEX-005 | ✓ UC14 | UC14 |
| REQ-DIS-039 | MOVEM.W/L store (0x4880/0x48C0 base + ea): mask word follows opcode; -(An) predecrement uses reversed mask (bit0=A7 … bit15=D0); modes 0 (Dn), 1 (An), 3 ((An)+) rejected → DC.W. | UFR-HEX-005 | ✓ UC14A | disasm_fmt_reglist() + MOVEM store block |
| REQ-DIS-040 | MOVEM.W/L load (0x4C80/0x4CC0 base + ea): normal mask order (bit0=D0 … bit15=A7); mode 4 (-(An)) rejected → DC.W; iExtSoFar=1 passed to disasm_fmt_ea for PC-relative displacement. | UFR-HEX-005 | ✓ UC14A | MOVEM load block |
| REQ-DIS-041 | Register list formatted as `D0-D7/A0-A7` groups: consecutive ranges collapsed (e.g. D0-D3), groups separated by '/', no single run crosses the D7/A0 boundary. | UFR-HEX-005 | ✓ UC14A | disasm_fmt_reglist() |
| REQ-DIS-042 | Scc (group 5, bits 7-6=11, 16 conditions): cond in bits 11-8; mnemonics from `g_aszScc[16]` table (ST/SF/SHI/.../SLE); #imm destination (mode=7,reg=4) → DC.W. | UFR-HEX-005 | ✓ UC14A | disasm_group5() Scc path |
| REQ-DIS-043 | DBcc (group 5, mode=001 in bits 5-3): cond in bits 11-8, Dn in bits 2-0; disp16 word follows; target = (addr+2+disp16) & 0xFFFFFF displayed as `$XXXXXX` (6 hex digits); cond=1 → "DBRA" mnemonic. | UFR-HEX-005 | ✓ UC14A | disasm_group5() DBcc path |
| REQ-DIS-044 | MOVE to/from SR/CCR: sz=3 (bits 7-6=11) in NEGX (0x40xx), CLR (0x42xx), NEG (0x44xx), NOT (0x46xx) groups decodes as MOVE.W SR/\<ea\>, MOVE.W CCR/\<ea\>, MOVE.W \<ea\>,CCR, MOVE.W \<ea\>,SR respectively; An mode (mode=1) rejected for source operands. | UFR-HEX-005 | ✓ UC14A | NEGX/CLR/NEG/NOT sz=3 cases |
| REQ-DIS-045 | TAS (0x4AC0\|ea): byte, no size suffix; An mode (mode=1) and #imm (mode=7,reg=4 = ILLEGAL $4AFC) → DC.W; all other data-alterable EA modes decode to `TAS <ea>`. | UFR-HEX-005 | ✓ UC14B | disasm_misc4() TAS block |
| REQ-DIS-046 | NBCD (0x4800\|ea): byte, data alterable; An mode (mode=1) and #imm (mode=7,reg=4) → DC.W; all other data-alterable EA modes decode to `NBCD <ea>`. | UFR-HEX-005 | ✓ UC14B | disasm_misc4() NBCD block |
| REQ-DIS-047 | CHK.W (0x4180\|(Dn<<9)\|ea): EA source in bits 5-0, Dn destination in bits 11-9; bits 7-6 must be 10; An source (mode=1) → DC.W; operand format `<ea>,Dn`. | UFR-HEX-005 | ✓ UC14B | disasm_misc4() CHK.W block |
| REQ-DIS-048 | SBCD (0x8100\|...): group 8, iDir=1, iSz=0; RM=bit3: mode=0 → `SBCD Ry,Rx` (Dn registers, Rx=bits 11-9, Ry=bits 2-0); mode=1 → `SBCD -(Ay),-(Ax)` (predecrement). | UFR-HEX-005 | ✓ UC14B | disasm_group8() SBCD path |
| REQ-DIS-049 | ABCD (0xC100\|...): group C, same encoding as SBCD (iDir=1, iSz=0, RM=bit3); mode=0 → `ABCD Ry,Rx`; mode=1 → `ABCD -(Ay),-(Ax)`. | UFR-HEX-005 | ✓ UC14B | disasm_groupC() ABCD path |
| REQ-DIS-050 | MOVEP (0x0108\|...): group 0, bit_dynamic when iMode==1 (An register); dir=iOp>>1 (0=mem→reg, 1=reg→mem), sz=iOp&1 (0=W, 1=L); d16 extension word required (4 bytes total); buffer < 4 → DC.W; negative d16 formatted as `-$X(An)`. | UFR-HEX-005 | ✓ UC14B | disasm_bit_dynamic() MOVEP path |

---

### 2.17 Mount View — `mount.h` / `mount.c`

> Design ref: CLAUDE.md §6.24; depends on `image_st.h` (UC16), `image_msa.h` (UC17), `gui.h` (UC3.1), `renderer.h` (UC3.2), `file.h` (UC6).

| ID           | Software Requirement                                                                                                                                                                                                                        | Parent UFR   | Status    | UC      |
|--------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|--------------|-----------|---------|
| REQ-MNT-001  | `mount_view_open(szPath, NULL, pptView)` or `mount_view_open(szPath, ptCtx, NULL)` shall return `ST_ERROR`. `mount_view_open("noexist.st", ...)` shall return `ST_ERROR` and leave `*pptView == NULL`. | UFR-MNT-001 | ✓ UC18.1 | UC18.1 |
| REQ-MNT-002  | When `szPath` is NULL or empty, `mount_view_open()` shall resolve to `ptCtx->szCwd`. A PC directory shall open with `MOUNT_SRC_DIR`; a `.st` file with `MOUNT_SRC_ST`; a `.msa` file with `MOUNT_SRC_MSA`; any other extension shall return `ST_ERROR`. | UFR-MNT-001 | ✓ UC18.1 | UC18.1 |
| REQ-MNT-003  | After a successful `mount_view_open()`, `ptView->eSrc` shall match the detected source type, `ptView->iEntryCount` shall equal the number of FAT root entries, and `ptView->ptImg` shall be non-NULL. | UFR-MNT-001 | ✓ UC18.1 | UC18.1 |
| REQ-MNT-004  | `mount_view_open()` shall open a D2D GUI window (`GUI_WND_MOUNT`) visible to `gui_find_window_by_type(GUI_WND_MOUNT, &hWnd)` as long as the view is open. | UFR-MNT-002 | ✓ UC18.1 | UC18.1 |
| REQ-MNT-005  | `mount_view_close(NULL)` shall return `ST_ERROR`. `mount_view_close(&NULL)` shall return `ST_NO_ERROR` (idempotent). After a successful close, `*pptView` shall be NULL, the window thread joined, the renderer destroyed, and `ptImg` freed. | UFR-MNT-004 | ✓ UC18.1 | UC18.1 |
| REQ-MNT-006  | `mount_view_add_file(NULL, szPath)` or `mount_view_add_file(ptView, NULL)` shall return `ST_ERROR`. Adding a valid PC file shall call `image_st_write_file()`, set `ptView->bDirty = ST_TRUE`, increment `ptView->iEntryCount`, and invalidate the view. | UFR-MNT-003 | ✓ UC18.1 | UC18.1 |
| REQ-MNT-007  | The left panel shall list FAT root entries; keyboard UP/DOWN/PgUp/PgDn/Home/End shall navigate the selection with scroll clamping; DEL shall call `image_st_delete_file()`, refresh the entry list, and clamp the selection to the new count. | UFR-MNT-002 | ✓ UC18.1 | UC18.1 |
| REQ-MNT-008  | ESC shall call `gui_request_close()` from the window thread, without blocking. `line_cmd_umount()` shall call `mount_view_close()`. | UFR-MNT-004 | ✓ UC18.1 | UC18.1 |
| REQ-MNT-009  | `gui_find_window_by_type(eType, NULL)` shall return `ST_ERROR`. With a valid `phWnd`, if no window of `eType` is open, it shall return `ST_NO_ERROR` and set `*phWnd = NULL`; if one is open, `*phWnd != NULL`. | UFR-MNT-004 | ✓ UC18.1 | UC18.1 |
| REQ-MNT-010  | `file_stat_t.szExt` stores the extension without the leading dot (e.g., `"st"` not `".st"`). All comparisons in `mount_view_open()` and `line_cmd_mount()` shall compare against the dot-free form. | UFR-MNT-001 | ✓ UC18.1 | UC18.1 |
| REQ-MNT-011  | The window title shall follow R18 format: `"ST4Ever - Mount: A:\\ [SRC]"` where `[SRC]` is `DIR`, `ST`, or `MSA` according to `mount_src_t`. | UFR-MNT-002 | ✓ UC18.1 | UC18.1 |
| REQ-MNT-012  | The right properties panel shall display: Source type, source path, file count, free bytes, total bytes, and a "modified" indicator (`bDirty`). Mouse scroll wheel shall scroll the file list when focused on it. | UFR-MNT-002 | ✓ UC18.1 | UC18.1 |
| REQ-MNT-013  | The properties panel shall display BPB geometry fields in read-only mode: heads (`@0x1A` LE16), sectors/track (`@0x18` LE16), tracks (derived: `TS@0x13 / (SPT × Heads)`), root dir capacity RDE (`@0x11` LE16). The `/RDE` count shall be removed from the left panel header (kept in right panel as `Files: N / RDE`). The "Bootable: Yes/No" indicator uses `mount_check_bootable()` (WD1772 checksum). For `MOUNT_SRC_DIR` sources, all geometry fields shall display `"—"` (no bootsector available). (P34, P36, P37, BUG-05, BUG-06) | UFR-MNT-005, UFR-MNT-006 | ✓ UC18.2, ADAPTED UC24G | UC24G |
| REQ-MNT-014  | Keyboard shortcut `B`/`b` in `mount_handle_key()` shall call `mount_open_bootsector()`: extract 512 bytes from `aDisk` via `image_st_get_disk()`, write to `MOUNT_BOOT_TMP`, call `edit_hex_open()` with a heuristic title `"bootsector [H%u/S%u/T%u %uKo — bootable/not bootable]"`. If a previous bootsector view is already open, it shall be closed first. If `edit_hex_open()` fails, `ptBootHexView = NULL` and LOG_ERROR (non-fatal). (P38) | UFR-MNT-007 | ✓ UC18.2 | UC18.2 |
| REQ-MNT-015  | `mount_view_open()` shall store `ptLineCtx` in `ptView->ptLineCtx` for use by `mount_open_bootsector()`. `ptView->ptBootHexView` shall be initialised to NULL at open time. | UFR-MNT-007 | ✓ UC18.2 | UC18.2 |
| REQ-MNT-016  | `mount_view_close()` shall close any open bootsector hex view (`ptBootHexView != NULL` → `edit_hex_close()`) before calling `gui_close_window()`. | UFR-MNT-007 | ✓ UC18.2 | UC18.2 |
| REQ-MNT-017  | `mount_is_bootable(pBootSect)` shall return `ST_FALSE` if `pBootSect == NULL`. Otherwise it shall sum the 256 LE16 words of the 512-byte buffer and return `ST_TRUE` iff the result `& 0xFFFF == 0x1234`, `ST_FALSE` otherwise. | UFR-MNT-006 | ✓ UC18.2 | UC18.2 |
| REQ-MNT-018  | `mount_save_image(ptView, eFmt, szOutPath)` shall return `ST_ERROR` on NULL ptView, NULL path, or unknown format; on success it shall save the image in `.st`, `.msa`, or directory format and set `ptView->bDirty = ST_FALSE`. | UFR-MNT-008 | ✓ UC19 | UC19 |
| REQ-MNT-019  | `mount_view_add_file()` NULL guards (NULL ptView or NULL szPath) shall return `ST_ERROR`; the P40 chunked read (64 KB per chunk) shall produce identical FAT content to a monolithic read. | UFR-MNT-004 | ✓ UC19 | UC19 |
| REQ-MNT-020  | `mount_render()` shall reserve the last row as a status bar (`iVisRows = (iWndH/iCellH) - 2`) showing Free KB, file count, and `[*] unsaved` when `bDirty == ST_TRUE`. | UFR-MNT-009 | ✓ UC19 | UC19 |
| REQ-MNT-021  | `line_cmd_umount()` shall show an interactive save dialog (keys 1/2/3/n/ESC) when `bDirty == ST_TRUE` and no bypass flag is present; `--st`, `--msa`, and `--dir [path]` shall bypass the dialog. | UFR-MNT-008 | ✓ UC19 | UC19 |
| REQ-MNT-022  | `mount_make_bootable(ptImg)` shall return `ST_ERROR` if `ptImg == NULL`; otherwise it shall compute the WD1772 checksum (sum of 256 LE16 words) and patch `pDisk[0..1]` so the sum equals `0x1234 mod 0x10000`; the operation shall be idempotent. | UFR-MNT-012 | ✓ UC20 | UC20 |
| REQ-MNT-023  | `line_cmd_image()` shall save the image from an already-open mount view (`g_line_ptMountView != NULL`) or create a transient view from the selected directory; `--bootable` shall call `mount_make_bootable()` before saving; `--st`/`--msa` flags select the output format. | UFR-CON-075 | ✓ UC20 | UC20 |
| REQ-MNT-024  | `mount_open_file_hex()` shall be a no-op if no entry is selected or the entry is empty; otherwise it shall extract the file via `image_st_read_file()`, write to `MOUNT_FILE_TMP`, close any previous file hex view, and open in `edit_hex_open()`. | UFR-MNT-011 | ✓ UC20 | UC20 |
| REQ-MNT-025  | `mount_view_t` shall include `iNotImported` (int, initialised to 0). `mount_dir_cb()` shall increment `iNotImported` for each file skipped due to 8.3 name constraint or disk-full condition. `mount_render_panel()` shall display a `"Skipped: N (8.3 limit)"` row in orange/dirty colour when `iNotImported > 0`. (BUG-04) | UFR-MNT-003 | ✓ UC24G | UC24G |

---

### 2.18 Sector Fingerprint Engine — `sector_analyze.h` / `sector_analyze.c`

> Design ref: CLAUDE.md §6.35 (UC24A); depends on `disassemble.h` (UC11-14) for opcode analysis
> Parent UFR: UFR-EXE-010

| ID           | Software Requirement                                                                                                                                                                                                               | Parent UFR   | Status   | UC     |
|--------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|--------------|----------|--------|
| REQ-SAN-001  | `sector_features_extract(pSector, uiBase, ptFeat)` shall compute all 24 features in `sector_features_t` and store them in `[ptFeat]`; every field shall be in [0.0, 1.0]. Returns `ST_ERROR` if `pSector` or `ptFeat` is NULL. Impl: `sector_features_extract()` | UFR-EXE-010 | ✓ UC24A | UC24A |
| REQ-SAN-002  | `fBpbValid` shall be 1.0 iff the sector's BPB geometry satisfies all of: BPS=512, SPC∈{1,2}, NFAT∈{1,2}, TS∈[720,1440], SPT∈[8,11], HDS∈{1,2}. Impl: `feat_bpb_valid()` | UFR-EXE-010 | ✓ UC24A | UC24A |
| REQ-SAN-003  | `fWd1772Bootable` shall be 1.0 iff the sum of the 256 big-endian 16-bit words at sector offsets 0..511 equals 0x1234 mod 0x10000 (WD1772 checksum criterion). Impl: `feat_wd1772_bootable()` | UFR-EXE-010 | ✓ UC24A | UC24A |
| REQ-SAN-004  | `fFatPattern` shall be 1.0 iff `sector[0] >= 0xF0` AND `sector[1] == 0xFF` AND `sector[2] == 0xFF` (FAT12 media byte + mandatory 0xFF bytes). Impl: `feat_fat_pattern()` | UFR-EXE-010 | ✓ UC24A | UC24A |
| REQ-SAN-005  | `fVblInstall` shall be 1.0 iff the byte pattern `21 FC ?? ?? ?? ?? 00 70` (MOVE.L #imm,$70.W) appears at any even offset within the sector. Impl: `feat_vbl_install()` | UFR-EXE-010 | ✓ UC24A | UC24A |
| REQ-SAN-006  | The DB lifecycle functions shall obey the contract: `sector_db_create` allocates; `sector_db_bootstrap_defaults` computes centroids from synthetic sectors via `sector_features_extract()` (no hardcoded values); `sector_db_learn` accumulates samples; `sector_db_finalize` computes centroids as the mean of accumulated samples; `sector_db_destroy` frees. Classifying a vector identical to a centroid shall produce score > 0.99. `sector_db_bootstrap_defaults(NULL)` and `sector_db_learn(NULL,…)` and `sector_db_finalize(NULL)` shall return `ST_ERROR`. Impl: `sector_db_create/bootstrap_defaults/learn/finalize/destroy()` | UFR-EXE-010 | ✓ UC24A | UC24A |
| REQ-SAN-007  | `sector_classify(ptDb, ptFeat, pSector, aMatches, iMaxMatches, piCount)` shall first scan packer byte-pattern signatures; if any signature matches (byte pattern AND mask at given offset), the result shall be that signature's type with score=1.0, overriding all cosine results. Returns `ST_ERROR` if `ptDb`, `ptFeat`, `aMatches` is NULL, or `iMaxMatches == 0`. Impl: `sector_classify()`, `packer_scan()` | UFR-EXE-010 | ✓ UC24A | UC24A |
| REQ-SAN-008  | `sector_db_save(ptDb, szPath)` shall write the DB to binary format prefixed with magic `SA_DB_MAGIC` (0x53544442). `sector_db_load(ptDb, szPath)` shall restore it; loading a non-existent file shall return `ST_ERROR` without modifying the DB's existing state. Impl: `sector_db_save()`, `sector_db_load()` | UFR-EXE-010 | ✓ UC24A | UC24A |
| REQ-SAN-009  | `sector_type_name(eType)` shall return a non-NULL static C string for all valid `sector_type_t` values; an out-of-range value shall return `"unknown"` without crash. Impl: `sector_type_name()` | UFR-EXE-010 | ✓ UC24A | UC24A |
| REQ-SAN-010  | `sector_features_t` shall be a flat struct of exactly `SA_FEATURE_DIM` (24) floats with no padding: `sizeof(sector_features_t) / sizeof(float) == SA_FEATURE_DIM`. This invariant enables casting to `const float *` for the cosine dot product. | UFR-EXE-010 | ✓ UC24A | UC24A |

---

### 2.19 Image Annotation — `image_annot.h` / `image_annot.c`

> Design ref: CLAUDE.md §6.36 (UC24C P47+P48); depends on `common.h`; used by `edit_hex.c`.
> Parent UFR: UFR-HEX-007 (JSON annotation + info band).

| ID              | Software Requirement                                                                                                                                                                     | Parent UFR  | Status   | UC     |
|-----------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|-------------|----------|--------|
| REQ-ANNOT-001   | `image_annot_json_path(szImg, szOut, uiLen)` derives the annotation path by replacing `szImg`'s last extension with `.json`. See REQ-HEX-024 for full contract. Impl: `image_annot_json_path()` | UFR-HEX-007 | ✓ UC24C | UC24C |
| REQ-ANNOT-002   | `image_annot_create(pptA)` / `image_annot_destroy(pptA)` lifecycle. See REQ-HEX-025. Impl: `image_annot_create()`, `image_annot_destroy()` | UFR-HEX-007 | ✓ UC24C | UC24C |
| REQ-ANNOT-003   | `image_annot_set_sector()` / `image_annot_get_sector()` CRUD. See REQ-HEX-026. Impl: `image_annot_set_sector()`, `image_annot_get_sector()` | UFR-HEX-007 | ✓ UC24C | UC24C |
| REQ-ANNOT-004   | `image_annot_save()` / `image_annot_load()` JSON round-trip. See REQ-HEX-027. Impl: `image_annot_save()`, `image_annot_load()` | UFR-HEX-007 | ✓ UC24C | UC24C |
| REQ-ANNOT-005   | The `annot_sector_t` array inside `image_annot_t` shall grow dynamically via `realloc` when `iSectorCount` reaches `iSectorCap`; the new capacity shall be at least `iSectorCap * 2`. Impl: `image_annot_set_sector()` | UFR-HEX-007 | ✓ UC24C | UC24C |

**Function table — `image_annot.h`:**

| Function | REQ | Impl. |
|---|---|---|
| `image_annot_json_path()` | REQ-ANNOT-001, REQ-HEX-024 | `image_annot.c` |
| `image_annot_create()` | REQ-ANNOT-002, REQ-HEX-025 | `image_annot.c` |
| `image_annot_destroy()` | REQ-ANNOT-002, REQ-HEX-025 | `image_annot.c` |
| `image_annot_set_sector()` | REQ-ANNOT-003, REQ-ANNOT-005, REQ-HEX-026 | `image_annot.c` |
| `image_annot_get_sector()` | REQ-ANNOT-003, REQ-HEX-026 | `image_annot.c` |
| `image_annot_save()` | REQ-ANNOT-004, REQ-HEX-027 | `image_annot.c` |
| `image_annot_load()` | REQ-ANNOT-004, REQ-HEX-027 | `image_annot.c` |

---

### 2.20 Execution Engine — `exec.h` / `exec_mon.h` / `exec_cpu.h` / `exec_mem.h` / `exec_asm.h`

> Design ref: CLAUDE.md §6 (UC25A, UC25B); depends on `cpu.h`, `ST.h`, `disassemble.h`, `gui.h`.
> Parent UFR: UFR-EXE-008, UFR-CON-090.

| ID            | Software Requirement                                                                                                                                                                    | Parent UFR   | Status    | UC     |
|---------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|--------------|-----------|--------|
| REQ-EXE-020   | `exec_init(ptMachine)` shall store the machine pointer in module state and set the inited flag; it shall return ST_ERROR if ptMachine is NULL. Impl: `exec_init()` | UFR-EXE-008 | ✓ UC25A | UC25A |
| REQ-EXE-021   | `exec_open(szProg, uiLoadAddr)` shall create the session mutex, call `cpu_init()` + override PC=uiLoadAddr and SSP=ST_LOAD_BASE−2, open the monitor, CPU-register, memory-dump, disassembly and screen windows (in that order), and start the execution thread in PAUSED state; it shall return ST_ERROR if the engine is not initialised or any GUI window fails to open. Impl: `exec_open()` | UFR-EXE-008, UFR-EXE-012 | ✓ UC27 | UC25A..UC27 |
| REQ-EXE-022   | `exec_close()` shall signal the exec thread via bQuitReq under ptMutex, join the thread, close all five execution-view windows (monitor, CPU, memory, disassembly, screen), and destroy the mutex; it shall be safe to call when no session is open. Impl: `exec_close()` | UFR-EXE-008, UFR-EXE-012 | ✓ UC27 | UC25A..UC27 |
| REQ-EXE-023   | `exec_is_open()` shall return ST_TRUE only during the interval between a successful `exec_open()` and its matching `exec_close()`; it shall return ST_FALSE before init, after shutdown, and after a failed `exec_open()`. Impl: `exec_is_open()` | UFR-EXE-008 | ✓ UC25A | UC25A |
| REQ-EXE-024   | `exec_get_state()` shall return the `exec_state_t*` pointer when a session is open; it shall return NULL otherwise. Callers must hold ptMutex before accessing any field. Impl: `exec_get_state()` | UFR-EXE-008 | ✓ UC25A | UC25A |
| REQ-EXE-025   | All request functions (`exec_step_request`, `exec_run_request`, `exec_pause_request`, `exec_stop_request`, `exec_quit_request`) shall return ST_ERROR when no session is open; when open, they shall set the corresponding flag under ptMutex. Impl: `exec_step/run/pause/stop/quit_request()` | UFR-EXE-008 | ✓ UC25A | UC25A |
| REQ-EXE-026   | `exec_bp_toggle(uiAddr)` shall remove uiAddr if it is already in the breakpoint list; otherwise add it if EXEC_BP_MAX is not exceeded; it shall return ST_ERROR when no session is open or the list is full on add. Impl: `exec_bp_toggle()` | UFR-EXE-008 | ✓ UC25A | UC25A |
| REQ-EXE-027   | `exec_bp_clear()` shall set iBPCount to 0 under ptMutex; it shall return ST_ERROR when no session is open. Impl: `exec_bp_clear()` | UFR-EXE-008 | ✓ UC25A | UC25A |
| REQ-EXE-028   | The CPU execution thread shall execute up to EXEC_QUANTUM=200 instructions per RUN-mode slice; exactly one instruction in STEP mode; after each instruction it shall check all breakpoints and transition to PAUSED if a match is found; it shall update tCpuSnap and szNextDisasm under ptMutex and call gui_invalidate() on all open execution-view windows (monitor, CPU, memory, disassembly, screen). Impl: `exec_thread_fn()` | UFR-EXE-008, UFR-EXE-012 | ✓ UC27 | UC25A, UC27 |
| REQ-EXE-029   | `exec_mem_open(pptView)` shall return ST_ERROR if pptView is NULL or no session is active (`exec_get_state()` returns NULL); on success it shall allocate an `exec_mem_view_t`, initialise `uiMemBase` to PC & ~0xF, and open a `GUI_WND_EXEC_MEM` window. `exec_mem_close(pptView)` shall return ST_ERROR if pptView is NULL; it shall return ST_NO_ERROR (no-op) if *pptView is already NULL. Impl: `exec_mem_open()`, `exec_mem_close()` | UFR-EXE-008 | ✓ UC25B | UC25B |
| REQ-EXE-030   | The memory-dump view shall render 16 bytes per row as hex pairs and printable ASCII; the row whose address equals (PC & ~0xF) shall be highlighted yellow; when PC moves outside the visible region the view shall auto-snap `uiMemBase` to (PC & ~0xF); UP/DOWN shall scroll by 16 bytes, PgUp/PgDn by one page, HOME shall snap to the PC row. Impl: `exec_mem_render()` | UFR-EXE-008 | ✓ UC25B | UC25B |
| REQ-EXE-031   | `exec_asm_open(pptView)` shall return ST_ERROR if pptView is NULL or no session is active; on success it shall allocate an `exec_asm_view_t`, initialise `uiAsmBase` to the current PC, and open a `GUI_WND_EXEC_ASM` window. `exec_asm_close(pptView)` shall return ST_ERROR if pptView is NULL; it shall return ST_NO_ERROR (no-op) if *pptView is already NULL. Impl: `exec_asm_open()`, `exec_asm_close()` | UFR-EXE-008 | ✓ UC25B | UC25B |
| REQ-EXE-032   | The disassembly view shall decode instructions forward from `uiAsmBase` via `disasm_one()`; each line shall display address, raw opcode word(s) and the mnemonic string; the line matching PC shall be highlighted yellow; when PC is not visible the view shall auto-snap `uiAsmBase` to PC; UP moves backward one instruction using `exec_asm_prev_insn()`, DOWN advances one instruction; PgUp/PgDn scroll by one page; key 'F' snaps to PC. Impl: `exec_asm_render()`, `exec_asm_prev_insn()` | UFR-EXE-008 | ✓ UC25B | UC25B |

**Function table — `exec.h`:**

| Function | REQ | Impl. |
|---|---|---|
| `exec_init()` | REQ-EXE-020 | `exec.c` |
| `exec_shutdown()` | REQ-EXE-022 | `exec.c` |
| `exec_open()` | REQ-EXE-021 | `exec.c` |
| `exec_close()` | REQ-EXE-022 | `exec.c` |
| `exec_is_open()` | REQ-EXE-023 | `exec.c` |
| `exec_get_state()` | REQ-EXE-024 | `exec.c` |
| `exec_step_request()` | REQ-EXE-025 | `exec.c` |
| `exec_run_request()` | REQ-EXE-025 | `exec.c` |
| `exec_pause_request()` | REQ-EXE-025 | `exec.c` |
| `exec_stop_request()` | REQ-EXE-025 | `exec.c` |
| `exec_quit_request()` | REQ-EXE-025 | `exec.c` |
| `exec_bp_toggle()` | REQ-EXE-026 | `exec.c` |
| `exec_bp_clear()` | REQ-EXE-027 | `exec.c` |
| `exec_thread_fn()` (internal) | REQ-EXE-028 | `exec.c` |
| `exec_mon_open()` / `exec_mon_close()` | REQ-EXE-021, REQ-EXE-022 | `exec_mon.c` |
| `exec_cpu_open()` / `exec_cpu_close()` | REQ-EXE-021, REQ-EXE-022 | `exec_cpu.c` |
| `exec_mem_open()` / `exec_mem_close()` | REQ-EXE-029, REQ-EXE-030 | `exec_mem.c` |
| `exec_asm_open()` / `exec_asm_close()` | REQ-EXE-031, REQ-EXE-032 | `exec_asm.c` |

---

### 2.21 Shifter Video Rendering Engine — `shifter.h`

> Design ref: CLAUDE.md §6 (UC26); depends on `ST.h` (st_machine_t, ST_RES_*, auPalette[]).
> Parent UFR: UFR-EXE-011.

| ID            | Software Requirement                                                                                                                                                                                                                                            | Parent UFR   | Status   | UC    |
|---------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|--------------|----------|-------|
| REQ-VID-001   | `shifter_palette_to_rgb(uiColor)` shall decode a 16-bit ST colour word (bits [10:8]=R, [6:4]=G, [2:0]=B, 3 bits each) and return a 32-bit value 0x00RRGGBB; each 3-bit channel `n` shall be scaled to 8 bits by `(n * 255) / 7`. Impl: `shifter_palette_to_rgb()` | UFR-EXE-011 | ✓ UC26 | UC26 |
| REQ-VID-002   | `shifter_screen_size(uiRes, piWidth, piHeight)` shall set *piWidth/*piHeight to 320/200 for ST_RES_LOW, 640/200 for ST_RES_MED, 640/400 for ST_RES_HIGH, and 0/0 for any unknown value. Impl: `shifter_screen_size()` | UFR-EXE-011 | ✓ UC26 | UC26 |
| REQ-VID-003   | `shifter_render(ptMachine, auPixels, uiPixelCount, piWidth, piHeight)` shall decode the frame buffer at `ptMachine->aRam[uiScreenBase]` (32,000 bytes) into a flat row-major RGB32 pixel array using `auPalette[]` and `uiResolution`; bitplane interleaving: for each 16-pixel group, pixel p uses bit (15−p) of each plane word (MSB first); low res uses 4 planes (8 bytes/group, 20 groups/row), med res 2 planes (4 bytes/group, 40 groups/row), high res 1 plane (2 bytes/group, 40 groups/row). Impl: `shifter_render()`, `render_low()`, `render_med()`, `render_high()` | UFR-EXE-011 | ✓ UC26 | UC26 |
| REQ-VID-004   | `shifter_render()` shall return ST_ERROR if any of ptMachine, auPixels, piWidth, piHeight is NULL; if uiPixelCount < width*height; if uiResolution is unknown (width==0); or if uiScreenBase + 32000 > ST_RAM_SIZE. On success it shall set *piWidth/*piHeight and return ST_NO_ERROR. Impl: `shifter_render()` | UFR-EXE-011 | ✓ UC26 | UC26 |

**Function table — `shifter.h`:**

| Function | REQ | Impl. |
|---|---|---|
| `shifter_palette_to_rgb()` | REQ-VID-001 | `shifter.c` |
| `shifter_screen_size()` | REQ-VID-002 | `shifter.c` |
| `shifter_render()` | REQ-VID-003, REQ-VID-004 | `shifter.c` |
| `render_low()` (internal) | REQ-VID-003 | `shifter.c` |
| `render_med()` (internal) | REQ-VID-003 | `shifter.c` |
| `render_high()` (internal) | REQ-VID-003 | `shifter.c` |

---

### 2.22 Screen Emulation View — `exec_screen.h` / `renderer.h`

> Parent UFR: UFR-EXE-012.

| REQ ID        | Requirement                                                                                                                                              | Parent UFR    | Status   | UC    |
|---------------|----------------------------------------------------------------------------------------------------------------------------------------------------------|---------------|----------|-------|
| REQ-SCR-001   | `exec_screen_open(pptView)` shall return ST_ERROR if pptView is NULL or `exec_get_state()` returns NULL (no active session); on success it shall allocate an `exec_screen_view_t` (heap, ~1 MB for `auPixels[SHIFTER_MAX_PIXELS]`), open a `GUI_WND_EXEC_SCR` window of size 640×400 and store the window handle in `*pptView->hWnd`. `exec_screen_close(pptView)` shall return ST_ERROR if pptView is NULL; if *pptView is NULL it shall return ST_NO_ERROR (no-op). Impl: `exec_screen_open()`, `exec_screen_close()` | UFR-EXE-012 | ✓ UC27 | UC27 |
| REQ-SCR-002   | `exec_screen_render()` shall call `shifter_render(ptState->ptMachine, auPixels, SHIFTER_MAX_PIXELS, &iSrcW, &iSrcH)` without holding the mutex (same benign-race contract as exec_mem reads `aRam[]`); on success it shall blit the pixel buffer via `renderer_draw_bitmap()` scaled to the window dimensions with aspect-ratio preservation (black borders) and nearest-neighbour interpolation; when `shifter_render()` fails or returns zero dimensions it shall display a centred "IDLE" or "HALTED" text. Impl: `exec_screen_render()` | UFR-EXE-012 | ✓ UC27 | UC27 |
| REQ-SCR-003   | The screen view event handler shall: on `GUI_EVT_PAINT`, create the renderer on first call and invoke `exec_screen_render()`; on `GUI_EVT_RESIZE`, call `renderer_resize()`; on `GUI_EVT_KEY_DOWN` with ESC (char=27), call `gui_request_close()`; on `GUI_EVT_CLOSE`, call `renderer_destroy()`. Impl: `exec_screen_event_cb()` | UFR-EXE-012 | ✓ UC27 | UC27 |
| REQ-RND-008   | `renderer_draw_bitmap(hCtx, pPixels, iSrcW, iSrcH, ptDest)` shall return ST_ERROR if hCtx, pPixels or ptDest is NULL, or if iSrcW≤0 or iSrcH≤0; otherwise it shall forward to `renderer_platform_draw_bitmap()`. Impl: `renderer_draw_bitmap()` | UFR-EXE-012 | ✓ UC27 | UC27 |
| REQ-RND-009   | `renderer_platform_draw_bitmap()` on Windows shall create an `ID2D1Bitmap` with `DXGI_FORMAT_B8G8R8A8_UNORM` + `D2D1_ALPHA_MODE_IGNORE` (shifter output `0x00RRGGBB` maps to bytes [B,G,R,0x00] — correct BGRA layout; alpha 0x00 is ignored so pixels render fully opaque); draw it via `DrawBitmap` with `D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR`; release the bitmap after drawing; return ST_ERROR on `CreateBitmap` failure. Impl: `renderer_platform_draw_bitmap()` in `win/win_D2D.c` | UFR-EXE-012 | ✓ UC27 | UC27 |

**Function table — `exec_screen.h` / `renderer.h` (UC27 additions):**

| Function | REQ | Impl. |
|---|---|---|
| `exec_screen_open()` | REQ-SCR-001 | `exec_screen.c` |
| `exec_screen_close()` | REQ-SCR-001 | `exec_screen.c` |
| `exec_screen_render()` (internal) | REQ-SCR-002 | `exec_screen.c` |
| `exec_screen_event_cb()` (internal) | REQ-SCR-003 | `exec_screen.c` |
| `renderer_draw_bitmap()` | REQ-RND-008 | `renderer.c` |
| `renderer_platform_draw_bitmap()` | REQ-RND-009 | `win/win_D2D.c` |

---

### §2.23 Line-A Trap Dispatcher (UC28)

> Parent UFR: UFR-EXE-013 (§1.10)

| REQ ID        | Requirement                                                                                                                                                                                                                                                                     | UFR           | UC Status     | Impl. |
|---------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|---------------|---------------|-------|
| REQ-LNA-001   | `linea_init(ptMachine)` shall zero the `LINEA_BLOCK_SIZE` byte region at `[LINEA_PARAM_ADDR - LINEA_PARAM_NEG_SIZE .. LINEA_PARAM_ADDR + 31]` in ST RAM, then write the Line-A parameter block fields derived from `ptMachine->uiResolution` and `ptMachine->uiScreenBase`; it shall return ST_ERROR if `ptMachine` is NULL or the block area exceeds ST_RAM_SIZE. Impl: `linea_init()` | UFR-EXE-013 | ✓ UC28 | UC28 |
| REQ-LNA-002   | The negative-offset fields in the Line-A parameter block shall be set as follows for each resolution: low-res (ST_RES_LOW): V_PLANES=4, V_LIN_WR=160, V_CEL_HT=8, V_CEL_MX=39, V_CEL_MY=24, V_CEL_WR=1280; med-res (ST_RES_MED): V_PLANES=2, V_LIN_WR=160, V_CEL_MX=79, V_CEL_MY=24; high-res (ST_RES_HIGH): V_PLANES=1, V_LIN_WR=80, V_CEL_MX=79, V_CEL_MY=49; V_BAS_AD (long) shall always equal `ptMachine->uiScreenBase`. All values written big-endian into `ptMachine->aRam[]`. Impl: `linea_init()` | UFR-EXE-013 | ✓ UC28 | UC28 |
| REQ-LNA-003   | `linea_dispatch(ptCpu, ptMachine, uiOpcode)` shall return ST_ERROR if `ptCpu` or `ptMachine` is NULL; otherwise it shall extract the function number from `uiOpcode & 0x00FF` and dispatch: $00 (LINEA_INIT) calls `linea_init()` and sets `ptCpu->auAn[0] = LINEA_PARAM_ADDR`; $01 (PUT_PIXEL) calls `linea_do_put_pixel()` (UC29); $02 (GET_PIXEL) is stubbed (sets D0=0); all other function numbers are stubbed with LOG_TODO; all stubs return ST_NO_ERROR. Impl: `linea_dispatch()` | UFR-EXE-013 | ✓ UC29 | UC28/29 |
| REQ-LNA-004   | `cpu_step()` shall dispatch opcodes with top nibble 0xA to `linea_dispatch()` (not LOG_TODO); opcodes with top nibble 0xF shall call `cpu_raise_exception(ptCpu, ptMachine, CPU_VEC_LINE_F)`. Both paths return ST_NO_ERROR on success. Impl: dispatch switch in `cpu_step()` | UFR-EXE-013 | ✓ UC28 | UC28 |

**Function table — `linea.h` (UC28):**

| Function | REQ | Impl. |
|---|---|---|
| `linea_init()` | REQ-LNA-001, REQ-LNA-002 | `linea.c` |
| `linea_dispatch()` | REQ-LNA-003 | `linea.c` |
| `cpu_step()` (case 0xA/0xF update) | REQ-LNA-004 | `CPU.c` |

---

### §2.24 TOS Minimal Dispatcher (UC29)

> Parent UFR: UFR-EXE-014 (§1.10)

| REQ ID        | Requirement                                                                                                                                                                                                                                                                     | UFR           | UC Status     | Impl. |
|---------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|---------------|---------------|-------|
| REQ-TOS-001   | `tos_gemdos(ptCpu, ptMachine)` shall return ST_ERROR if either pointer is NULL; otherwise it shall read the GEMDOS function number from the user stack (`st_read_word(ptMachine, ptCpu->auAn[7], &uiFn)`), and dispatch: fn=0 (Pterm0) and fn=76 (Pterm) shall set `ptCpu->eState = CPU_STATE_STOPPED` and `ptCpu->auDn[0] = exit_code`; all other function numbers shall emit LOG_TODO and set D0=0. All paths return ST_NO_ERROR on success. Impl: `tos_gemdos()` | UFR-EXE-014 | ✓ UC29 | UC29 |
| REQ-TOS-002   | `tos_xbios(ptCpu, ptMachine)` shall return ST_ERROR if either pointer is NULL; otherwise it shall read the XBIOS function number from SP and dispatch: fn=37 (Vsync) is a no-op; fn=5 (Setpalette) reads a long palette pointer from SP+2 and copies 16 ST colour words to `0xFF8240–0xFF825E` via `st_write_word()`; fn=7 (Setcolor) reads word index from SP+2 and word colour from SP+4 and writes to `0xFF8240 + idx*2` (index 0..15, OOB → LOG_ERROR, no write); fn=3 (Setscreen) reads long physbase from SP+2 and word rez from SP+10; if physbase ≠ 0xFFFFFFFF updates screen base bytes at `0xFF8201/0xFF8203/0xFF820D`; if rez ≠ 0xFFFF writes rez byte to `0xFF8260`. All paths set D0=0 and return ST_NO_ERROR. Impl: `tos_xbios()` | UFR-EXE-014 | ✓ UC29 | UC29 |
| REQ-TOS-003   | `cpu_step()` shall intercept TRAP #1 before `cpu_raise_exception()` and route to `tos_gemdos()`; similarly TRAP #14 shall route to `tos_xbios()`. All other TRAP #n continue to `cpu_raise_exception()`. Impl: TRAP dispatch block in `cpu_step()` | UFR-EXE-014 | ✓ UC29 | UC29 |
| REQ-TOS-004   | `linea_dispatch()` $A001 (PUT_PIXEL) shall write one pixel to the bitplane frame buffer in ST RAM using register convention D0.w=color index (0–15), D1.w=y, D2.w=x; for each bitplane plane p (0..planes-1), the bit at column x in the interleaved plane word shall be set if (color>>p)&1, cleared otherwise; out-of-bounds coordinates (x<0, x≥width, y<0, y≥height) shall be silently ignored (no RAM write, ST_NO_ERROR). Impl: `linea_do_put_pixel()` in `linea.c` | UFR-EXE-014 | ✓ UC29 | UC29 |

**Function table — `tos.h` (UC29):**

| Function | REQ | Impl. |
|---|---|---|
| `tos_gemdos()` | REQ-TOS-001 | `tos.c` |
| `tos_xbios()` | REQ-TOS-002 | `tos.c` |
| `cpu_step()` (TRAP #1/#14 intercept) | REQ-TOS-003 | `CPU.c` |
| `linea_do_put_pixel()` (internal) | REQ-TOS-004 | `linea.c` |

---

### §2.25 DEVPAC3 Assembler Infrastructure (UC30A)

> Parent UFR: UFR-ASM-001, UFR-ASM-002 (§1.11)

| REQ ID        | Requirement                                                                                                                                                                                                                                                                     | UFR           | UC Status     | Impl. |
|---------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|---------------|---------------|-------|
| REQ-AS-001    | `as_init(ptCtx, szSrc, szOut, bReloc)`, `as_assemble(ptCtx)`, and `as_shutdown(ptCtx)` shall each return ST_ERROR immediately when any pointer parameter is NULL, without modifying any state. Impl: guard at function entry in `as.c` | UFR-ASM-001 | ✓ UC30A | UC30A |
| REQ-AS-002    | `as_assemble()` shall return ST_ERROR and set `ptCtx->uiErrorCount > 0` when the source file is absent or cannot be opened. Impl: `as_read_source()` in `as.c` | UFR-ASM-001 | ✓ UC30A | UC30A |
| REQ-AS-003    | `as_assemble()` on a valid DEVPAC3 source file with no instructions (directives only) shall return ST_NO_ERROR, set `ptCtx->pBinary != NULL`, `ptCtx->uiBinaryLen > 28`, and `ptCtx->uiErrorCount == 0`. Impl: `as_do_pass()` × 2 + `as_write_prg()` in `as.c` | UFR-ASM-001 | ✓ UC30A | UC30A |
| REQ-AS-004    | The PRG binary produced by `as_assemble()` shall begin with a 28-byte header in the format: bytes[0..1]=0x601A (magic, big-endian), bytes[2..5]=text_size (BE u32), bytes[6..9]=data_size (BE u32), bytes[10..13]=bss_size (BE u32), bytes[14..17]=sym_size=0, bytes[18..21]=reserved=0, bytes[22..25]=flags=0, bytes[26..27]=abs_flag (0x0000 if relocatable). Impl: `as_write_prg()` in `as.c` | UFR-ASM-002 | ✓ UC30A | UC30A |
| REQ-AS-005    | `DC.B`, `DC.W`, and `DC.L` directives shall emit values in big-endian byte order into the current section buffer during pass 2; character literals (e.g. `'H'`) shall emit their ASCII value as a single byte for DC.B. Impl: `as_do_dc()` in `as.c` | UFR-ASM-001 | ✓ UC30A | UC30A |
| REQ-AS-006    | `DS.B`, `DS.W`, and `DS.L` directives shall reserve zero-initialised space (count×size bytes) in the current section, incrementing the section PC without emitting non-zero bytes; `DS.*` in the BSS section shall never emit any bytes. Section data_size = total bytes emitted to data; bss_size = total bytes reserved in BSS. Impl: `as_do_ds()` in `as.c` | UFR-ASM-001 | ✓ UC30A | UC30A |
| REQ-AS-007    | The `EVEN` directive shall pad the current section to the next word boundary by emitting one zero byte if the current PC is odd; it shall be a no-op when PC is already even. Impl: `as_do_directive()` EVEN case in `as.c` | UFR-ASM-001 | ✓ UC30A | UC30A |
| REQ-AS-008    | `DS.*` in `.text` or `.data` sections shall emit zero bytes equal to count×size, reserving space in the section buffer; the bytes must be zero-initialised and accessible in `ptCtx->pBinary` after assembly. Impl: `as_do_ds()` pass 2 in `as.c` | UFR-ASM-001 | ✓ UC30A | UC30A |
| REQ-AS-009    | `as_shutdown()` shall free all heap allocations (`pBinary`, internal buffers, symbol table) and zero the `as_context_t` fields `pBinary` and `uiBinaryLen`; subsequent access to `ptCtx->pBinary` shall yield NULL. Impl: `as_shutdown()` in `as.c` | UFR-ASM-001 | ✓ UC30A | UC30A |
| REQ-AS-010    | An unrecognised mnemonic in the mnemonic field of a source line shall cause `as_assemble()` to return ST_ERROR with `ptCtx->uiErrorCount > 0` and a non-empty error message in `ptCtx->ptErrors[0].szMsg`. Impl: unknown-mnemonic branch in `as_do_pass()` | UFR-ASM-001 | ✓ UC30A | UC30A |
| REQ-AS-011    | The `EQU` directive shall bind the label-field symbol to the absolute value of the operand expression; the symbol shall resolve correctly when referenced in subsequent `DC.W` or `DC.L` directives in the same or any section. Impl: `as_do_equ()` + `as_eval()` in `as.c` | UFR-ASM-001 | ✓ UC30A | UC30A |
| REQ-AS-012    | When `as_init()` is called with `bRelocatable=ST_FALSE`, the PRG header field at byte offset 26 (abs_flag) shall be non-zero; when `bRelocatable=ST_TRUE`, that field shall be 0x0000. Impl: `uiAbsFlag` in `as_write_prg()` | UFR-ASM-002 | ✓ UC30A | UC30A |

**Function table — `as.h` (UC30A):**

| Function | REQ | Impl. |
|---|---|---|
| `as_init()` | REQ-AS-001 | `as.c` |
| `as_assemble()` | REQ-AS-001..012 | `as.c` |
| `as_shutdown()` | REQ-AS-001, REQ-AS-009 | `as.c` |

---

### §2.26 DEVPAC3 Assembler — EA Encoder + MOVE family (UC30B)

> Parent UFR: UFR-ASM-003, UFR-ASM-004 (§1.12)

| REQ ID        | Requirement                                                                                                                                                                                                                                                                     | UFR           | UC Status     | Impl. |
|---------------|---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|---------------|---------------|-------|
| REQ-AS-013    | `as_parse_ea()` shall recognise all 12 68000 addressing modes: Dn (mode 0), An (mode 1), (An) (mode 2), (An)+ (mode 3), -(An) (mode 4), d16(An) (mode 5), d8(An,Xn) (mode 6), ABS.W (mode 7 sub-reg 0), ABS.L (mode 7/1), PC_DISP (7/2), PC_IDX (7/3), IMM (7/4). Any other input shall cause the function to report ST_ERROR. Impl: `as_parse_ea()` in `as.c` | UFR-ASM-004 | ✓ UC30B | UC30B |
| REQ-AS-014    | `as_encode_moveq()` shall restrict the destination to Dn registers (mode 0); an An or memory destination shall cause `as_assemble()` to return ST_ERROR with `uiErrorCount > 0`. Impl: `as_encode_moveq()` in `as.c` | UFR-ASM-004 | ✓ UC30B | UC30B |
| REQ-AS-015    | `as_encode_lea()` shall restrict the destination to An registers (mode 1); any Dn or memory destination shall cause ST_ERROR. Impl: `as_encode_lea()` in `as.c` | UFR-ASM-004 | ✓ UC30B | UC30B |
| REQ-AS-016    | The MOVE.B/W/L encoder shall produce a 16-bit opcode with size in bits 13-12 (B=0x01, L=0x02, W=0x03), source EA in bits 5-0 (`mode<<3\|reg`), and destination EA in reversed order (bits 8-6 = dst_mode, bits 11-9 = dst_reg). All src/dst EA modes except An as destination (illegal for MOVE.B/W) shall be supported. Impl: `as_encode_move()` in `as.c` | UFR-ASM-004 | ✓ UC30B | UC30B |
| REQ-AS-017    | The MOVEA.W/L encoder shall place the destination An register in bits 11-9 (mode 001 implicit); size W→0x3040 base, L→0x2040 base. Impl: `as_encode_move()` in `as.c` | UFR-ASM-004 | ✓ UC30B | UC30B |
| REQ-AS-018    | The assembler shall strip any trailing `\r` from source lines during both passes, so that CRLF sources (`\r\n`) produce bit-identical binary output to LF sources (`\n`). Impl: CR strip in `as_do_pass()` line extraction in `as.c` | UFR-ASM-003 | ✓ UC30B | UC30B |
| REQ-AS-019    | The assembled `.text` section shall survive a disassemble→reassemble round-trip: applying `disasm_range()` to the `.text` bytes, writing the resulting DEVPAC3 mnemonics and operands to a CRLF `.S` file, and reassembling that file shall produce a `.text` section byte-identical to the original. Impl: `disasm_range()` in `disassemble.c` + `as_assemble()` in `as.c` | UFR-ASM-004 | ✓ UC30B | UC30B |
| REQ-AS-020    | MOVEQ with an immediate byte value whose bit 7 is set (0x80–0xFF) shall encode the value as its 8-bit two's-complement literal. `disasm_one()` applied to such an opcode shall output the immediate as signed decimal (e.g. `#-1`) rather than unsigned hex (`#$FF`), avoiding DEVPAC3 sign-extension warnings on ATARI ST. Impl: `disasm_moveq()` in `disassemble.c` | UFR-ASM-004 | ✓ UC30B | UC30B |

**Function table — `as.h` (UC30B additions):**

| Function | REQ | Impl. |
|---|---|---|
| `as_parse_ea()` (internal) | REQ-AS-013 | `as.c` |
| `as_encode_move()` (internal) | REQ-AS-016, REQ-AS-017 | `as.c` |
| `as_encode_moveq()` (internal) | REQ-AS-014 | `as.c` |
| `as_encode_lea()` (internal) | REQ-AS-015 | `as.c` |
| `as_encode_clr()` (internal) | REQ-AS-013 | `as.c` |
| `as_encode_swap()` (internal) | REQ-AS-013 | `as.c` |
| `disasm_moveq()` (internal) | REQ-AS-020 | `disassemble.c` |

---

### §2.27 DEVPAC3 Assembler — ALU + Control Flow (UC30C)

> Parent UFR: UFR-ASM-005 (§1.12)

| REQ | Description | UFR | Status | Impl. |
|-----|-------------|-----|--------|-------|
| REQ-AS-021    | `as_encode_alu_binary()` for ADD/SUB/AND/OR shall detect direction from operand types: destination Dn → direction=0 (EA→Dn); source Dn → direction=1 (Dn→EA); neither Dn → ST_ERROR. Opcode: `base \| (Dn<<9) \| (dir<<8) \| (sz<<6) \| MMMRRR`. Impl: `as_encode_alu_binary()` in `as.c` | UFR-ASM-005 | ✓ UC30C | UC30C |
| REQ-AS-022    | `as_encode_cmp()` shall always use direction=0 (EA→Dn); destination must be Dn (mode 0); opcode base 0xB000. Non-Dn destination → ST_ERROR. Impl: `as_encode_cmp()` in `as.c` | UFR-ASM-005 | ✓ UC30C | UC30C |
| REQ-AS-023    | `as_encode_eor()` shall always use direction=1 (Dn→EA); source must be Dn (mode 0); opcode base 0xB000 with direction bit (bit 8) set. Non-Dn source → ST_ERROR. Impl: `as_encode_eor()` in `as.c` | UFR-ASM-005 | ✓ UC30C | UC30C |
| REQ-AS-024    | Immediate ALU (ADDI=0x0600, SUBI=0x0400, CMPI=0x0C00, ANDI=0x0200, ORI=0x0000, EORI=0x0A00) shall emit opcode `op_bits \| (sz<<6) \| MMMRRR` followed by immediate: .B→16-bit (upper byte 0), .W→16-bit, .L→32-bit. Non-IMM source → ST_ERROR. **Special case (UC30E):** when destination is `CCR`, emit `op_bits \| 0x003C` (MMMRRR=0x3C forced, .B forced) + 16-bit immediate — no destination extension word; when destination is `SR`, emit `op_bits \| 0x007C` (MMMRRR=0x3C with .W size bit set) + 16-bit immediate — no destination extension word. Impl: `as_encode_imm_alu()` in `as.c` | UFR-ASM-005 | ✓ UC30C/UC30E | UC30C/UC30E |
| REQ-AS-025    | ADDQ/SUBQ shall accept immediate 1–8; value 8 encodes as data bits 000 (hardware interprets 000 as 8 per MC68000 PRM §3). Values outside 1–8 → ST_ERROR. Opcode: `0x5000 \| (data&7)<<9 \| Q<<8 \| sz<<6 \| MMMRRR` (Q=0 ADDQ, Q=1 SUBQ). Impl: `as_encode_addq_subq()` in `as.c` | UFR-ASM-005 | ✓ UC30C | UC30C |
| REQ-AS-026    | NEG (base 0x4400), NOT (0x4600), TST (0x4A00) shall emit `base \| (sz<<6) \| MMMRRR`. EXT.W Dn → 0x4880\|Rn; EXT.L Dn → 0x48C0\|Rn; EXT requires Dn operand and .W or .L suffix. Impl: `as_encode_unary()`, `as_encode_ext()` in `as.c` | UFR-ASM-005 | ✓ UC30C | UC30C |
| REQ-AS-027    | Implied opcodes: NOP=0x4E71, RTS=0x4E75, RTR=0x4E77, RTE=0x4E73. STOP emits 0x4E72 + 16-bit SR operand. TRAP #n (0≤n≤15) emits 0x4E40\|n; n outside 0–15 → ST_ERROR. JMP/JSR emit `base\|MMMRRR` + EA extension (JMP=0x4EC0, JSR=0x4E80). LINK An,#d16 emits 0x4E50\|An + sign-extended d16. UNLK An emits 0x4E58\|An. Impl: `as_encode_implied()`, `as_encode_stop()`, `as_encode_trap()`, `as_encode_jmp_jsr()`, `as_encode_link()`, `as_encode_unlk()` in `as.c` | UFR-ASM-005 | ✓ UC30C | UC30C |
| REQ-AS-028    | BRA/BSR/Bcc (14 conditions HI/LS/CC/CS/NE/EQ/VC/VS/PL/MI/GE/LT/GT/LE; aliases BHS=BCC, BLO=BCS) shall assemble in long form (4 bytes): opword `0x6000\|(cc<<8)` + 16-bit signed displacement = target−(opword_addr+2). Pass 1 advances PC by 4 without displacement resolution. Pass 2 reports ST_ERROR if label is undefined or displacement is outside [−32768, 32767]. Impl: `as_encode_branch()`, `g_as_aBcc[]`, `as_bcc_code()` in `as.c` | UFR-ASM-005 | ✓ UC30C | UC30C |

**Function table — `as.h` (UC30C additions):**

| Function | REQ | Impl. |
|---|---|---|
| `as_encode_alu_binary()` (internal) | REQ-AS-021 | `as.c` |
| `as_encode_cmp()` (internal) | REQ-AS-022 | `as.c` |
| `as_encode_eor()` (internal) | REQ-AS-023 | `as.c` |
| `as_encode_imm_alu()` (internal) | REQ-AS-024 | `as.c` |
| `as_encode_addq_subq()` (internal) | REQ-AS-025 | `as.c` |
| `as_encode_unary()` (internal) | REQ-AS-026 | `as.c` |
| `as_encode_ext()` (internal) | REQ-AS-026 | `as.c` |
| `as_encode_branch()` (internal) | REQ-AS-028 | `as.c` |
| `as_bcc_code()` (internal) | REQ-AS-028 | `as.c` |
| `as_encode_implied()` (internal) | REQ-AS-027 | `as.c` |
| `as_encode_stop()` (internal) | REQ-AS-027 | `as.c` |
| `as_encode_trap()` (internal) | REQ-AS-027 | `as.c` |
| `as_encode_jmp_jsr()` (internal) | REQ-AS-027 | `as.c` |
| `as_encode_link()` (internal) | REQ-AS-027 | `as.c` |
| `as_encode_unlk()` (internal) | REQ-AS-027 | `as.c` |

---

### §2.28 DEVPAC3 Assembler — Instruction Set Completion (UC30D)

> Parent UFR: UFR-ASM-006 (§1.12)

| REQ | Description | UFR | Status | Impl. |
|-----|-------------|-----|--------|-------|
| REQ-AS-029 | `as_encode_shift()` shall encode ASL/ASR (TT=0), LSL/LSR (TT=1), ROXL/ROXR (TT=2), ROL/ROR (TT=3) using opword `1110 CCC D SS I TT RRR`. Immediate count 1–8 (count 8 encodes as CCC=000, I=0); register count Dn (CCC=reg, I=1). Destination must be Dn; count outside 1–8 or non-Dn destination → ST_ERROR. Impl: `as_encode_shift()` in `as.c` | UFR-ASM-006 | ✓ UC30D | UC30D |
| REQ-AS-030 | `as_encode_bitop()` shall encode BTST (TT=0), BCHG (TT=1), BCLR (TT=2), BSET (TT=3). Dynamic form (Dn source): `0000 nnn 1 TT MMMRRR` + destination EA extension words. Static form (#imm source): `0000 100 1 TT MMMRRR` + extension word 0x00nn + destination EA extension words. **Both forms must call `as_ea_emit(&tDst, 'B', ...)` after the opword bytes** to emit displacement, absolute address, or index extension words when the destination EA requires them (AN_DISP, AN_IDX, ABS_W, ABS_L). Static bit# > 31 for Dn destination → ST_ERROR. **(UC30E fix applied)** Impl: `as_encode_bitop()` in `as.c` | UFR-ASM-006 | ✓ UC30D/UC30E | UC30D/UC30E |
| REQ-AS-031 | `as_parse_reglist()` shall parse a DEVPAC3 register list string (e.g. `D0-D7/A0-A6`) and return a 16-bit mask with bit 0=D0…bit 7=D7, bit 8=A0…bit 15=A7. `as_reverse_regmask()` shall bit-reverse all 16 positions of a mask (D0=bit0 ↔ bit15, A7=bit15 ↔ bit0) for use with predecrement MOVEM stores. Impl: `as_parse_reglist()`, `as_reverse_regmask()` in `as.c` | UFR-ASM-006 | ✓ UC30D | UC30D |
| REQ-AS-032 | `as_encode_movem()` shall encode MOVEM.W/L. Store to `-(An)`: opword `0100 1000 1 S MMMRRR` + reversed mask. Load from `(An)+`: opword `0100 1100 1 S MMMRRR` + normal mask. Direction detected from operand types (reglist in src → store, reglist in dst → load). Invalid reglist → ST_ERROR. Impl: `as_encode_movem()` in `as.c` | UFR-ASM-006 | ✓ UC30D | UC30D |
| REQ-AS-033 | `as_encode_adda_suba()` shall encode ADDA.W (ooo=3) and ADDA.L (ooo=7) with base 0xD000; SUBA.W (ooo=3) and SUBA.L (ooo=7) with base 0x9000. Opword: `base \| (An<<9) \| (ooo<<6) \| MMMRRR`. Destination must be An; Dn destination → ST_ERROR. Impl: `as_encode_adda_suba()` in `as.c` | UFR-ASM-006 | ✓ UC30D | UC30D |
| REQ-AS-034 | `as_encode_mul_div()` shall encode MULU (base 0xC000, ooo=0x00C0), MULS (0xC000, 0x01C0), DIVU (0x8000, 0x00C0), DIVS (0x8000, 0x01C0). Opword: `base \| (Dn<<9) \| ooo \| MMMRRR`. Size is always W; destination must be Dn; non-Dn destination → ST_ERROR. Impl: `as_encode_mul_div()` in `as.c` | UFR-ASM-006 | ✓ UC30D | UC30D |
| REQ-AS-035 | `as_encode_addx_subx()` shall encode ADDX (base 0xD000) and SUBX (base 0x9000) in exactly two forms: Dn,Dn (M=0, opword `1x01 yyy 1 ss 00 0 xxx`) and -(An),-(An) (M=1, opword `1x01 yyy 1 ss 00 1 xxx`). Mixed Dn/-(An) operands → ST_ERROR. Impl: `as_encode_addx_subx()` in `as.c` | UFR-ASM-006 | ✓ UC30D | UC30D |
| REQ-AS-036 | `as_encode_scc()` and `as_encode_dbcc()` shall look up the condition code from a table `g_as_aScc[]`/`g_as_aDBcc[]`. Scc: `0101 cccc 11 MMMRRR`. DBcc: `0101 cccc 11 001 rrr` + 16-bit signed displacement; DBRA=DBF (cccc=0001); pass 1 advances PC+4; pass 2 resolves label. Undefined label → ST_ERROR. Impl: `as_encode_scc()`, `as_encode_dbcc()`, `g_as_aScc[]`, `g_as_aDBcc[]` in `as.c` | UFR-ASM-006 | ✓ UC30D | UC30D |
| REQ-AS-037 | `as_encode_exg()` shall encode EXG in three modes: Dx/Dy (iMode=0x08, opword `1100 xxx 1 01000 yyy`), Ax/Ay (0x09, `1100 xxx 1 01001 yyy`), Dx/Ay (0x11, `1100 xxx 1 10001 yyy`). `EXG An,Dn` shall auto-swap to canonical Dn/An form. **DEVPAC3 quirk (UC30E):** for An↔Am mode (iMode=0x09) only, DEVPAC3 places the second operand in bits 11–9 (high field) and the first operand in bits 2–0 (low field), reversing the standard convention; this reversal does NOT apply to Dn↔Dm or Dn↔Am modes. `as_encode_pea()` shall encode PEA as `0100 100 001 MMMRRR`; control EA only — Dn/An/post/pre/#imm → ST_ERROR. Impl: `as_encode_exg()`, `as_encode_pea()` in `as.c` | UFR-ASM-006 | ✓ UC30D/UC30E | UC30D/UC30E |

**Function table — `as.h` (UC30D additions):**

| Function | REQ | Impl. |
|---|---|---|
| `as_encode_shift()` (internal) | REQ-AS-029 | `as.c` |
| `as_encode_bitop()` (internal) | REQ-AS-030 | `as.c` |
| `as_parse_reglist()` (internal) | REQ-AS-031 | `as.c` |
| `as_is_reglist()` (internal) | REQ-AS-031 | `as.c` |
| `as_reverse_regmask()` (internal) | REQ-AS-031 | `as.c` |
| `as_encode_movem()` (internal) | REQ-AS-032 | `as.c` |
| `as_encode_adda_suba()` (internal) | REQ-AS-033 | `as.c` |
| `as_encode_mul_div()` (internal) | REQ-AS-034 | `as.c` |
| `as_encode_addx_subx()` (internal) | REQ-AS-035 | `as.c` |
| `as_encode_scc()` (internal) | REQ-AS-036 | `as.c` |
| `as_scc_code()` (internal) | REQ-AS-036 | `as.c` |
| `as_encode_dbcc()` (internal) | REQ-AS-036 | `as.c` |
| `as_dbcc_code()` (internal) | REQ-AS-036 | `as.c` |
| `as_encode_exg()` (internal) | REQ-AS-037 | `as.c` |
| `as_encode_pea()` (internal) | REQ-AS-037 | `as.c` |

---

### §2.29 DEVPAC3 Assembler — Byte-Exact Torture Test (UC30E)

> Parent UFR: UFR-ASM-007 (§1.12)

| REQ | Description | UFR | Status | Impl. |
|-----|-------------|-----|--------|-------|
| REQ-AS-038 | `as_assemble()` on `use_cases/UC15A/SOURCE.S` (4072-line 68000 full-instruction-set-coverage source) shall produce a binary whose `.text` section — declared in the PRG header at bytes [2..5] (big-endian u32) — is byte-identical to `use_cases/UC15A/SOURCE.PRG` (10 218 bytes, produced by real DEVPAC3 on a real ATARI ST). Zero byte differences. The `.text` size is read from the PRG header, not computed as `(uiBinaryLen − 28)`, as the binary buffer may include a fixup table after `.text`. Impl: `as_assemble()` in `as.c` | UFR-ASM-007 | ✓ UC30E | UC30E |

**Function table — `as.h` (UC30E — no new public functions; three encoder bugs corrected):**

| Function | REQ | Fix |
|---|---|---|
| `as_encode_imm_alu()` (internal) | REQ-AS-024 | CCR/SR special opcode — UC30E |
| `as_encode_bitop()` (internal) | REQ-AS-030 | dest EA extension words — UC30E |
| `as_encode_exg()` (internal) | REQ-AS-037 | An↔Am register swap — UC30E |

---

### §2.30 Annotation Engine — `annotate.h` / `annotate.c` (UC30G)

> Parent UFR: UFR-ANN-001 (§1.13)

| REQ | Description | UFR | Status | Impl. |
|-----|-------------|-----|--------|-------|
| REQ-ANN-001 | `annot_db_init(ptDb, iCount)` shall allocate `ptEntries[iCount]` (calloc) and `puAddrSet[iCount]` (calloc); `ptDb` NULL or `iCount ≤ 0` → ST_ERROR; on success all fields except iCount are zeroed. Impl: `annot_db_init()` | UFR-ANN-001 | ✓ UC30G | annotate.c |
| REQ-ANN-002 | `annot_db_shutdown(ptDb)` shall free ptEntries, puAddrSet, and every node in ptFixList (including ptFixed arrays); after return all pointers are NULL. No-op if ptDb is NULL. Impl: `annot_db_shutdown()` | UFR-ANN-001 | ✓ UC30G | annotate.c |
| REQ-ANN-003 | `annot_find_entry(ptDb, uiAddr)` shall binary-search puAddrSet for uiAddr → return &ptEntries[idx]; if not found, linear-scan atExtra[0..iExtraCount-1]; return NULL if still not found. Impl: `annot_find_entry()` | UFR-ANN-001 | ✓ UC30G | annotate.c |
| REQ-ANN-004 | `annot_set_label(ptDb, uiAddr, szLabel)` shall call `annot_find_entry()` and on success snprintf szLabel into ptE->szLabel; if address not found → ST_ERROR. Impl: `annot_set_label()` | UFR-ANN-001 | ✓ UC30G | annotate.c |
| REQ-ANN-005 | `annot_append_comment(ptDb, uiAddr, szComment)` shall append szComment to ptE->szComment (space-separated if already non-empty); address not found → ST_ERROR. Impl: `annot_append_comment()` | UFR-ANN-001 | ✓ UC30G | annotate.c |
| REQ-ANN-006 | Pass 0 (realignment): `annot_pass_realign()` shall scan ptResults for JSR/BSR instructions whose operand target is not in puAddrSet; for each: re-disassemble from the target using `disasm_one()`, find the re-sync point (same auWords[0] at same address as linear), store as annot_fix_region_t prepended to ptDb->ptFixList, add a virtual annot_entry_t in ptDb->atExtra[] for the target address. Targets in .data/.bss or >= uiTextSize are silently skipped. Impl: `annot_pass_realign()` | UFR-ANN-001 | ✓ UC30G | annotate.c |
| REQ-ANN-007 | Passes 1–4: `annot_pass_fixups()` shall decode the PRG fixup table and set fix_/dat_/bss_ labels + [fixup] comments; `annot_pass_calls()` shall set sub_ labels at JSR/BSR targets; `annot_pass_branches()` shall set loc_ labels at Bcc/DBcc targets; `annot_pass_bra()` shall set bra_ labels at BRA targets (internal addresses only). Impl: `annot_pass_fixups()`, `annot_pass_calls()`, `annot_pass_branches()`, `annot_pass_bra()` | UFR-ANN-001 | ✓ UC30G | annotate.c |
| REQ-ANN-008 | Pass 5 (patterns): `annot_pass_patterns()` shall slide a window over ptResults[]; for each position, attempt all patterns in g_annot_aPatterns[] in order; a pattern matches when all mnemonics match by strcmp and optional operand hints match by strstr; on match, append szComment to ptDb at the first matched instruction address; only the first matching pattern per position is applied. Impl: `annot_pass_patterns()` | UFR-ANN-001 | ✓ UC30G | annotate.c |
| REQ-ANN-009 | `annot_emit(ptDb, ptResults, iCount, szOutPath)` shall write annotated disassembly: for addresses in a fix region at uiAddrPad, emit a DC.W $0000 EVEN pad line then the ptFixed[] re-disassembled instructions; addresses in [uiAddrPad+1, uiAddrResync) are suppressed; all other instructions emit 4-space indent + szLine + comment padded to ANNOT_COMMENT_COL. NULL parameters → ST_ERROR. Impl: `annot_emit()` | UFR-ANN-001 | ✓ UC30G | annotate.c |

**Function table — `annotate.h` (UC30G):**

| Function | REQ | Impl. |
|---|---|---|
| `annot_db_init()` | REQ-ANN-001 | annotate.c |
| `annot_db_shutdown()` | REQ-ANN-002 | annotate.c |
| `annot_find_entry()` | REQ-ANN-003 | annotate.c |
| `annot_set_label()` | REQ-ANN-004 | annotate.c |
| `annot_append_comment()` | REQ-ANN-005 | annotate.c |
| `annot_run()` | REQ-ANN-001, REQ-ANN-006..008 | annotate.c |
| `annot_emit()` | REQ-ANN-009 | annotate.c |

---

## 3. Functional Architecture

### 3.1 System-level block diagram

```
 ┌─────────────────────────────────────────────────────────────────────┐
 │                        User (keyboard / display)                    │
 └────────────────────────────┬───────────────────────────────────────┘
                               │ commands / responses
 ┌─────────────────────────────▼───────────────────────────────────────┐
 │                   Console Interface                                 │
 │            (prompt, input loop, command dispatch)                   │
 └──────┬──────────────────┬──────────────────────────────────────────┘
        │ control           │ open view
        ▼                   ▼
 ┌──────────────┐   ┌───────────────────────────────────────────────┐
 │    Trace     │   │               GUI Framework                   │
 │  Subsystem   │   │  dir view │ text editor │ hex editor │ …     │
 │              │   │  mount view │ exec views │ trace window       │
 └──────────────┘   └─────────────────────┬─────────────────────────┘
                                          │ read/write
 ┌────────────────────────────────────────▼─────────────────────────┐
 │                    ST Machine Emulator                            │
 │         RAM (512 KB) │ ROM │ Hardware registers                   │
 │         (Shifter/video, YM2149, MFP, ACIA, Blitter)              │
 └───────────────────────┬───────────────────┬────────────────────┘
                         │ fetch/exec         │ disassemble / assemble
               ┌─────────▼──────────┐  ┌─────▼─────────────────────┐
               │   CPU 68000        │  │  Disassembler │ Assembler  │
               │  (fetch/decode/    │  │  (68k→DEVPAC3 │ DEVPAC3→   │
               │   execute/SR)      │  │   text)       │  binary)   │
               └────────────────────┘  └───────────────────────────┘

 ┌─────────────────────────────────────────────────────────────────┐
 │                  Platform Abstraction Layer                     │
 │  Windows: win_console.c  win_gui.c  win_D2D.c  win_platform.c  │
 │  Linux:   lx_console.c   lx_gui.c   lx_X11.c   lx_platform.c  │
 └─────────────────────────────────────────────────────────────────┘
```

### 3.2 Subsystem interface table

| From subsystem       | To subsystem          | Interface / data exchanged                            | Status   |
|----------------------|-----------------------|-------------------------------------------------------|----------|
| Console Interface    | Trace Subsystem       | `trace_open/close()`, `LOG_*` macros                  | ✓ UC1    |
| Console Interface    | GUI Framework         | `gui_open_window(desc)` per view command              | ✓ UC3.3   |
| GUI Framework        | ST Machine Emulator   | `st_read/write_byte/word/long()`                      | TODO UC25 |
| GUI Framework        | Disassembler          | `disasm_range()` for hex+asm view sync                | TODO UC10 |
| ST Machine Emulator  | CPU 68000             | `cpu_init()`, `cpu_step()`, shared `st_machine_t*`    | TODO UC21 |
| Console Interface    | Platform Layer        | `win_console_init()` at startup                       | ✓ UC1     |
| GUI Framework        | Platform Layer        | `gui_open_window()` → `gui_platform_window_create()`  | ✓ UC3.1   |
| GUI Framework        | Renderer              | `renderer_begin/end_draw()`, draw primitives          | ✓ UC3.2   |
| Directory View       | GUI Framework         | `gui_set_title()`, `gui_invalidate()` (R18)           | ✓ UC3.3   |

### 3.3 Threading model (CLAUDE.md R4)

```
 Main thread (console)           View thread (one per open window)
      │                                    │
  line_run()              gui_open_window() → platform_thread_create()
      │                                    │
      │    ┌──────────────────────┐        │
      ├───►│   gui_msg_queue_t    │───────►│  event loop: WndProc / XNextEvent
      │    │  (mutex-protected,   │        │
      │    │   bounded circular)  │        │
      │◄───│                      │◄───────┤  gui_event_fn callback
      │    └──────────────────────┘        │  (file selected, breakpoint …)
```

---

