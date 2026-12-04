# Liberty City Patrol (The Ballad of Gay Tony, PS3)

An LCPDFR-style police mod for **GTA IV: The Ballad of Gay Tony** (Episodes from Liberty City) on a **CFW PS3**.

> This is an original mod. It does not contain any LCPDFR code.
> Other versions are kept on branches: `gta-v-ps3` (GTA V) and `gta-iv-eflc` (first EFLC version).

**Offline only.**

---

## Starting a shift

1. Find a **police station**: the **blue badges** on your map. There are 9: Middle Park East, East Holland, Fortside, Northern Gardens, Francis Airport, South Slopes, Hove Beach, Leftwood and Acter.
2. Walk to the **blue marker** on the pavement in front of the station.
3. Press **D-pad Right** to open the **Locker Room** and pick a uniform:
   - LCPD Officer, LCPD Veteran Officer, LCPD Traffic Officer
   - State Trooper (Police Patriot), NOOSE (NOOSE cruiser + M4), FIB Agent (FIB Buffalo + MP5)
   - Keep My Own Clothes
4. You're **on duty**, with a matching patrol car parked nearby.

Step back into any station marker to change uniform or go off duty. When you go off duty, you get back **your own clothes and weapons**.

## Controls

| Button | What it does |
|---|---|
| **Hold D-pad Left** (½ second) | Opens the **Police Radio** menu |
| **D-pad Right** | Does the action shown in the help box (top left) |

**Police Radio:** D-pad Up/Down to move, **X** to pick, **Circle** to close. Your character pauses while it's open, so the phone can't pop up.
- **Off duty:** GPS to Nearest Station, Show My Position
- **On duty:** Request / Respond to / End Callout, Call for Backup / Send Backup Away, Get a Patrol Car, GPS to Nearest Station, Show My Position, Go Off Duty
- **During a chase:** Request Roadblock and Request Air Unit (police Maverick "Air One")

## Callouts
One comes in every ~45–100 seconds, or ask for one in the Police Radio.

| Callout | What happens |
|---|---|
| **Robbery suspect** | They run. Catch up and arrest them. |
| **Armed suspect** | They may shoot at you or run. They give up more easily when hurt. |
| **Stolen vehicle** | Car chase. Backup joins in. When the car stops, the driver runs. |
| **Traffic stop** (yellow blip) | Drive close and press → to pull them over. Then walk to the window and press → to talk. Usually a ticket, but sometimes they flee or have a warrant. |
| **Street fight** | The other person runs off when you arrive, so deal with the aggressor. |
| **Shots fired** | Three armed gang members. Take cover and call backup! |

**Arresting:** get within ~5 m on foot and press → when the help box says so. Suspects don't always give up the first time.
**After the arrest**, the suspect walks behind you. Either:
- put them in the **back seat** of your car (press → next to it) and drive to a **police station** (GPS is set) to book them, or
- press → to call a **transport van** (Stockade) to pick them up.

---

## Step 1: Build the mod (get `patrol.sco`)

Every push starts the **Build Liberty City Patrol** workflow in the **Actions** tab. It takes about 2 minutes.
Download **LibertyCityPatrol-TBoGT-PS3** from the bottom of the run page. It contains `patrol.sco`.

## Step 2: Put it on the PS3

TBoGT's scripts live in:
`USRDIR/DLC2/DLC/common/data/cdimages/script.img`

**Back up `script.img` first.** Keep it under about **3.8 MB**, or the game can get stuck on the loading screen.

**Starting the script** still needs to be set up. The game doesn't run new scripts by itself, and you don't have a mod loader yet. The plan:
1. Copy your TBoGT `script.img` to your PC (FTP, from the path above).
2. Send it to Claude. It gets read (not changed) to list the scripts inside, then we pick the safest way to start Liberty City Patrol: a script to replace, or a mod manager.

---

## Things to test / known limits
- Not tested on a real PS3 yet. It compiles with SC-CL for TBoGT, but some game function values are best guesses (backup and van driving, the helicopter, pulling cars over).
- **Station markers** are placed automatically on the pavement nearest each station. If one ends up somewhere odd, use **Show My Position** at the door and send the numbers.
- Go **off duty before starting a story mission**.
