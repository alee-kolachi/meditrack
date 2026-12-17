# MediTrack for Windows

Pharmacy inventory and expiry management desktop app, written in C++ with Qt.

It keeps track of medicine batches and expiry dates, blocks sales of expired stock,
applies clearance discounts to stock that is about to expire, and reports the money
lost to expiry.

## Features

- **Overview**: stock value, expired stock, stock expiring within 30 days, low stock,
  today's sales, a "needs attention" list and expiry charts.
- **Inventory**: search, filters (in date / expiring / expired / low stock / type),
  sortable columns, a details panel, add / edit / remove / restock batches, CSV export.
- **Dispense**: multi-item orders with prescription and controlled-drug checks, and a
  receipt you can print or save as PDF.
- **History**: every sale, restock, edit, removal and write-off, with filters and CSV export.
- **Audit**: the expiry and loss report, PDF export and write-off of expired stock.
- **Settings**: pharmacy name, currency, low-stock level, auto-save, backup and restore.

### OOP concepts used (in `core/`)

| Concept | Where |
|---|---|
| Encapsulation | `Medicine` private data with validated getters and setters |
| Abstract class, pure virtual functions | `Medicine::getCategory`, `getDiscountPercent`, `saveToFile` |
| Single inheritance | `Medicine -> OTCMedicine` |
| Multilevel inheritance | `Medicine -> PrescriptionMedicine -> ControlledMedicine` |
| Hybrid inheritance (virtual base) | `BiologicVaccine : PrescriptionMedicine, ColdChainMedicine` |
| Runtime polymorphism | `vector<Medicine*>` calling `canSell`, `getDetails`, `saveToFile` |
| Virtual destructor | `Medicine::~Medicine` |
| Friend class | `ExpiryAndLossAuditor` reads private members of `Medicine` |
| Function overloading | `searchMedicine(int)` / `searchMedicine(string)`, `restock(...)` by ID or name |
| File handling | `saveAll` / `loadAll` / `saveLog` / `loadLog` with `fstream` |

---

## Option 1: Just run it (no setup)

1. Open the [Releases page](https://github.com/alee-kolachi/meditrack/releases/latest).
2. Download **MediTrack-Windows.zip** and unzip it.
3. Double-click **MediTrack.exe**.

Windows SmartScreen may warn you because the app is not code-signed.
Click **More info**, then **Run anyway**.

---

## Option 2: Build and run the code in Visual Studio

### Step 1: Install Visual Studio 2022

1. Download **Visual Studio 2022 Community** (free): https://visualstudio.microsoft.com/vs/community/
2. In the installer, tick the workload **Desktop development with C++**.
   Keep the default options; they include **C++ CMake tools for Windows**, which this project needs.
3. Click **Install**.

### Step 2: Install Qt

The app's window and buttons come from the Qt library, so Qt must be installed once.

1. Download the **Qt Online Installer**: https://www.qt.io/download-qt-installer-oss
   (you need a free Qt account to sign in).
2. Choose **Custom installation**.
3. Under **Qt > Qt 6.8.3** (or any Qt 6 version), tick only **MSVC 2022 64-bit**.
4. Install to the default folder **C:\Qt**.

When it finishes you should have the folder `C:\Qt\6.8.3\msvc2022_64`.

> No Qt account? Install Qt from the command line instead (needs Python):
>
> ```bat
> pip install aqtinstall
> python -m aqt install-qt windows desktop 6.8.3 win64_msvc2022_64 -O C:\Qt
> ```

### Step 3: Get the code

Either click **Code > Download ZIP** on this page and unzip it, or clone it:

```bat
git clone https://github.com/alee-kolachi/meditrack.git
```

### Step 4: Tell the project where Qt is

Open **CMakePresets.json** in the project folder and check this line:

```json
"CMAKE_PREFIX_PATH": "C:/Qt/6.8.3/msvc2022_64"
```

If your Qt version or folder is different, change the path to match (use forward slashes `/`).

### Step 5: Open the project in Visual Studio

1. Start Visual Studio 2022.
2. Click **Open a local folder** and select the **meditrack** folder
   (the one that contains `CMakeLists.txt`).
3. Visual Studio reads `CMakeLists.txt` automatically. Wait until the **Output** window
   says **CMake generation finished**.
4. In the toolbar, check that the configuration drop-down shows **Windows (MSVC + Qt)**.

### Step 6: Build and run

1. In the toolbar's start-up item drop-down (green play button), choose **MediTrack.exe**.
2. Press **F5** (or click the green play button).

The first build takes about a minute. After building, the needed Qt DLLs are copied next to
`MediTrack.exe` automatically, so the app opens straight away.

The built program is in `out\build\windows-qt\MediTrack.exe`. For a faster release
build, pick **Windows (MSVC + Qt) Release** in the configuration drop-down.

### First time using the app

The inventory starts empty. To try it out, use **Batch > Load sample data** in the menu
bar; it adds nine sample batches (some expired, some expiring soon).

---

## Troubleshooting

| Problem | Fix |
|---|---|
| `Could not find a package configuration file provided by "Qt6"` | The path in `CMakePresets.json` is wrong. Point it to the folder that contains `bin\qmake.exe`, e.g. `C:/Qt/6.8.3/msvc2022_64`, then **Project > Delete Cache and Reconfigure**. |
| `Qt6Widgets.dll was not found` when starting | Rebuild once (**Build > Rebuild All**) so the DLLs are copied, or add `C:\Qt\6.8.3\msvc2022_64\bin` to your PATH. |
| No **MediTrack.exe** in the start-up drop-down | Wait for CMake generation to finish, or use **Project > Configure Cache**. |
| Using Qt 5.15 instead of Qt 6 | Works too: set the path to e.g. `C:/Qt/5.15.2/msvc2019_64`. |

---

## Where the data is saved

Inventory and history are saved automatically to:

```
%APPDATA%\MediTrack\MediTrack\meditrack_data.txt
%APPDATA%\MediTrack\MediTrack\meditrack_log.txt
```

Use **File > Back up data...** to save a copy anywhere else.

## Keyboard shortcuts

| Keys | Action |
|---|---|
| Ctrl+1 ... Ctrl+5 | Overview, Inventory, Dispense, History, Audit |
| Ctrl+N | New batch |
| Ctrl+F | Find in inventory |
| Ctrl+D | Dispense selected batch |
| Ctrl+R | Restock |
| Ctrl+E | Edit selected batch |
| Ctrl+S | Save |

## Project layout

```
core/       medicine classes, auditor, inventory and file functions (no GUI code)
src/        Qt user interface (pages, dialogs, theme)
CMakeLists.txt, CMakePresets.json   Visual Studio / CMake build
MediTrack.pro                       qmake build (Qt Creator)
```
