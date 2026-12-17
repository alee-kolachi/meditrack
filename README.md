# MediTrack Desktop

Pages: Overview (KPIs, needs-attention list, expiry outlook), Inventory (filters, sortable
table, details panel, add/edit/remove/restock, CSV export), Dispense (multi-item order with
prescription checks and printable receipt), History (activity log with filters and CSV export)
and Audit (friend-class report, PDF export, write-off). Settings: pharmacy name, currency,
low-stock level, auto-save. Shortcuts: Ctrl+1..5 pages, Ctrl+N new batch, Ctrl+F find,
Ctrl+D dispense, Ctrl+R restock, Ctrl+E edit, Ctrl+S save.

Desktop (Qt Widgets) version of the MediTrack console program. The OOP design is the same:
`core/meditrack_core.h/.cpp` holds the Date class, the Medicine hierarchy (single, multilevel and
hybrid/virtual inheritance, pure virtual functions, virtual destructor), the `ExpiryAndLossAuditor`
friend class, the overloaded `searchMedicine` / `restock` functions and fstream save/load.
The GUI in `src/` only calls into that core.

## Download

Windows: get `MediTrack-Windows.zip` from the Releases page, unzip it and run `MediTrack.exe`
(Windows may show a SmartScreen warning because the app is not code-signed: click
"More info" then "Run anyway"). Every push also builds the zip in GitHub Actions.

## Build

macOS / Linux (Qt 5.15 or Qt 6 with `qmake` on PATH):

    mkdir build && cd build
    qmake ../MediTrack.pro
    make
    open MediTrack.app            # macOS

Windows: open `MediTrack.pro` in Qt Creator and press Run, or use `qmake` + `mingw32-make`.
To ship it to another PC run `windeployqt release\MediTrack.exe` (Windows) or
`macdeployqt MediTrack.app` (macOS).
On Apple Silicon Macs, re-sign after `macdeployqt` or the app is killed at launch
("Code Signature Invalid"):

    codesign --force --deep --sign - MediTrack.app

## Data file

`meditrack_data.txt` (same format as the console version) and `meditrack_log.txt` (activity log) is stored in the app data folder:
- macOS: `~/Library/Application Support/MediTrack/MediTrack/`
- Windows: `%APPDATA%\MediTrack\MediTrack\`
