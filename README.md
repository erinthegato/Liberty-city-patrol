# Liberty City Patrol (PS3)

An LCPDFR-style police mod for **GTA IV: Episodes from Liberty City** on a **CFW PS3**.
It works in both **The Ballad of Gay Tony** and **The Lost and Damned**.

> This is an original mod inspired by LCPDFR. It does not contain any LCPDFR code.

---

## Controls

You only need **two buttons**:

| Button | What it does |
|---|---|
| **Hold D-pad Left** (½ second) | Opens the **Police Radio** menu |
| **Tap D-pad Right** | Does the action shown at the bottom of the screen |

### Police Radio menu
Move with **D-pad Up/Down**, press **X** to pick, press **Circle** (or hold Left again) to close.
The menu only shows what makes sense right now:

- **Go On Duty / Go Off Duty**: a cop uniform, pistol, shotgun, armour and a police car. Police ignore you while you're on duty.
- **Request Callout**: get a call right away instead of waiting
- **Respond to Callout / End Current Callout**
- **Call for Backup / Send Backup Away**: a police car with 2 officers drives to you with sirens on
- **Get a Patrol Car**: parks a fresh police car near you

### The action button (D-pad Right)
A black bar at the bottom of the screen tells you what D-pad Right will do:
- *"D-pad Right: Respond to callout"* when dispatch has a call for you
- *"D-pad Right: Arrest suspect"* when you're close to a suspect on foot

If there's no bar, D-pad Right does nothing special.

### Callouts (one comes in every ~45–100 seconds, or ask for one in the menu)
1. **Robbery suspect fleeing on foot.** Chase them and arrest them.
2. **Armed suspect.** They may shoot at you or run. They're more likely to give up when hurt.
3. **Stolen car / pursuit.** Chase the car. When it stops, the driver jumps out and runs.

The suspect shows as a **red blip** on your map with a GPS route. Suspects don't always give up the first time you try to arrest them, so keep trying.

You can change the buttons and timings at the top of `src/patrol.c` (the `SETTINGS` part).

---

## Step 1: Build the mod (get `patrol.sco`)

The mod is written in C and is turned into a `.sco` game script by the **SC-CL** compiler.
SC-CL has no ready-made download, so GitHub Actions builds it for you:

1. Make a new GitHub repo and upload this whole folder, including the hidden `.github` folder.
2. Open the repo's **Actions** tab. The **Build Liberty City Patrol** workflow starts by itself.
3. **The first run is slow (about 1–3 hours)** because it builds the compiler. After that it's saved (cached), and later builds take about a minute.
4. When it finishes, download the **LibertyCityPatrol-PS3** file at the bottom of the run page. Inside:
   - `TBoGT/patrol.sco` → for The Ballad of Gay Tony
   - `TLAD/patrol.sco` → for The Lost and Damned

It also gives you **SC-CL-compiler-windows**. Unzip that next to this README, rename the folder to
`sccl-bin`, and from then on you can double-click **`build.bat`** to rebuild on your PC.

---

## Step 2: Put it on the PS3

You need **OpenIV** on your PC and an **FTP** program (for example FileZilla) connected to your PS3 (webMAN MOD's FTP server).

**Back up the original `script.img` first!**

1. Find your EFLC game folder on the PS3:
   - PSN version: `/dev_hdd0/game/<your EFLC game ID>/USRDIR/`
   - Disc backup: `/dev_hdd0/GAMES/<game folder>/PS3_GAME/USRDIR/`
2. Inside it, the script archive for each episode is:
   - **TBoGT:** `DLC2/DLC/common/data/cdimages/script.img`
   - **TLAD:** `DLC1/DLC/common/data/cdimages/script.img`
3. Copy `script.img` to your PC and open it in OpenIV. Click **Edit mode**.
4. Add `patrol.sco` (use the right one for that episode).
5. Copy `script.img` back to the PS3 and replace the old one.

### Making the game start the script
The game won't run a new script by itself. Something has to launch it. The easy way is a **mod loader / mod manager** for EFLC on PS3 that has **"mod slots"**:
- Install the loader by following its own instructions.
- Rename `patrol.sco` to the name the loader expects for a slot (for example `modslot01.sco`). Each loader uses its own slot names, so check its readme.
- Load the slot from the loader in game. You should see *"Liberty City Patrol loaded"*.

⚠️ Keep `script.img` under about **3.8 MB**, or the game can get stuck on loading. If you go over, remove scripts you don't use.

---

## Known limits / things to test
- This **hasn't been tested on a real PS3 yet**. The code compiles cleanly for both episodes, but some game function arguments (marked in the code) are best guesses from community docs.
- With the uniform turned on, going on duty swaps your character model, so you **lose the weapons you were carrying**. Set `USE_COP_UNIFORM` to `0` to keep your own character.
- Go **off duty before starting a story mission**.
- Offline only. Don't use it online.

## If something goes wrong
- **Freezes when going on duty:** set `USE_COP_UNIFORM 0` and rebuild.
- **The phone opens while using the menu:** the menu pauses your character to stop this. If the phone still opens, change `KEY_MENU_UP` / `KEY_MENU_DOWN` in the settings.
- **Backup car doesn't drive to you:** the `TASK_CAR_DRIVE_TO_COORD` values in `CallBackup()` may need changing.
- **Build fails in Actions:** open the failed step's log and send me the error.
