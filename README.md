# Liberty City Patrol (GTA V PS3 edition)

An LCPDFR / LSPDFR-style police mod for **GTA V on a CFW PS3** (game version 1.27).
You play as an LSPD officer in Los Santos.

> This is an original mod. It does not contain any LCPDFR or LSPDFR code.
> The older GTA IV: Episodes from Liberty City version is saved on the `gta-iv-eflc` branch.

**Story mode / offline only. Don't use it online.**

---

## Controls

You only need **two buttons**:

| Button | What it does |
|---|---|
| **Hold D-pad Left** (½ second) | Opens the **Police Radio** menu |
| **D-pad Right** | Does the action in the help box (top left), just like GTA V's own "Press → to ..." prompts |

### Police Radio menu
Move with **D-pad Up/Down**, press **X** to pick, press **Circle** (or hold Left again) to close.
While the menu is open, the phone, weapon wheel and character switch are blocked so they don't get in the way.
The menu only shows what makes sense right now:

- **Go On Duty / Go Off Duty**: LSPD uniform, pistol, stun gun, nightstick, shotgun, armour, and a police Interceptor parked next to you. Police ignore you while you're on duty.
- **Request Callout**: get a call right away instead of waiting
- **Respond to Callout / End Current Callout**
- **Call for Backup / Send Backup Away**: a police car with 2 officers drives to you with sirens on
- **Get a Patrol Car**: parks a fresh police car near you

### The action button (D-pad Right)
The GTA V help box tells you when you can use it:
- *"Press → to respond to the callout."* when dispatch has a call for you
- *"Press → to arrest the suspect."* when you're close to a suspect on foot. They put their hands up and get cuffed.

### Callouts (one comes in every ~45–100 seconds, or ask for one in the menu)
1. **Robbery suspect fleeing on foot.** Chase them and arrest them.
2. **Armed suspect.** They may shoot at you or run. They're more likely to give up when hurt.
3. **Stolen car / pursuit.** Chase the car. Your backup joins the chase. When the car stops, the driver jumps out and runs.

The suspect shows as a **red blip** with a GPS route. Suspects don't always give up the first time you try to arrest them, so keep trying.

You can change buttons and timings at the top of `src/patrol.c` (the `SETTINGS` part).

---

## Step 1: Build the mod (get `patrol.csc`)

The mod is written in C and is turned into a GTA V PS3 script (`.csc`) by the **SC-CL** compiler.
SC-CL has no ready-made download, so GitHub Actions builds it for you:

1. Every push to this repo starts the **Build Liberty City Patrol** workflow in the **Actions** tab.
2. **The first run is slow (about 1–3 hours)** because it builds the compiler. After that it's saved (cached), and later builds take about a minute.
3. When it finishes, download **LibertyCityPatrol-GTAV-PS3** from the bottom of the run page. It contains `patrol.csc`.

It also gives you **SC-CL-compiler-windows**. Unzip that next to this README, rename the folder to
`sccl-bin`, and from then on you can double-click **`build.bat`** to rebuild on your PC.

---

## Step 2: Put it on the PS3

GTA V on PS3 only runs custom scripts if you have:
- a **modded EBOOT.BIN with a "script bypass"**, and
- a **mod loader** (a script that lists and starts other scripts) inside `update.rpf`.

Most PS3 GTA V mod loader packs come with both. Follow that pack's own install steps first.

Then add this mod:
1. Copy `update.rpf` from your game's `USRDIR` folder to your PC (by FTP), and **back it up**.
2. Open it in **Liberty V** (the RPF editor for GTA V on console).
3. Go to `ps3 > patch > levels > gta5 > script > script.rpf`.
4. Add `patrol.csc`. If your mod loader uses fixed slot names, rename it to the name the loader expects.
5. Save, then copy `update.rpf` back to the PS3's `USRDIR`.
6. Start story mode, open your mod loader and launch the script. You should see *"Liberty City Patrol loaded"*.

---

## Known limits / things to test
- This **hasn't been tested on a real PS3 yet**. The code compiles cleanly with SC-CL's GTA V PS3 settings, but a few game function values are best guesses (see below).
- With the uniform turned on, going on duty swaps your character to an LSPD officer. You **lose the weapons you were carrying**, and going off duty puts your character back in **default clothes**. Set `USE_COP_UNIFORM` to `0` to keep your own character.
- Go **off duty before starting a story mission**.

## If something goes wrong
- **Game freezes when going on duty:** set `USE_COP_UNIFORM 0` and rebuild.
- **The help box shows `~INPUT_CONTEXT~` as text instead of a button icon:** tell me and I'll swap it for plain words.
- **Backup car doesn't drive to you:** the `TASK_VEHICLE_DRIVE_TO_COORD` values in `BackupDriveToPlayer()` may need changing.
- **Build fails in Actions:** open the failed step's log and send me the error.
