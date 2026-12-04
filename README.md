# Liberty City Patrol (GTA V PS3 edition)

An LCPDFR / LSPDFR-style police mod for **GTA V on a CFW PS3** (game version 1.27).
You play as a police officer in Los Santos and Blaine County.

> This is an original mod. It does not contain any LCPDFR or LSPDFR code.
> The older GTA IV: Episodes from Liberty City version is saved on the `gta-iv-eflc` branch.

**Story mode / offline only. Don't use it online.**

---

## Starting a shift

1. Find a **police station**: the **blue badges** on your map. There are 8: Mission Row, Vespucci, Rockford Hills, Vinewood, La Mesa, Davis, Sandy Shores and Paleto Bay.
2. Walk into the **blue marker** at the front door.
3. Press **D-pad Right** to open the **Locker Room** and pick your uniform:
   - LSPD Officer (male / female)
   - Sheriff Deputy (male / female)
   - Highway Patrol (comes with a police bike)
   - SWAT (comes with a carbine rifle and a riot van)
   - Keep My Own Clothes
4. You're **on duty**. A matching patrol car is parked outside.

To **change uniform** or **go off duty**, step back into any station marker. You can also go off duty from the Police Radio.
When you go off duty, you get back **your own clothes and every weapon you had** before your shift.

## Controls

| Button | What it does |
|---|---|
| **Hold D-pad Left** (½ second) | Opens the **Police Radio** menu |
| **D-pad Right** | Does the action in the help box (top left), like GTA V's own "Press → to ..." prompts |

### Police Radio menu
Move with **D-pad Up/Down**, press **X** to pick, press **Circle** to close.
While a menu is open, the phone, weapon wheel and character switch are blocked.

- **Off duty:** GPS to Nearest Station, Show My Position
- **On duty:** Request / Respond to / End Callout, Call for Backup / Send Backup Away, Get a Patrol Car, GPS to Nearest Station, Show My Position, Go Off Duty
- **During a chase:** **Request Roadblock** (two police cars block the road ahead of a fleeing vehicle) and **Request Air Unit** (police helicopter "Eagle 1" follows the suspect)

## Callouts
One comes in every ~45–100 seconds, or ask for one in the Police Radio. Follow the GPS route to the blip.

| Callout | What happens |
|---|---|
| **Robbery suspect** | They run. Catch up and arrest them. |
| **Armed suspect** | They may shoot at you or run. They give up more easily when hurt. |
| **Stolen vehicle** | Car chase. Backup joins the pursuit. When the car stops, the driver runs. |
| **Traffic stop** (yellow blip) | Drive up behind the car and press → to pull it over. Then walk to the driver's window and press → to talk. Usually you write a ticket, but sometimes the driver floors it or has a warrant. |
| **Street fight** | Two people fighting. The other one runs off when you arrive, so deal with the aggressor. |
| **Shots fired** | Three armed gang members. Take cover and call backup! The call ends when all three are dealt with. |

To arrest someone, get within ~5 m on foot and press → when the prompt shows. They put their hands up and get cuffed. Suspects don't always give up the first time.

### After the arrest
The cuffed suspect **walks behind you**. Then either:
- **Your car:** walk to your car (it needs back seats) and press → to put them in the back. Drive to the **police station** (GPS is set for you) to book them.
- **Transport van:** press → anywhere to call a van. Wait with the suspect, and the van picks them up.

## Settings (top of `src/patrol.c`)
- `USE_BUTTON_ICONS`: set to `0` if the help box shows `~INPUT_CONTEXT~` as text instead of a button picture.
- Button choices, callout timings, and the station marker positions (`StationPos`).

### Fixing a station marker
Markers snap to the ground by themselves, but the spot might be a little off the door. To fix one:
1. Open the Police Radio, choose **Show My Position**, and stand where the marker should be.
2. Send me the **X / Y / Z** numbers at the top of the screen and the station name. Or edit that station's line in `StationPos()` yourself.

---

## Step 1: Build the mod (get `patrol.csc`)

Every push to this repo starts the **Build Liberty City Patrol** workflow in the **Actions** tab. It takes about 2 minutes (the compiler is cached).
When it finishes, download **LibertyCityPatrol-GTAV-PS3** from the bottom of the run page. It contains `patrol.csc`.

To build on your PC instead: download **SC-CL-compiler-windows** from the same page, unzip it next to this README, rename the folder to `sccl-bin`, and double-click **`build.bat`**.

---

## Step 2: Put it on the PS3 (Buzzard mod loader)

Your Buzzard loader folder already has a ready `update.rpf` with the loader inside. So you only need to add one file:

1. **Back up** the Buzzard `update.rpf`.
2. Open it in **Liberty V** (`How to Use\How to restore the original HUD colors\LibertyV-r47\LibertyV.exe`).
3. Go to `ps3 > patch > levels > gta5 > script > script.rpf`.
4. **Import `patrol.csc`**. Keep the name exactly `patrol.csc`.
5. Save, then FTP `update.rpf` to `/dev_hdd0/game/BLES01807/USRDIR` (use your game's ID if it's different).

### Starting it in game
1. Load **story mode** and press **L3 + R3** to open the Buzzard loader.
2. Choose **Add Custom Script**, type **`patrol`**, and confirm.
3. On the new `patrol` entry, set the number (stack size) to **2** (= 1024). If the game freezes when the mod starts, use **5** (= 2024) instead.
4. Press **X** to start it. You should see *"Liberty City Patrol loaded"*.

The loader forgets custom scripts after a restart, so you'll need to add `patrol` again each time.
### Permanent loader menu entry (optional)
`loader/ModLoader.csa` in this repo has a **"Liberty City Patrol"** entry added to the Buzzard loader's MAINS menu, so you won't need to type `patrol` each time. To use it, it has to be turned into `ModLoader.csc` with **EROOTIIK's "Script Assembler GTA V"**, the tool this loader was written for:
1. Put `ModLoader.csa` and `ModLoader_Statics.c` **in the same folder**.
2. Assemble `ModLoader.csa` with Script Assembler GTA V (PS3 / `.csc` output).
3. Import the new `ModLoader.csc` into `script.rpf`, replacing the old one, next to `patrol.csc`.

---

## Known limits / things to test
- Not tested on a real PS3 yet. It compiles with SC-CL, but some values are best guesses: the exact station marker positions, the backup and van driving values, the helicopter chase, and whether the button icon shows.
- Go **off duty before starting a story mission**.

## If something goes wrong
- **The help box shows `~INPUT_CONTEXT~` as text:** set `USE_BUTTON_ICONS 0` and rebuild.
- **A station marker is inside a wall or floating:** adjust its numbers in `StationPos()`.
- **Game freezes when the mod starts:** use a bigger stack size in the loader (try 5).
- **Build fails in Actions:** open the failed step's log and send me the error.
