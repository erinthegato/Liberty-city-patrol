/*
 * Liberty City Patrol - GTA V (PS3) edition
 * An LCPDFR / LSPDFR-style police mod for GTA V on a CFW PS3 (game version 1.27).
 *
 * Compile with SC-CL (makes patrol.csc):
 *   SC-CL.exe -platform=PSX -target=GTAV -name=patrol patrol.c -- -I "path/to/SC-CL/bin/include"
 *
 * How it works:
 *   Go to a police station (blue badge on the map), stand in the blue marker
 *   and press D-pad Right to open the Locker Room: pick a uniform -> on duty.
 *   HOLD D-pad Left  = Police Radio menu (Up/Down move, X select, O close)
 *   D-pad Right      = the action shown in the help box (top left), GTA V style
 *
 * Offline / story mode only.
 */

/* Workaround for current SC-CL headers (TARGET_RDR2 is never defined). */
#ifndef TARGET_RDR2
#define TARGET_RDR2 99
#endif

#include "types.h"
#include "constants.h"
#include "intrinsics.h"
#include "natives.h"

/* ===================================================================== */
/*  SETTINGS                                                             */
/* ===================================================================== */

#define KEY_RADIO       INPUT_SCRIPT_PAD_LEFT    /* HOLD: open/close the Police Radio   */
#define KEY_MENU_UP     INPUT_SCRIPT_PAD_UP
#define KEY_MENU_DOWN   INPUT_SCRIPT_PAD_DOWN
#define KEY_MENU_OK     INPUT_FRONTEND_ACCEPT    /* Cross (X) on PS3                    */
#define KEY_MENU_BACK   INPUT_FRONTEND_CANCEL    /* Circle (O) on PS3                   */
#define KEY_ACTION      INPUT_CONTEXT            /* D-pad Right on PS3 - GTA V's own "interact" button */
#define RADIO_HOLD_MS   500

#define USE_BUTTON_ICONS 1           /* 1 = show the button picture in prompts, 0 = write "D-pad Right" */

#if USE_BUTTON_ICONS
#define ACTION_BTN "~INPUT_CONTEXT~"
#else
#define ACTION_BTN "D-pad Right"
#endif

#define CALLOUT_MIN_WAIT   45000
#define CALLOUT_MAX_WAIT   100000
#define OFFER_TIMEOUT      15000

/* GTA V ped types */
#define PEDTYPE_CIVMALE 4
#define PEDTYPE_COP     6

/* Blip colours */
#define BLIPCOL_RED     1
#define BLIPCOL_BLUE    3
#define BLIPCOL_YELLOW  5
#define BLIP_SPRITE_POLICE_STATION 60

#define STATION_COUNT   8

/* Driving styles */
#define DRIVE_NORMAL  786603
#define DRIVE_RUSHED  1074528293

#define CALL_FOOT     1   /* robbery suspect on foot   */
#define CALL_ARMED    2   /* armed suspect             */
#define CALL_PURSUIT  3   /* stolen car / pursuit      */
#define CALL_TRAFFIC  4   /* traffic stop              */
#define CALL_FIGHT    5   /* street fight              */
#define CALL_SHOTS    6   /* shots fired, armed gang   */
#define CALL_LAST     6

#define MAX_EXTRA     2   /* extra suspects (shots fired) / other brawler (fight) */

#define CS_NONE     0
#define CS_OFFERED  1
#define CS_ACTIVE   2

#define BS_NONE     0
#define BS_DRIVING  1
#define BS_ONSCENE  2

/* ===================================================================== */
/*  GLOBAL STATE                                                         */
/* ===================================================================== */

Player  gPlayer;
Ped     gPed;

bool    gOnDuty;
Hash    gOldModel;
Vehicle gCruiser;
Hash    gSuspectGroup;

/* callout */
int     gCallState;
int     gCallType;
int     gNextCallTime;
int     gOfferTime;
Ped     gSuspect;
Vehicle gSuspectCar;
Blip    gSuspectBlip;
bool    gAlerted;
bool    gHostile;
bool    gSurrendered;
bool    gCuffed;
bool    gBailed;
int     gSurrenderTime;
int     gLastArrestTry;
int     gStoppedSince;
int     gStopStage;      /* traffic stop: 0 driving, 1 pulling over, 2 stopped */
Ped     gExtra[MAX_EXTRA];
Blip    gExtraBlip[MAX_EXTRA];

/* what you had before going on duty (given back when you go off duty) */
#define MAX_SAVED_WEAPONS 64
Hash    gSavedWeapon[MAX_SAVED_WEAPONS];
int     gSavedAmmo[MAX_SAVED_WEAPONS];
int     gSavedWeaponCount;
Hash    gSavedCurrentWeapon;
int     gSavedDrawable[12];
int     gSavedTexture[12];
int     gSavedPalette[12];
int     gSavedProp[5];
int     gSavedPropTex[5];
bool    gHaveSavedLook;

/* backup */
int     gBackupState;
Vehicle gBackupCar;
Ped     gCop1;
Ped     gCop2;
Blip    gBackupBlip;
int     gBackupTaskTime;
int     gBackupIdleSince;
bool    gBackupFighting;
bool    gBackupChasing;

/* controls / on-screen */
const char* gPrompt;
bool    gActionPressed;
int     gRadioHoldStart;
bool    gRadioHoldUsed;

/* stations / duty */
Blip    gStationBlip[STATION_COUNT];
float   gStationZ[STATION_COUNT];      /* marker height snapped to the ground */
bool    gStationZFixed[STATION_COUNT];
bool    gShowPos;                      /* "Show My Position" debug readout */

/* custody: what happens after the cuffs go on */
#define CU_NONE        0
#define CU_ESCORT      1   /* suspect walks behind you            */
#define CU_LOADING     2   /* suspect getting into your car       */
#define CU_DRIVING     3   /* drive to a station to book them     */
#define CU_WAIT_VAN    4   /* transport van on its way            */
#define CU_VAN_LOADING 5   /* suspect getting into the van        */
int     gCustody;
int     gCustodyTime;
int     gCustodyTaskTime;
int     gBookStation;
Vehicle gCustodyCar;
Vehicle gVan;
Ped     gVanCop;
Blip    gVanBlip;

/* pursuit support */
#define RB_COUNT 2
Vehicle gRbCar[RB_COUNT];
Ped     gRbCop[RB_COUNT];
bool    gRoadblock;
int     gRbTime;
Vehicle gHeli;
Ped     gPilot;
Blip    gHeliBlip;
bool    gHeliActive;
Ped     gHeliTarget;
int     gStationHere;        /* station whose marker you're standing in, or -1 */
bool    gWearingUniform;
int     gUniformItem;

/* Menus: Police Radio (hold D-pad Left) and Locker Room (station marker) */
#define MENU_RADIO   0
#define MENU_LOCKER  1
#define MENU_MAX 12
#define MI_GO_OFF_DUTY     2
#define MI_REQUEST_CALL    3
#define MI_RESPOND_CALL    4
#define MI_END_CALL        5
#define MI_CALL_BACKUP     6
#define MI_SEND_BACKUP     7
#define MI_PATROL_CAR      8
#define MI_CLOSE           9
#define MI_GPS_STATION    10
#define MI_SHOW_POS       11
#define MI_ROADBLOCK      12
#define MI_AIR_UNIT       13
#define MI_UNI_LSPD_M     20
#define MI_UNI_LSPD_F     21
#define MI_UNI_SHERIFF_M  22
#define MI_UNI_SHERIFF_F  23
#define MI_UNI_HIGHWAY    24
#define MI_UNI_SWAT       25
#define MI_UNI_OWN        26
bool    gMenuOpen;
int     gMenuMode;
int     gMenuItems[MENU_MAX];
int     gMenuCount;
int     gMenuSel;

/* ===================================================================== */
/*  SMALL HELPERS                                                        */
/* ===================================================================== */

/* GTA V notification above the minimap */
void Notify(const char* text)
{
    _SET_NOTIFICATION_TEXT_ENTRY("STRING");
    ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    _DRAW_NOTIFICATION(false, true);
}

void DrawText(const char* text, float x, float y, float scale, bool centre, RGBA colour)
{
    SET_TEXT_FONT(0);
    SET_TEXT_SCALE(1.0f, scale);
    SET_TEXT_COLOUR(colour);
    SET_TEXT_CENTRE(centre);
    SET_TEXT_DROPSHADOW(0, RGBA(0, 0, 0, 255));
    BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
    ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    END_TEXT_COMMAND_DISPLAY_TEXT(Vector2(x, y));
}

int Now(void)
{
    return GET_GAME_TIMER();
}

bool LoadModel(Hash model)
{
    int i;
    REQUEST_MODEL(model);
    for (i = 0; i < 300; i++)
    {
        if (HAS_MODEL_LOADED(model))
            return true;
        WAIT(0);
    }
    return false;
}

vector3 PlayerPos(void)
{
    return GET_ENTITY_COORDS(gPed, true);
}

float DistToEntity(Entity e)
{
    return VDIST(PlayerPos(), GET_ENTITY_COORDS(e, true));
}

/* Find a road spot between minDist and maxDist metres from the player */
bool FindRoadSpot(float minDist, float maxDist, vector3* outPos, float* outHeading)
{
    vector3 p = PlayerPos();
    vector3 target;
    float d;
    int tries;
    for (tries = 0; tries < 15; tries++)
    {
        target = Vector3(p.x + GET_RANDOM_FLOAT_IN_RANGE(-maxDist, maxDist),
                         p.y + GET_RANDOM_FLOAT_IN_RANGE(-maxDist, maxDist),
                         p.z);
        if (GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(target, outPos, outHeading, 1, 3.0f, 0))
        {
            d = VDIST(p, *outPos);
            if (d >= minDist && d <= maxDist)
                return true;
        }
    }
    return false;
}

bool PedOk(Ped p)
{
    return DOES_ENTITY_EXIST(p) && !IS_ENTITY_DEAD(p) && !IS_PED_FATALLY_INJURED(p);
}

void ReleasePed(Ped* p)
{
    if (DOES_ENTITY_EXIST(*p))
        SET_PED_AS_NO_LONGER_NEEDED(p);
    *p = 0;
}

void ReleaseCar(Vehicle* v)
{
    if (DOES_ENTITY_EXIST(*v))
        SET_VEHICLE_AS_NO_LONGER_NEEDED(v);
    *v = 0;
}

void RemoveBlipSafe(Blip* b)
{
    if (DOES_BLIP_EXIST(*b))
        REMOVE_BLIP(b);
    *b = 0;
}

Blip MakeBlip(Entity e, int colour, const char* name)
{
    Blip b = ADD_BLIP_FOR_ENTITY(e);
    SET_BLIP_COLOUR(b, colour);
    BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
    ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(name);
    END_TEXT_COMMAND_SET_BLIP_NAME(b);
    return b;
}

/* Locker-room markers outside each station's front door.
   If a marker is in a slightly odd spot, change the numbers here. */
vector3 StationPos(int i)
{
    if (i == 0) return Vector3(  434.0f,  -982.0f, 30.7f);   /* Mission Row PD        */
    if (i == 1) return Vector3(-1108.4f,  -845.2f, 19.3f);   /* Vespucci PD           */
    if (i == 2) return Vector3( -561.5f,  -131.9f, 38.4f);   /* Rockford Hills PD     */
    if (i == 3) return Vector3(  638.9f,     1.8f, 82.8f);   /* Vinewood PD           */
    if (i == 4) return Vector3(  826.8f, -1290.0f, 28.2f);   /* La Mesa PD            */
    if (i == 5) return Vector3(  360.6f, -1584.6f, 29.3f);   /* Davis Sheriff         */
    if (i == 6) return Vector3( 1853.2f,  3686.6f, 34.3f);   /* Sandy Shores Sheriff  */
    return Vector3(-448.5f, 6008.5f, 31.7f);                 /* Paleto Bay Sheriff    */
}

/* Flat (2D) distance - ignores height, so a marker a bit too high or low still works */
float FlatDist(vector3 a, vector3 b)
{
    return VDIST(Vector3(a.x, a.y, 0.0f), Vector3(b.x, b.y, 0.0f));
}

float DistBetween(Entity a, Entity b)
{
    return VDIST(GET_ENTITY_COORDS(a, true), GET_ENTITY_COORDS(b, true));
}

int NearestStation(void)
{
    int i, best = 0;
    float d, bestD = 999999.0f;
    vector3 p = PlayerPos();
    for (i = 0; i < STATION_COUNT; i++)
    {
        d = FlatDist(p, StationPos(i));
        if (d < bestD)
        {
            bestD = d;
            best = i;
        }
    }
    return best;
}

void DrawDutyHud(void)
{
    DrawText("LSPD - ON DUTY", 0.92f, 0.05f, 0.40f, true, RGBA(90, 160, 255, 255));
}

/* The action prompt uses GTA V's own help box (top left).
   ACTION_BTN is the button icon (D-pad Right on PS3) or plain words, see SETTINGS. */
void DrawPrompt(void)
{
    if (gPrompt == 0)
        return;
    DISABLE_CONTROL_ACTION(0, KEY_ACTION, true);   /* so the game doesn't use the button too */
    BEGIN_TEXT_COMMAND_DISPLAY_HELP("STRING");
    ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(gPrompt);
    END_TEXT_COMMAND_DISPLAY_HELP(0, false, false, -1);
}

/* ===================================================================== */
/*  BACKUP                                                               */
/* ===================================================================== */

void DismissBackup(void)
{
    RemoveBlipSafe(&gBackupBlip);
    ReleasePed(&gCop1);
    ReleasePed(&gCop2);
    ReleaseCar(&gBackupCar);
    gBackupState = BS_NONE;
}

void SetupCop(Ped cop)
{
    SET_ENTITY_AS_MISSION_ENTITY(cop, true, true);
    SET_PED_RELATIONSHIP_GROUP_HASH(cop, GET_HASH_KEY("COP"));
    GIVE_WEAPON_TO_PED(cop, WEAPON_PISTOL, 500, false, true);
    SET_PED_ACCURACY(cop, 60);
    SET_PED_COMBAT_ABILITY(cop, 2);
    SET_PED_KEEP_TASK(cop, true);
}

void BackupDriveToPlayer(void)
{
    TASK_VEHICLE_DRIVE_TO_COORD(gCop1, gBackupCar, PlayerPos(), 30.0f, 1,
                                GET_ENTITY_MODEL(gBackupCar), DRIVE_RUSHED, 15.0f, -1.0f);
}

void CallBackup(void)
{
    vector3 pos;
    float h;
    Hash carModel = GET_HASH_KEY("POLICE");
    Hash copModel = GET_HASH_KEY("S_M_Y_COP_01");

    if (gBackupState != BS_NONE)
    {
        Notify("~b~Dispatch:~s~ A unit is already assigned to you.");
        return;
    }
    if (!FindRoadSpot(100.0f, 220.0f, &pos, &h))
    {
        Notify("~b~Dispatch:~s~ No units available. Try again.");
        return;
    }
    if (!LoadModel(carModel) || !LoadModel(copModel))
    {
        Notify("~b~Dispatch:~s~ Backup could not be loaded.");
        return;
    }

    gBackupCar = CREATE_VEHICLE(carModel, pos, h, false, true);
    SET_ENTITY_AS_MISSION_ENTITY(gBackupCar, true, true);
    gCop1 = CREATE_PED_INSIDE_VEHICLE(gBackupCar, PEDTYPE_COP, copModel, -1, false, true);
    gCop2 = CREATE_PED_INSIDE_VEHICLE(gBackupCar, PEDTYPE_COP, copModel, 0, false, true);
    SET_MODEL_AS_NO_LONGER_NEEDED(carModel);
    SET_MODEL_AS_NO_LONGER_NEEDED(copModel);

    SetupCop(gCop1);
    SetupCop(gCop2);
    SET_DRIVER_ABILITY(gCop1, 1.0f);
    SET_VEHICLE_SIREN(gBackupCar, true);

    gBackupBlip = MakeBlip(gBackupCar, BLIPCOL_BLUE, "Backup");
    SET_BLIP_AS_FRIENDLY(gBackupBlip, true);

    BackupDriveToPlayer();

    gBackupState = BS_DRIVING;
    gBackupTaskTime = Now();
    gBackupFighting = false;
    gBackupChasing = false;
    Notify("~b~Dispatch:~s~ Backup unit responding, code 3.");
}

void UpdateBackup(void)
{
    bool cop1ok, cop2ok;
    bool suspectActive;

    if (gBackupState == BS_NONE)
        return;

    cop1ok = PedOk(gCop1);
    cop2ok = PedOk(gCop2);
    if (!cop1ok && !cop2ok)
    {
        Notify("~r~Officers down!~s~ Backup unit lost.");
        DismissBackup();
        return;
    }
    if (DistToEntity(cop1ok ? gCop1 : gCop2) > 400.0f && !gBackupChasing)
    {
        DismissBackup();
        return;
    }

    suspectActive = gCallState == CS_ACTIVE && PedOk(gSuspect) && !gSurrendered;

    if (gBackupState == BS_DRIVING)
    {
        bool carOk = DOES_ENTITY_EXIST(gBackupCar) && !IS_ENTITY_DEAD(gBackupCar);

        /* during a pursuit the backup car chases the suspect */
        if (carOk && cop1ok && suspectActive && gAlerted && IS_PED_IN_ANY_VEHICLE(gSuspect, false))
        {
            if (!gBackupChasing)
            {
                TASK_VEHICLE_CHASE(gCop1, gSuspect);
                gBackupChasing = true;
                Notify("Backup unit is joining the pursuit.");
            }
            return;
        }
        gBackupChasing = false;

        if (!cop1ok || !carOk || DistToEntity(gCop1) < 30.0f)
        {
            if (cop1ok) TASK_LEAVE_VEHICLE(gCop1, gBackupCar, 0);
            if (cop2ok) TASK_LEAVE_VEHICLE(gCop2, gBackupCar, 0);
            gBackupState = BS_ONSCENE;
            gBackupTaskTime = Now();
            gBackupIdleSince = Now();
            Notify("Backup has arrived on scene.");
            return;
        }
        if (Now() - gBackupTaskTime > 5000)
        {
            BackupDriveToPlayer();
            gBackupTaskTime = Now();
        }
        return;
    }

    /* BS_ONSCENE */
    if (Now() - gBackupTaskTime < 3000)
        return;
    gBackupTaskTime = Now();

    if (suspectActive)
    {
        gBackupIdleSince = Now();
        if (gHostile)
        {
            if (!gBackupFighting)
            {
                if (cop1ok) TASK_COMBAT_PED(gCop1, gSuspect, 0, 16);
                if (cop2ok) TASK_COMBAT_PED(gCop2, gSuspect, 0, 16);
                gBackupFighting = true;
            }
        }
        else
        {
            if (cop1ok) TASK_GO_TO_ENTITY(gCop1, gSuspect, -1, 3.0f, 3.0f, 0, 0);
            if (cop2ok) TASK_GO_TO_ENTITY(gCop2, gSuspect, -1, 3.0f, 3.0f, 0, 0);
        }
        return;
    }

    gBackupFighting = false;

    if (Now() - gBackupIdleSince > 40000)
    {
        Notify("Backup unit is returning to patrol.");
        DismissBackup();
        return;
    }

    if (cop1ok && DistToEntity(gCop1) > 8.0f)
        TASK_FOLLOW_TO_OFFSET_OF_ENTITY(gCop1, gPed, Vector3(2.0f, -2.0f, 0.0f), 2.0f, -1, 2.0f, true);
    if (cop2ok && DistToEntity(gCop2) > 8.0f)
        TASK_FOLLOW_TO_OFFSET_OF_ENTITY(gCop2, gPed, Vector3(-2.0f, -2.0f, 0.0f), 2.0f, -1, 2.0f, true);
}

/* ===================================================================== */
/*  PURSUIT SUPPORT: roadblocks + air unit, and the transport van         */
/* ===================================================================== */

void ClearRoadblock(void)
{
    int i;
    for (i = 0; i < RB_COUNT; i++)
    {
        ReleasePed(&gRbCop[i]);
        ReleaseCar(&gRbCar[i]);
    }
    gRoadblock = false;
}

void RequestRoadblock(void)
{
    vector3 ahead, pos;
    float h;
    int i;
    Vehicle suspectCar;
    Hash carModel = GET_HASH_KEY("POLICE");
    Hash copModel = GET_HASH_KEY("S_M_Y_COP_01");

    if (gRoadblock)
    {
        Notify("A roadblock is already set up.");
        return;
    }
    if (!(gCallState == CS_ACTIVE && gAlerted && PedOk(gSuspect) && IS_PED_IN_ANY_VEHICLE(gSuspect, false)))
    {
        Notify("Roadblocks are only for vehicle pursuits.");
        return;
    }
    suspectCar = GET_VEHICLE_PED_IS_IN(gSuspect, false);
    ahead = GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(suspectCar, Vector3(0.0f, 180.0f, 0.0f));
    if (!GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(ahead, &pos, &h, 1, 3.0f, 0) || !LoadModel(carModel) || !LoadModel(copModel))
    {
        Notify("~b~Dispatch:~s~ Can't set up a roadblock there.");
        return;
    }

    /* two cars parked across the road, an officer behind each */
    gRbCar[0] = CREATE_VEHICLE(carModel, pos, h + 90.0f, false, true);
    SET_ENTITY_COORDS(gRbCar[0], GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(gRbCar[0], Vector3(0.0f, -2.8f, 0.0f)), false, false, false, false);
    gRbCar[1] = CREATE_VEHICLE(carModel, GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(gRbCar[0], Vector3(0.0f, 5.6f, 0.0f)), h + 90.0f, false, true);
    for (i = 0; i < RB_COUNT; i++)
    {
        SET_ENTITY_AS_MISSION_ENTITY(gRbCar[i], true, true);
        SET_VEHICLE_SIREN(gRbCar[i], true);
        gRbCop[i] = CREATE_PED(PEDTYPE_COP, copModel, GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(gRbCar[i], Vector3(-2.5f, 0.0f, 0.0f)), h, false, true);
        SetupCop(gRbCop[i]);
        TASK_AIM_GUN_AT_ENTITY(gRbCop[i], gSuspect, -1, false);
    }
    SET_MODEL_AS_NO_LONGER_NEEDED(carModel);
    SET_MODEL_AS_NO_LONGER_NEEDED(copModel);

    gRoadblock = true;
    gRbTime = Now();
    Notify("~b~Dispatch:~s~ Roadblock set up ahead of the suspect.");
}

void UpdateRoadblock(void)
{
    if (!gRoadblock)
        return;
    if (gCallState != CS_ACTIVE || Now() - gRbTime > 90000)
        ClearRoadblock();
}

void ReleaseAirUnit(void)
{
    RemoveBlipSafe(&gHeliBlip);
    ReleasePed(&gPilot);
    ReleaseCar(&gHeli);
    gHeliActive = false;
}

void RequestAirUnit(void)
{
    vector3 s;
    Hash heliModel = GET_HASH_KEY("POLMAV");
    Hash pilotModel = GET_HASH_KEY("S_M_Y_COP_01");

    if (gHeliActive)
    {
        Notify("The air unit is already up.");
        return;
    }
    if (!(gCallState == CS_ACTIVE && PedOk(gSuspect)))
    {
        Notify("The air unit needs an active suspect to follow.");
        return;
    }
    if (!LoadModel(heliModel) || !LoadModel(pilotModel))
    {
        Notify("~b~Dispatch:~s~ No air units available.");
        return;
    }

    s = GET_ENTITY_COORDS(gSuspect, true);
    gHeli = CREATE_VEHICLE(heliModel, Vector3(s.x + 80.0f, s.y + 80.0f, s.z + 80.0f), 0.0f, false, true);
    SET_ENTITY_AS_MISSION_ENTITY(gHeli, true, true);
    SET_VEHICLE_ENGINE_ON(gHeli, true, true, false);
    SET_HELI_BLADES_FULL_SPEED(gHeli);
    gPilot = CREATE_PED_INSIDE_VEHICLE(gHeli, PEDTYPE_COP, pilotModel, -1, false, true);
    SetupCop(gPilot);
    TASK_HELI_CHASE(gPilot, gSuspect, Vector3(0.0f, 0.0f, 45.0f));
    SET_MODEL_AS_NO_LONGER_NEEDED(heliModel);
    SET_MODEL_AS_NO_LONGER_NEEDED(pilotModel);

    gHeliBlip = MakeBlip(gHeli, BLIPCOL_BLUE, "Air Unit");
    SET_BLIP_AS_FRIENDLY(gHeliBlip, true);
    gHeliTarget = gSuspect;
    gHeliActive = true;
    Notify("~b~Air unit:~s~ Eagle 1 is up, tracking the suspect.");
}

void UpdateAirUnit(void)
{
    if (!gHeliActive)
        return;
    if (!DOES_ENTITY_EXIST(gHeli) || IS_ENTITY_DEAD(gHeli) || !PedOk(gPilot))
    {
        Notify("~r~Air unit is down!~s~");
        ReleaseAirUnit();
        return;
    }
    /* callout over or suspect caught -> Eagle 1 heads home */
    if (gCallState != CS_ACTIVE || !PedOk(gSuspect) || gSurrendered)
    {
        Notify("~b~Air unit:~s~ Eagle 1 returning to base.");
        ReleaseAirUnit();
        return;
    }
    /* a new suspect (shots fired) -> follow them instead */
    if (gHeliTarget != gSuspect)
    {
        TASK_HELI_CHASE(gPilot, gSuspect, Vector3(0.0f, 0.0f, 45.0f));
        gHeliTarget = gSuspect;
    }
}

void ReleaseVan(void)
{
    RemoveBlipSafe(&gVanBlip);
    ReleasePed(&gVanCop);
    ReleaseCar(&gVan);
}

/* ===================================================================== */
/*  CALLOUTS                                                             */
/* ===================================================================== */

void ScheduleNextCallout(void)
{
    gNextCallTime = Now() + GET_RANDOM_INT_IN_RANGE(CALLOUT_MIN_WAIT, CALLOUT_MAX_WAIT);
}

/* Make the suspect group calm again (so the NEXT suspect doesn't start hostile) */
void ResetSuspectGroup(void)
{
    SET_RELATIONSHIP_BETWEEN_GROUPS(3, gSuspectGroup, GET_HASH_KEY("PLAYER"));
    SET_RELATIONSHIP_BETWEEN_GROUPS(3, gSuspectGroup, GET_HASH_KEY("COP"));
}

void ReleaseExtras(void)
{
    int i;
    for (i = 0; i < MAX_EXTRA; i++)
    {
        RemoveBlipSafe(&gExtraBlip[i]);
        ReleasePed(&gExtra[i]);
    }
}

void EndCallout(const char* message)
{
    if (message)
        Notify(message);
    RemoveBlipSafe(&gSuspectBlip);
    ReleasePed(&gSuspect);
    ReleaseCar(&gSuspectCar);
    ReleaseExtras();
    ResetSuspectGroup();
    ClearRoadblock();
    ReleaseVan();
    if (gCustody == CU_DRIVING)
        SET_BLIP_ROUTE(gStationBlip[gBookStation], false);
    gCustody = CU_NONE;
    gCallState = CS_NONE;
    ScheduleNextCallout();
}

int RandomCallType(void)
{
    return GET_RANDOM_INT_IN_RANGE(CALL_FOOT, CALL_LAST + 1);   /* max is exclusive */
}

void OfferCallout(void)
{
    gCallType = RandomCallType();
    if (gCallType == CALL_FOOT)
        Notify("~b~Dispatch:~s~ Robbery suspect fleeing on foot nearby.");
    else if (gCallType == CALL_ARMED)
        Notify("~b~Dispatch:~s~ ~r~Armed suspect~s~ reported nearby.");
    else if (gCallType == CALL_PURSUIT)
        Notify("~b~Dispatch:~s~ Stolen vehicle spotted nearby.");
    else if (gCallType == CALL_TRAFFIC)
        Notify("~b~Dispatch:~s~ Vehicle driving recklessly nearby. Make a ~y~traffic stop~s~.");
    else if (gCallType == CALL_FIGHT)
        Notify("~b~Dispatch:~s~ Reports of a ~r~street fight~s~ nearby.");
    else
        Notify("~b~Dispatch:~s~ ~r~Shots fired!~s~ Multiple armed suspects nearby.");
    gOfferTime = Now();
    gCallState = CS_OFFERED;
}

Hash PickSuspectModel(void)
{
    int r = GET_RANDOM_INT_IN_RANGE(0, 4);
    if (r == 0) return GET_HASH_KEY("A_M_Y_SKATER_01");
    if (r == 1) return GET_HASH_KEY("A_M_M_SKIDROW_01");
    if (r == 2) return GET_HASH_KEY("G_M_Y_LOST_01");
    return GET_HASH_KEY("A_M_Y_METHHEAD_01");
}

Hash PickGangModel(void)
{
    if (GET_RANDOM_INT_IN_RANGE(0, 2) == 0) return GET_HASH_KEY("G_M_Y_BALLASOUT_01");
    return GET_HASH_KEY("G_M_Y_FAMCA_01");
}

Hash PickCarModel(void)
{
    int r = GET_RANDOM_INT_IN_RANGE(0, 4);
    if (r == 0) return GET_HASH_KEY("SULTAN");
    if (r == 1) return GET_HASH_KEY("BUFFALO");
    if (r == 2) return GET_HASH_KEY("FUGITIVE");
    return GET_HASH_KEY("EMPEROR");
}

/* settings shared by every suspect we spawn */
void SetupSuspect(Ped p)
{
    SET_ENTITY_AS_MISSION_ENTITY(p, true, true);
    SET_PED_RELATIONSHIP_GROUP_HASH(p, gSuspectGroup);
    SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, true);
    SET_PED_KEEP_TASK(p, true);
    SET_PED_DROPS_WEAPONS_WHEN_DEAD(p, false);
}

void StartCallout(void)
{
    vector3 pos;
    float h;
    int i;
    Hash pedModel, carModel;

    if (!FindRoadSpot(150.0f, 300.0f, &pos, &h))
    {
        EndCallout("~b~Dispatch:~s~ Lost contact with the caller. Stand by.");
        return;
    }

    ResetSuspectGroup();

    if (gCallType == CALL_SHOTS) pedModel = PickGangModel();
    else                         pedModel = PickSuspectModel();
    if (!LoadModel(pedModel))
    {
        EndCallout("~b~Dispatch:~s~ Callout cancelled.");
        return;
    }

    if (gCallType == CALL_PURSUIT || gCallType == CALL_TRAFFIC)
    {
        carModel = PickCarModel();
        if (!LoadModel(carModel))
        {
            SET_MODEL_AS_NO_LONGER_NEEDED(pedModel);
            EndCallout("~b~Dispatch:~s~ Callout cancelled.");
            return;
        }
        gSuspectCar = CREATE_VEHICLE(carModel, pos, h, false, true);
        SET_ENTITY_AS_MISSION_ENTITY(gSuspectCar, true, true);
        if (gCallType == CALL_PURSUIT)
            SET_VEHICLE_IS_STOLEN(gSuspectCar, true);
        gSuspect = CREATE_PED_INSIDE_VEHICLE(gSuspectCar, PEDTYPE_CIVMALE, pedModel, -1, false, true);
        SET_MODEL_AS_NO_LONGER_NEEDED(carModel);
        TASK_VEHICLE_DRIVE_WANDER(gSuspect, gSuspectCar, 15.0f, DRIVE_NORMAL);
    }
    else
    {
        gSuspect = CREATE_PED(PEDTYPE_CIVMALE, pedModel, pos, h, false, true);
        if (gCallType == CALL_ARMED)
            GIVE_WEAPON_TO_PED(gSuspect, WEAPON_PISTOL, 300, false, true);
        if (gCallType == CALL_SHOTS)
            GIVE_WEAPON_TO_PED(gSuspect, WEAPON_MICROSMG, 500, false, true);

        /* extra people: the other brawler, or two more gang members */
        if (gCallType == CALL_FIGHT || gCallType == CALL_SHOTS)
        {
            for (i = 0; i < MAX_EXTRA; i++)
            {
                if (gCallType == CALL_FIGHT && i > 0)
                    break;
                gExtra[i] = CREATE_PED(PEDTYPE_CIVMALE, pedModel,
                                       Vector3(pos.x + 1.5f + i, pos.y + 1.0f, pos.z), h + 180.0f, false, true);
                SET_ENTITY_AS_MISSION_ENTITY(gExtra[i], true, true);
                SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(gExtra[i], true);
                SET_PED_KEEP_TASK(gExtra[i], true);
                if (gCallType == CALL_SHOTS)
                {
                    SetupSuspect(gExtra[i]);
                    GIVE_WEAPON_TO_PED(gExtra[i], WEAPON_PISTOL, 300, false, true);
                    gExtraBlip[i] = MakeBlip(gExtra[i], BLIPCOL_RED, "Suspect");
                    SET_BLIP_SCALE(gExtraBlip[i], 0.7f);
                }
            }
        }

        if (gCallType == CALL_FIGHT)
        {
            TASK_COMBAT_PED(gSuspect, gExtra[0], 0, 16);
            TASK_COMBAT_PED(gExtra[0], gSuspect, 0, 16);
        }
        else
            TASK_WANDER_STANDARD(gSuspect, 10.0f, 10);
    }
    SET_MODEL_AS_NO_LONGER_NEEDED(pedModel);

    SetupSuspect(gSuspect);

    if (gCallType == CALL_TRAFFIC)
        gSuspectBlip = MakeBlip(gSuspect, BLIPCOL_YELLOW, "Traffic Stop");
    else
        gSuspectBlip = MakeBlip(gSuspect, BLIPCOL_RED, "Suspect");
    SET_BLIP_ROUTE(gSuspectBlip, true);

    gAlerted = false;
    gHostile = false;
    gSurrendered = false;
    gCuffed = false;
    gBailed = false;
    gStopStage = 0;
    gStoppedSince = 0;
    gLastArrestTry = 0;
    gCallState = CS_ACTIVE;
    Notify("Responding. Follow the GPS route on your map.");
}

void SuspectFlee(void)
{
    CLEAR_PED_TASKS(gSuspect);
    TASK_SMART_FLEE_PED(gSuspect, gPed, 500.0f, -1, false, false);
}

void MakeGroupHostile(void)
{
    SET_RELATIONSHIP_BETWEEN_GROUPS(5, gSuspectGroup, GET_HASH_KEY("PLAYER"));
    SET_RELATIONSHIP_BETWEEN_GROUPS(5, gSuspectGroup, GET_HASH_KEY("COP"));
}

void PedFight(Ped p)
{
    SET_PED_COMBAT_ATTRIBUTES(p, 46, true);   /* always fight */
    SET_PED_FLEE_ATTRIBUTES(p, 0, false);
    CLEAR_PED_TASKS(p);
    TASK_COMBAT_PED(p, gPed, 0, 16);
}

void SuspectFight(void)
{
    gHostile = true;
    MakeGroupHostile();
    PedFight(gSuspect);
}

void AlertSuspect(void)
{
    int i;
    gAlerted = true;
    SET_BLIP_ROUTE(gSuspectBlip, false);

    if (gCallType == CALL_FOOT)
    {
        SuspectFlee();
        Notify("The suspect is ~r~running~s~! Catch up to arrest them.");
    }
    else if (gCallType == CALL_ARMED)
    {
        if (GET_RANDOM_INT_IN_RANGE(0, 100) < 60)
        {
            SuspectFight();
            Notify("~r~Shots fired!~s~ The suspect is armed and hostile!");
        }
        else
        {
            SuspectFlee();
            Notify("The armed suspect is fleeing. Use caution.");
        }
    }
    else if (gCallType == CALL_FIGHT)
    {
        /* the other brawler runs off - the aggressor is your suspect */
        if (PedOk(gExtra[0]))
        {
            CLEAR_PED_TASKS(gExtra[0]);
            TASK_SMART_FLEE_PED(gExtra[0], gSuspect, 200.0f, -1, false, false);
        }
        ReleaseExtras();
        if (GET_RANDOM_INT_IN_RANGE(0, 100) < 50)
        {
            SuspectFight();
            Notify("The aggressor turns on you! ~r~Subdue them~s~.");
        }
        else
        {
            SuspectFlee();
            Notify("The aggressor is ~r~running~s~! Catch up to arrest them.");
        }
    }
    else if (gCallType == CALL_SHOTS)
    {
        SuspectFight();
        for (i = 0; i < MAX_EXTRA; i++)
            if (PedOk(gExtra[i]))
                PedFight(gExtra[i]);
        Notify("~r~Shots fired!~s~ Take cover. Call for backup!");
    }
    else
    {
        SET_DRIVER_ABILITY(gSuspect, 1.0f);
        SET_DRIVER_AGGRESSIVENESS(gSuspect, 1.0f);
        SuspectFlee();   /* in a car this makes them drive away */
        Notify("~r~PURSUIT IN PROGRESS!~s~ Stop the vehicle.");
    }
}

/* The current suspect is dead or in custody. If more suspects are still
   active (shots fired), the next one becomes the suspect. */
void FinishSuspect(const char* doneMessage)
{
    int i;
    RemoveBlipSafe(&gSuspectBlip);
    ReleasePed(&gSuspect);

    for (i = 0; i < MAX_EXTRA; i++)
    {
        if (PedOk(gExtra[i]) && DistToEntity(gExtra[i]) < 250.0f)
        {
            gSuspect = gExtra[i];
            gExtra[i] = 0;
            RemoveBlipSafe(&gExtraBlip[i]);
            gSuspectBlip = MakeBlip(gSuspect, BLIPCOL_RED, "Suspect");
            gSurrendered = false;
            gCuffed = false;
            gCustody = CU_NONE;
            gLastArrestTry = 0;
            Notify("One suspect dealt with. ~r~More suspects are still active!~s~");
            return;
        }
    }
    EndCallout(doneMessage);
}

/* remove blips from extra suspects who are down */
void UpdateExtras(void)
{
    int i;
    for (i = 0; i < MAX_EXTRA; i++)
    {
        if (DOES_ENTITY_EXIST(gExtra[i]) && !PedOk(gExtra[i]))
        {
            RemoveBlipSafe(&gExtraBlip[i]);
            ReleasePed(&gExtra[i]);
        }
    }
}

/* ---- after the cuffs: escort -> your car -> station, or a transport van ---- */

void CallTransportVan(void)
{
    vector3 pos;
    float h;
    Hash vanModel = GET_HASH_KEY("POLICET");
    Hash copModel = GET_HASH_KEY("S_M_Y_COP_01");

    if (!FindRoadSpot(60.0f, 160.0f, &pos, &h) || !LoadModel(vanModel) || !LoadModel(copModel))
    {
        /* no van possible here: the suspect is taken away off-screen */
        DELETE_PED(&gSuspect);
        FinishSuspect("Suspect ~g~in custody~s~ and transported. Good work, officer!");
        return;
    }
    gVan = CREATE_VEHICLE(vanModel, pos, h, false, true);
    SET_ENTITY_AS_MISSION_ENTITY(gVan, true, true);
    gVanCop = CREATE_PED_INSIDE_VEHICLE(gVan, PEDTYPE_COP, copModel, -1, false, true);
    SetupCop(gVanCop);
    SET_DRIVER_ABILITY(gVanCop, 1.0f);
    SET_MODEL_AS_NO_LONGER_NEEDED(vanModel);
    SET_MODEL_AS_NO_LONGER_NEEDED(copModel);
    gVanBlip = MakeBlip(gVan, BLIPCOL_BLUE, "Transport Van");

    TASK_VEHICLE_DRIVE_TO_COORD(gVanCop, gVan, GET_ENTITY_COORDS(gSuspect, true), 20.0f, 1,
                                GET_ENTITY_MODEL(gVan), DRIVE_NORMAL, 8.0f, -1.0f);
    CLEAR_PED_TASKS(gSuspect);
    TASK_STAND_STILL(gSuspect, -1);

    gCustody = CU_WAIT_VAN;
    gCustodyTime = Now();
    gCustodyTaskTime = Now();
    Notify("~b~Dispatch:~s~ Transport van is on the way. Wait with the suspect.");
}

void UpdateCustody(void)
{
    Vehicle car;
    bool roomInCar;

    /* hands up -> cuffs */
    if (!gCuffed)
    {
        if (Now() - gSurrenderTime > 2500)
        {
            SET_ENABLE_HANDCUFFS(gSuspect, true);
            gCuffed = true;
            gCustody = CU_ESCORT;
            gCustodyTaskTime = 0;
            Notify("Suspect ~g~cuffed~s~. Walk them to your car, or call a transport van.");
        }
        return;
    }

    if (gCustody == CU_ESCORT)
    {
        /* the suspect follows you */
        if (Now() - gCustodyTaskTime > 3000)
        {
            TASK_FOLLOW_TO_OFFSET_OF_ENTITY(gSuspect, gPed, Vector3(0.6f, -1.2f, 0.0f), 1.5f, -1, 1.0f, true);
            gCustodyTaskTime = Now();
        }
        if (!IS_PED_ON_FOOT(gPed))
            return;

        car = GET_VEHICLE_PED_IS_IN(gPed, true);   /* the last car you used */
        roomInCar = DOES_ENTITY_EXIST(car) && !IS_ENTITY_DEAD(car) && DistToEntity(car) < 6.0f
                    && GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS(car) >= 3 && IS_VEHICLE_SEAT_FREE(car, 1);
        if (roomInCar)
        {
            gPrompt = "Press " ACTION_BTN " to put the suspect in the back seat.";
            if (gActionPressed)
            {
                gCustodyCar = car;
                CLEAR_PED_TASKS(gSuspect);
                TASK_ENTER_VEHICLE(gSuspect, car, 10000, 1, 1.0f, 1, 0);
                gCustody = CU_LOADING;
                gCustodyTime = Now();
            }
        }
        else
        {
            gPrompt = "Walk to your car, or press " ACTION_BTN " to call a transport van.";
            if (gActionPressed)
                CallTransportVan();
        }
        return;
    }

    if (gCustody == CU_LOADING)
    {
        if (IS_PED_IN_VEHICLE(gSuspect, gCustodyCar, false))
        {
            gCustody = CU_DRIVING;
            gBookStation = NearestStation();
            RemoveBlipSafe(&gSuspectBlip);
            SET_BLIP_ROUTE(gStationBlip[gBookStation], true);
            Notify("Suspect is in the car. Drive to the ~b~police station~s~ to book them.");
        }
        else if (Now() - gCustodyTime > 12000)
            SET_PED_INTO_VEHICLE(gSuspect, gCustodyCar, 1);   /* stuck? put them straight in */
        return;
    }

    if (gCustody == CU_DRIVING)
    {
        if (!DOES_ENTITY_EXIST(gCustodyCar) || !IS_PED_IN_VEHICLE(gSuspect, gCustodyCar, false))
        {
            /* car wrecked or suspect out: back to walking them */
            SET_BLIP_ROUTE(gStationBlip[gBookStation], false);
            gSuspectBlip = MakeBlip(gSuspect, BLIPCOL_RED, "Suspect");
            gCustody = CU_ESCORT;
            gCustodyTaskTime = 0;
            return;
        }
        if (FlatDist(PlayerPos(), StationPos(gBookStation)) < 30.0f)
        {
            SET_BLIP_ROUTE(gStationBlip[gBookStation], false);
            DELETE_PED(&gSuspect);
            gCustody = CU_NONE;
            FinishSuspect("Suspect ~g~booked~s~ at the station. Good work, officer! Code 4.");
        }
        return;
    }

    if (gCustody == CU_WAIT_VAN)
    {
        if (!DOES_ENTITY_EXIST(gVan) || IS_ENTITY_DEAD(gVan) || !PedOk(gVanCop) || Now() - gCustodyTime > 120000)
        {
            ReleaseVan();
            DELETE_PED(&gSuspect);
            gCustody = CU_NONE;
            FinishSuspect("Suspect ~g~in custody~s~ and transported. Good work, officer!");
            return;
        }
        if (DistBetween(gVan, gSuspect) < 15.0f)
        {
            TASK_ENTER_VEHICLE(gSuspect, gVan, 15000, 1, 1.0f, 1, 0);
            gCustody = CU_VAN_LOADING;
            gCustodyTime = Now();
        }
        else if (Now() - gCustodyTaskTime > 6000)
        {
            TASK_VEHICLE_DRIVE_TO_COORD(gVanCop, gVan, GET_ENTITY_COORDS(gSuspect, true), 20.0f, 1,
                                        GET_ENTITY_MODEL(gVan), DRIVE_NORMAL, 8.0f, -1.0f);
            gCustodyTaskTime = Now();
        }
        return;
    }

    if (gCustody == CU_VAN_LOADING)
    {
        if (Now() - gCustodyTime > 15000 && !IS_PED_IN_VEHICLE(gSuspect, gVan, false))
            SET_PED_INTO_VEHICLE(gSuspect, gVan, 1);
        if (IS_PED_IN_VEHICLE(gSuspect, gVan, false))
        {
            TASK_VEHICLE_DRIVE_WANDER(gVanCop, gVan, 15.0f, DRIVE_NORMAL);
            ReleaseVan();
            gCustody = CU_NONE;
            FinishSuspect("The transport van has the suspect. ~g~Code 4.~s~");
        }
    }
}

void TryArrest(void)
{
    int chance;

    gLastArrestTry = Now();

    if (gCallType == CALL_FOOT) chance = 60;
    else if (gCallType == CALL_ARMED) chance = 35;
    else if (gCallType == CALL_FIGHT) chance = 55;
    else if (gCallType == CALL_SHOTS) chance = 25;
    else chance = 50;

    /* a hurt suspect almost always gives up */
    if (GET_ENTITY_HEALTH(gSuspect) < 150)
        chance = 90;

    if (GET_RANDOM_INT_IN_RANGE(0, 100) < chance)
    {
        CLEAR_PED_TASKS_IMMEDIATELY(gSuspect);
        REMOVE_ALL_PED_WEAPONS(gSuspect, true);
        TASK_HANDS_UP(gSuspect, -1, gPed, -1, false);
        gSurrendered = true;
        gSurrenderTime = Now();
        Notify("\"OK, OK! Don't shoot!\"");
    }
    else
    {
        Notify("The suspect ~r~refuses to comply~s~!");
        if ((gCallType == CALL_ARMED || gCallType == CALL_SHOTS || gCallType == CALL_FIGHT) && GET_RANDOM_INT_IN_RANGE(0, 100) < 50)
            SuspectFight();
        else
            SuspectFlee();
    }
}

/* Traffic stop: pull the car over, then talk to the driver */
void UpdateTrafficStop(float dist)
{
    int r;

    if (!DOES_ENTITY_EXIST(gSuspectCar) || IS_ENTITY_DEAD(gSuspectCar))
    {
        /* car wrecked: treat it like a pursuit (driver will bail out) */
        gCallType = CALL_PURSUIT;
        gAlerted = true;
        return;
    }

    if (gStopStage == 0)
    {
        if (dist < 35.0f && IS_PED_IN_ANY_VEHICLE(gPed, false))
        {
            gPrompt = "Press " ACTION_BTN " to pull the vehicle over.";
            if (gActionPressed)
            {
                SET_BLIP_ROUTE(gSuspectBlip, false);
                if (GET_RANDOM_INT_IN_RANGE(0, 100) < 20)
                {
                    gCallType = CALL_PURSUIT;
                    AlertSuspect();
                    Notify("The driver ~r~won't stop~s~!");
                }
                else
                {
                    TASK_VEHICLE_TEMP_ACTION(gSuspect, gSuspectCar, 6, 120000);
                    SET_VEHICLE_INDICATOR_LIGHTS(gSuspectCar, 0, true);
                    SET_VEHICLE_INDICATOR_LIGHTS(gSuspectCar, 1, true);
                    gStopStage = 1;
                    Notify("The driver is pulling over...");
                }
            }
        }
        return;
    }

    if (gStopStage == 1)
    {
        if (GET_ENTITY_SPEED(gSuspectCar) < 1.0f)
        {
            gStopStage = 2;
            Notify("The vehicle has stopped. Walk up to the driver's window.");
        }
        return;
    }

    /* gStopStage == 2: stopped, waiting for you */
    if (dist < 4.0f && IS_PED_ON_FOOT(gPed))
    {
        gPrompt = "Press " ACTION_BTN " to talk to the driver.";
        if (gActionPressed)
        {
            SET_VEHICLE_INDICATOR_LIGHTS(gSuspectCar, 0, false);
            SET_VEHICLE_INDICATOR_LIGHTS(gSuspectCar, 1, false);
            r = GET_RANDOM_INT_IN_RANGE(0, 100);
            if (r < 65)
            {
                Notify("\"Sorry officer, I didn't see the sign.\" You issue a ~g~ticket~s~.");
                CLEAR_PED_TASKS(gSuspect);
                TASK_VEHICLE_DRIVE_WANDER(gSuspect, gSuspectCar, 12.0f, DRIVE_NORMAL);
                EndCallout("Traffic stop complete. Code 4.");
            }
            else if (r < 85)
            {
                gCallType = CALL_PURSUIT;
                CLEAR_PED_TASKS(gSuspect);
                AlertSuspect();
                Notify("The driver ~r~floors it~s~!");
            }
            else
            {
                Notify("~b~Dispatch:~s~ The driver has an ~r~outstanding warrant~s~!");
                gCallType = CALL_PURSUIT;   /* the pursuit code makes them bail out and run */
                gAlerted = true;
                CLEAR_PED_TASKS(gSuspect);
                TASK_LEAVE_VEHICLE(gSuspect, gSuspectCar, 256);
            }
        }
    }
}

void UpdateCallouts(void)
{
    float dist;
    float alertRange;

    if (gCallState == CS_NONE)
    {
        if (Now() > gNextCallTime)
            OfferCallout();
        return;
    }

    if (gCallState == CS_OFFERED)
    {
        gPrompt = "Press " ACTION_BTN " to respond to the callout.";
        if (gActionPressed)
            StartCallout();
        else if (Now() - gOfferTime > OFFER_TIMEOUT)
        {
            gCallState = CS_NONE;
            ScheduleNextCallout();
            Notify("~b~Dispatch:~s~ Another unit has taken that call.");
        }
        return;
    }

    /* ---- CS_ACTIVE ---- */
    UpdateExtras();

    if (!DOES_ENTITY_EXIST(gSuspect))
    {
        EndCallout("~b~Dispatch:~s~ Callout closed.");
        return;
    }
    if (IS_ENTITY_DEAD(gSuspect) || IS_PED_FATALLY_INJURED(gSuspect))
    {
        FinishSuspect("Suspect is down. ~g~Callout complete.~s~ Code 4.");
        return;
    }

    dist = DistToEntity(gSuspect);

    /* hands up -> cuffs -> escort / transport */
    if (gSurrendered)
    {
        UpdateCustody();
        return;
    }

    if (gCallType == CALL_TRAFFIC)
    {
        UpdateTrafficStop(dist);
        return;
    }

    if (gAlerted && dist > 500.0f)
    {
        EndCallout("You ~r~lost the suspect~s~. Dispatch has closed the call.");
        return;
    }

    if (!gAlerted)
    {
        if (gCallType == CALL_PURSUIT)     alertRange = 70.0f;
        else if (gCallType == CALL_SHOTS)  alertRange = 60.0f;
        else                               alertRange = 40.0f;
        if (dist < alertRange)
            AlertSuspect();
        return;
    }

    /* pursuit: when the car stops, the driver bails out and runs */
    if (gCallType == CALL_PURSUIT && !gBailed)
    {
        if (IS_PED_IN_ANY_VEHICLE(gSuspect, false) && DOES_ENTITY_EXIST(gSuspectCar) && !IS_ENTITY_DEAD(gSuspectCar))
        {
            if (GET_ENTITY_SPEED(gSuspectCar) < 2.0f)
            {
                if (gStoppedSince == 0) gStoppedSince = Now();
                if (Now() - gStoppedSince > 4000)
                {
                    TASK_LEAVE_VEHICLE(gSuspect, gSuspectCar, 256);
                    gStoppedSince = 0;
                }
            }
            else
                gStoppedSince = 0;
        }
        else if (!IS_PED_IN_ANY_VEHICLE(gSuspect, false))
        {
            gBailed = true;
            SuspectFlee();
            Notify("The suspect ~r~bailed out~s~ and is running on foot!");
        }
        return;
    }

    /* arrest when close and on foot */
    if (dist < 5.0f && !IS_PED_IN_ANY_VEHICLE(gSuspect, false) && IS_PED_ON_FOOT(gPed))
    {
        gPrompt = "Press " ACTION_BTN " to arrest the suspect.";
        if (gActionPressed && Now() - gLastArrestTry > 1500)
            TryArrest();
    }
}

/* ===================================================================== */
/*  DUTY                                                                 */
/* ===================================================================== */

/* Uniforms you can pick in the locker room (0 = keep your own clothes) */
Hash UniformModel(int item)
{
    if (item == MI_UNI_LSPD_M)    return GET_HASH_KEY("S_M_Y_COP_01");
    if (item == MI_UNI_LSPD_F)    return GET_HASH_KEY("S_F_Y_COP_01");
    if (item == MI_UNI_SHERIFF_M) return GET_HASH_KEY("S_M_Y_SHERIFF_01");
    if (item == MI_UNI_SHERIFF_F) return GET_HASH_KEY("S_F_Y_SHERIFF_01");
    if (item == MI_UNI_HIGHWAY)   return GET_HASH_KEY("S_M_Y_HWAYCOP_01");
    if (item == MI_UNI_SWAT)      return GET_HASH_KEY("S_M_Y_SWAT_01");
    return 0;
}

/* The patrol car that goes with each uniform */
Hash CruiserModel(void)
{
    if (gUniformItem == MI_UNI_SHERIFF_M || gUniformItem == MI_UNI_SHERIFF_F) return GET_HASH_KEY("SHERIFF2");
    if (gUniformItem == MI_UNI_HIGHWAY) return GET_HASH_KEY("POLICEB");
    if (gUniformItem == MI_UNI_SWAT)    return GET_HASH_KEY("RIOT");
    return GET_HASH_KEY("POLICE3");
}

void SpawnCruiserNear(vector3 where)
{
    vector3 pos;
    float h;
    Hash model = CruiserModel();

    if (!GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(where, &pos, &h, 1, 3.0f, 0))
        return;
    if (!LoadModel(model))
        return;
    gCruiser = CREATE_VEHICLE(model, pos, h, false, true);
    SET_ENTITY_AS_MISSION_ENTITY(gCruiser, true, true);
    SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER(gCruiser, true);
    SET_MODEL_AS_NO_LONGER_NEEDED(model);
}

void SpawnCruiser(void)
{
    SpawnCruiserNear(PlayerPos());
}

/* ---- remember what you had before duty, give it back afterwards ---- */

void SaveOneWeapon(const char* name)
{
    Hash w = GET_HASH_KEY(name);
    if (gSavedWeaponCount < MAX_SAVED_WEAPONS && HAS_PED_GOT_WEAPON(gPed, w, false))
    {
        gSavedWeapon[gSavedWeaponCount] = w;
        gSavedAmmo[gSavedWeaponCount] = GET_AMMO_IN_PED_WEAPON(gPed, w);
        gSavedWeaponCount++;
    }
}

int PropSlot(int i)
{
    if (i == 3) return 6;   /* watch    */
    if (i == 4) return 7;   /* bracelet */
    return i;               /* 0 hat, 1 glasses, 2 ears */
}

void SaveLoadout(void)
{
    int i;
    gSavedWeaponCount = 0;
    gSavedCurrentWeapon = GET_SELECTED_PED_WEAPON(gPed);

    SaveOneWeapon("WEAPON_KNIFE");          SaveOneWeapon("WEAPON_NIGHTSTICK");
    SaveOneWeapon("WEAPON_HAMMER");         SaveOneWeapon("WEAPON_BAT");
    SaveOneWeapon("WEAPON_GOLFCLUB");       SaveOneWeapon("WEAPON_CROWBAR");
    SaveOneWeapon("WEAPON_BOTTLE");         SaveOneWeapon("WEAPON_DAGGER");
    SaveOneWeapon("WEAPON_PISTOL");         SaveOneWeapon("WEAPON_COMBATPISTOL");
    SaveOneWeapon("WEAPON_APPISTOL");       SaveOneWeapon("WEAPON_PISTOL50");
    SaveOneWeapon("WEAPON_SNSPISTOL");      SaveOneWeapon("WEAPON_HEAVYPISTOL");
    SaveOneWeapon("WEAPON_VINTAGEPISTOL");  SaveOneWeapon("WEAPON_STUNGUN");
    SaveOneWeapon("WEAPON_FLAREGUN");       SaveOneWeapon("WEAPON_MICROSMG");
    SaveOneWeapon("WEAPON_SMG");            SaveOneWeapon("WEAPON_ASSAULTSMG");
    SaveOneWeapon("WEAPON_GUSENBERG");      SaveOneWeapon("WEAPON_ASSAULTRIFLE");
    SaveOneWeapon("WEAPON_CARBINERIFLE");   SaveOneWeapon("WEAPON_ADVANCEDRIFLE");
    SaveOneWeapon("WEAPON_SPECIALCARBINE"); SaveOneWeapon("WEAPON_BULLPUPRIFLE");
    SaveOneWeapon("WEAPON_MG");             SaveOneWeapon("WEAPON_COMBATMG");
    SaveOneWeapon("WEAPON_PUMPSHOTGUN");    SaveOneWeapon("WEAPON_SAWNOFFSHOTGUN");
    SaveOneWeapon("WEAPON_ASSAULTSHOTGUN"); SaveOneWeapon("WEAPON_BULLPUPSHOTGUN");
    SaveOneWeapon("WEAPON_HEAVYSHOTGUN");   SaveOneWeapon("WEAPON_MUSKET");
    SaveOneWeapon("WEAPON_SNIPERRIFLE");    SaveOneWeapon("WEAPON_HEAVYSNIPER");
    SaveOneWeapon("WEAPON_MARKSMANRIFLE");  SaveOneWeapon("WEAPON_GRENADELAUNCHER");
    SaveOneWeapon("WEAPON_RPG");            SaveOneWeapon("WEAPON_HOMINGLAUNCHER");
    SaveOneWeapon("WEAPON_MINIGUN");        SaveOneWeapon("WEAPON_FIREWORK");
    SaveOneWeapon("WEAPON_GRENADE");        SaveOneWeapon("WEAPON_STICKYBOMB");
    SaveOneWeapon("WEAPON_PROXMINE");       SaveOneWeapon("WEAPON_SMOKEGRENADE");
    SaveOneWeapon("WEAPON_BZGAS");          SaveOneWeapon("WEAPON_MOLOTOV");
    SaveOneWeapon("WEAPON_FIREEXTINGUISHER"); SaveOneWeapon("WEAPON_PETROLCAN");
    SaveOneWeapon("WEAPON_FLARE");          SaveOneWeapon("WEAPON_SNOWBALL");
    SaveOneWeapon("WEAPON_BALL");           SaveOneWeapon("GADGET_PARACHUTE");

    /* clothes (only needed when we swap to the cop model) */
    for (i = 0; i < 12; i++)
    {
        gSavedDrawable[i] = GET_PED_DRAWABLE_VARIATION(gPed, i);
        gSavedTexture[i]  = GET_PED_TEXTURE_VARIATION(gPed, i);
        gSavedPalette[i]  = GET_PED_PALETTE_VARIATION(gPed, i);
    }
    for (i = 0; i < 5; i++)
    {
        gSavedProp[i]    = GET_PED_PROP_INDEX(gPed, PropSlot(i));
        gSavedPropTex[i] = GET_PED_PROP_TEXTURE_INDEX(gPed, PropSlot(i));
    }
    gHaveSavedLook = true;
}

void RestoreClothes(void)
{
    int i;
    if (!gHaveSavedLook)
        return;
    for (i = 0; i < 12; i++)
        SET_PED_COMPONENT_VARIATION(gPed, i, gSavedDrawable[i], gSavedTexture[i], gSavedPalette[i]);
    for (i = 0; i < 5; i++)
    {
        if (gSavedProp[i] == -1)
            CLEAR_PED_PROP(gPed, PropSlot(i));
        else
            SET_PED_PROP_INDEX(gPed, PropSlot(i), gSavedProp[i], gSavedPropTex[i], true);
    }
}

void RestoreWeapons(void)
{
    int i;
    REMOVE_ALL_PED_WEAPONS(gPed, true);   /* hand back the police kit */
    for (i = 0; i < gSavedWeaponCount; i++)
        GIVE_WEAPON_TO_PED(gPed, gSavedWeapon[i], gSavedAmmo[i], false, false);
    if (gSavedCurrentWeapon != 0)
        SET_CURRENT_PED_WEAPON(gPed, gSavedCurrentWeapon, true);
}

void WearModel(Hash model)
{
    if (!LoadModel(model))
        return;
    SET_PLAYER_MODEL(gPlayer, model);
    gPed = PLAYER_PED_ID();               /* the player ped changes after a model swap */
    SET_PED_DEFAULT_COMPONENT_VARIATION(gPed);
    SET_MODEL_AS_NO_LONGER_NEEDED(model);
}

void GiveCopKit(void)
{
    GIVE_WEAPON_TO_PED(gPed, WEAPON_NIGHTSTICK, 1, false, false);
    GIVE_WEAPON_TO_PED(gPed, WEAPON_STUNGUN, 100, false, false);
    GIVE_WEAPON_TO_PED(gPed, WEAPON_PUMPSHOTGUN, 60, false, false);
    if (gUniformItem == MI_UNI_SWAT)
        GIVE_WEAPON_TO_PED(gPed, WEAPON_CARBINERIFLE, 300, false, false);
    GIVE_WEAPON_TO_PED(gPed, WEAPON_PISTOL, 250, false, true);
    SET_PED_ARMOUR(gPed, 100);
}

/* Change into the chosen uniform (or back into your own clothes) */
void PutOnUniform(int item)
{
    Hash model = UniformModel(item);
    gUniformItem = item;

    if (model != 0)
    {
        WearModel(model);
        gWearingUniform = true;
    }
    else if (gWearingUniform)
    {
        WearModel(gOldModel);
        RestoreClothes();
        gWearingUniform = false;
    }
    GiveCopKit();   /* a model swap removes weapons, so always re-issue the kit */
}

void GoOnDuty(int uniformItem)
{
    SaveLoadout();
    gOldModel = GET_ENTITY_MODEL(gPed);
    gWearingUniform = false;

    PutOnUniform(uniformItem);

    CLEAR_PLAYER_WANTED_LEVEL(gPlayer);
    SET_MAX_WANTED_LEVEL(0);
    SET_POLICE_IGNORE_PLAYER(gPlayer, true);

    ReleaseCar(&gCruiser);
    SpawnCruiserNear(PlayerPos());

    gOnDuty = true;
    gCallState = CS_NONE;
    gNextCallTime = Now() + 20000;
    Notify("You are now ~b~ON DUTY~s~. Your patrol car is parked outside. Hold D-pad Left for the Police Radio.");
}

void ChangeUniform(int uniformItem)
{
    PutOnUniform(uniformItem);
    Notify("Uniform changed.");
}

void GoOffDuty(void)
{
    if (!IS_PED_ON_FOOT(gPed))
    {
        Notify("Get out of your vehicle to go off duty.");
        return;
    }
    if (gCallState != CS_NONE)
        EndCallout(0);
    DismissBackup();
    ClearRoadblock();
    ReleaseAirUnit();
    ReleaseCar(&gCruiser);

    if (gWearingUniform)
    {
        WearModel(gOldModel);
        RestoreClothes();
        gWearingUniform = false;
    }
    RestoreWeapons();

    SET_MAX_WANTED_LEVEL(5);
    SET_POLICE_IGNORE_PLAYER(gPlayer, false);
    gOnDuty = false;
    Notify("You are now ~r~OFF DUTY~s~.");
}

/* ===================================================================== */
/*  MENUS (Police Radio + Locker Room)                                   */
/* ===================================================================== */

const char* MenuLabel(int item)
{
    if (item == MI_GO_OFF_DUTY)   return "Go Off Duty";
    if (item == MI_REQUEST_CALL)  return "Request Callout";
    if (item == MI_RESPOND_CALL)  return "Respond to Callout";
    if (item == MI_END_CALL)      return "End Current Callout";
    if (item == MI_CALL_BACKUP)   return "Call for Backup";
    if (item == MI_SEND_BACKUP)   return "Send Backup Away";
    if (item == MI_PATROL_CAR)    return "Get a Patrol Car";
    if (item == MI_GPS_STATION)   return "GPS to Nearest Station";
    if (item == MI_SHOW_POS)      return gShowPos ? "Hide My Position" : "Show My Position";
    if (item == MI_ROADBLOCK)     return "Request Roadblock";
    if (item == MI_AIR_UNIT)      return "Request Air Unit";
    if (item == MI_UNI_LSPD_M)    return "LSPD Officer (Male)";
    if (item == MI_UNI_LSPD_F)    return "LSPD Officer (Female)";
    if (item == MI_UNI_SHERIFF_M) return "Sheriff Deputy (Male)";
    if (item == MI_UNI_SHERIFF_F) return "Sheriff Deputy (Female)";
    if (item == MI_UNI_HIGHWAY)   return "Highway Patrol";
    if (item == MI_UNI_SWAT)      return "SWAT";
    if (item == MI_UNI_OWN)       return "Keep My Own Clothes";
    return "Close";
}

bool IsUniformItem(int item)
{
    return item >= MI_UNI_LSPD_M && item <= MI_UNI_OWN;
}

void AddMenuItem(int item)
{
    if (gMenuCount < MENU_MAX)
    {
        gMenuItems[gMenuCount] = item;
        gMenuCount++;
    }
}

void BuildMenu(void)
{
    gMenuCount = 0;

    if (gMenuMode == MENU_LOCKER)
    {
        AddMenuItem(MI_UNI_LSPD_M);
        AddMenuItem(MI_UNI_LSPD_F);
        AddMenuItem(MI_UNI_SHERIFF_M);
        AddMenuItem(MI_UNI_SHERIFF_F);
        AddMenuItem(MI_UNI_HIGHWAY);
        AddMenuItem(MI_UNI_SWAT);
        AddMenuItem(MI_UNI_OWN);
        if (gOnDuty)
            AddMenuItem(MI_GO_OFF_DUTY);
        AddMenuItem(MI_CLOSE);
    }
    else if (!gOnDuty)
    {
        AddMenuItem(MI_GPS_STATION);
        AddMenuItem(MI_SHOW_POS);
        AddMenuItem(MI_CLOSE);
    }
    else
    {
        if (gCallState == CS_OFFERED)     AddMenuItem(MI_RESPOND_CALL);
        else if (gCallState == CS_ACTIVE) AddMenuItem(MI_END_CALL);
        else                              AddMenuItem(MI_REQUEST_CALL);

        if (gBackupState == BS_NONE) AddMenuItem(MI_CALL_BACKUP);
        else                         AddMenuItem(MI_SEND_BACKUP);

        /* pursuit support only while a suspect is on the loose */
        if (gCallState == CS_ACTIVE && gAlerted && !gSurrendered)
        {
            if (!gRoadblock && PedOk(gSuspect) && IS_PED_IN_ANY_VEHICLE(gSuspect, false))
                AddMenuItem(MI_ROADBLOCK);
            if (!gHeliActive)
                AddMenuItem(MI_AIR_UNIT);
        }

        AddMenuItem(MI_PATROL_CAR);
        AddMenuItem(MI_GPS_STATION);
        AddMenuItem(MI_SHOW_POS);
        AddMenuItem(MI_GO_OFF_DUTY);
        AddMenuItem(MI_CLOSE);
    }
    if (gMenuSel >= gMenuCount)
        gMenuSel = 0;
}

void OpenMenu(int mode)
{
    gMenuMode = mode;
    gMenuSel = 0;
    BuildMenu();
    gMenuOpen = true;
    PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", true);
}

void CloseMenu(void)
{
    gMenuOpen = false;
    PLAY_SOUND_FRONTEND(-1, "BACK", "HUD_FRONTEND_DEFAULT_SOUNDSET", true);
}

/* While the menu is open, stop the D-pad / X / O doing their normal jobs
   (phone, weapon wheel, character switch, jump, melee...) */
void BlockGameControls(void)
{
    DISABLE_CONTROL_ACTION(0, INPUT_PHONE, true);
    DISABLE_CONTROL_ACTION(0, INPUT_CHARACTER_WHEEL, true);
    DISABLE_CONTROL_ACTION(0, INPUT_SELECT_WEAPON, true);
    DISABLE_CONTROL_ACTION(0, INPUT_WEAPON_WHEEL_NEXT, true);
    DISABLE_CONTROL_ACTION(0, INPUT_WEAPON_WHEEL_PREV, true);
    DISABLE_CONTROL_ACTION(0, INPUT_SPRINT, true);
    DISABLE_CONTROL_ACTION(0, INPUT_JUMP, true);
    DISABLE_CONTROL_ACTION(0, INPUT_ENTER, true);
    DISABLE_CONTROL_ACTION(0, INPUT_MELEE_ATTACK_LIGHT, true);
    DISABLE_CONTROL_ACTION(0, INPUT_CONTEXT, true);
    DISABLE_CONTROL_ACTION(0, INPUT_DETONATE, true);
    DISABLE_CONTROL_ACTION(0, INPUT_VEH_HEADLIGHT, true);
    DISABLE_CONTROL_ACTION(0, INPUT_VEH_RADIO_WHEEL, true);
    DISABLE_CONTROL_ACTION(0, INPUT_VEH_CIN_CAM, true);
    DISABLE_CONTROL_ACTION(0, INPUT_VEH_SELECT_NEXT_WEAPON, true);
    DISABLE_CONTROL_ACTION(2, INPUT_FRONTEND_ACCEPT, true);
    DISABLE_CONTROL_ACTION(2, INPUT_FRONTEND_CANCEL, true);
}

/* ===================================================================== */
/*  POLICE STATIONS                                                      */
/* ===================================================================== */

void CreateStationBlips(void)
{
    int i;
    for (i = 0; i < STATION_COUNT; i++)
    {
        gStationBlip[i] = ADD_BLIP_FOR_COORD(StationPos(i));
        SET_BLIP_SPRITE(gStationBlip[i], BLIP_SPRITE_POLICE_STATION);
        SET_BLIP_COLOUR(gStationBlip[i], BLIPCOL_BLUE);
        SET_BLIP_AS_SHORT_RANGE(gStationBlip[i], true);
        BEGIN_TEXT_COMMAND_SET_BLIP_NAME("STRING");
        ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME("Police Station");
        END_TEXT_COMMAND_SET_BLIP_NAME(gStationBlip[i]);
    }
}

void DrawNumber(float value, int decimals, float x, float y)
{
    SET_TEXT_FONT(0);
    SET_TEXT_SCALE(1.0f, 0.40f);
    SET_TEXT_COLOUR(RGBA(255, 255, 255, 255));
    SET_TEXT_DROPSHADOW(0, RGBA(0, 0, 0, 255));
    BEGIN_TEXT_COMMAND_DISPLAY_TEXT("NUMBER");
    ADD_TEXT_COMPONENT_FLOAT(value, decimals);
    END_TEXT_COMMAND_DISPLAY_TEXT(Vector2(x, y));
}

/* Debug readout: stand where a marker should be and note these numbers */
void DrawMyPosition(void)
{
    vector3 p = PlayerPos();
    DRAW_RECT(Vector2(0.5f, 0.06f), Size(0.40f, 0.05f), RGBA(0, 0, 0, 170));
    DrawText("X", 0.32f, 0.045f, 0.40f, false, RGBA(90, 160, 255, 255));
    DrawNumber(p.x, 1, 0.335f, 0.045f);
    DrawText("Y", 0.42f, 0.045f, 0.40f, false, RGBA(90, 160, 255, 255));
    DrawNumber(p.y, 1, 0.435f, 0.045f);
    DrawText("Z", 0.52f, 0.045f, 0.40f, false, RGBA(90, 160, 255, 255));
    DrawNumber(p.z, 1, 0.535f, 0.045f);
    DrawText("H", 0.62f, 0.045f, 0.40f, false, RGBA(90, 160, 255, 255));
    DrawNumber(GET_ENTITY_HEADING(gPed), 0, 0.635f, 0.045f);
}

void SetGpsToNearestStation(void)
{
    vector3 s = StationPos(NearestStation());
    SET_NEW_WAYPOINT(Vector2(s.x, s.y));
    Notify("GPS set to the nearest ~b~police station~s~.");
}

/* Draw the marker at nearby stations and show the prompt when you stand in it */
void UpdateStations(void)
{
    int i;
    float d, gz;
    vector3 s;
    vector3 p = PlayerPos();

    gStationHere = -1;
    for (i = 0; i < STATION_COUNT; i++)
    {
        s = StationPos(i);
        d = FlatDist(p, s);
        if (d < 80.0f)
        {
            /* snap the marker onto the ground the first time we're close */
            if (!gStationZFixed[i])
            {
                gStationZ[i] = s.z - 1.0f;
                if (GET_GROUND_Z_FOR_3D_COORD(Vector3(s.x, s.y, s.z + 3.0f), &gz, false))
                {
                    gStationZ[i] = gz;
                    gStationZFixed[i] = true;
                }
            }
            DRAW_MARKER(1, Vector3(s.x, s.y, gStationZ[i]), Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 0.0f, 0.0f),
                        Vector3(1.2f, 1.2f, 0.8f), RGBA(90, 160, 255, 150), false, false, 2, false, 0, 0, false);
            if (d < 1.5f && IS_PED_ON_FOOT(gPed))
                gStationHere = i;
        }
    }

    if (gStationHere >= 0 && !gMenuOpen)
    {
        if (gOnDuty) gPrompt = "Press " ACTION_BTN " to open the locker room (change uniform or go off duty).";
        else         gPrompt = "Press " ACTION_BTN " to open the locker room and go on duty.";
        if (gActionPressed)
        {
            gActionPressed = false;   /* don't let anything else use this press */
            OpenMenu(MENU_LOCKER);
        }
    }
}

void RequestCallout(void)
{
    gCallType = RandomCallType();
    StartCallout();
}

void RunMenuItem(int item)
{
    CloseMenu();

    if (IsUniformItem(item))
    {
        if (gOnDuty) ChangeUniform(item);
        else         GoOnDuty(item);
    }
    else if (item == MI_GO_OFF_DUTY)  GoOffDuty();
    else if (item == MI_REQUEST_CALL) RequestCallout();
    else if (item == MI_RESPOND_CALL) StartCallout();
    else if (item == MI_END_CALL)     EndCallout("~b~Dispatch:~s~ Callout cancelled. Back on patrol.");
    else if (item == MI_CALL_BACKUP)  CallBackup();
    else if (item == MI_GPS_STATION)  SetGpsToNearestStation();
    else if (item == MI_SHOW_POS)     gShowPos = !gShowPos;
    else if (item == MI_ROADBLOCK)    RequestRoadblock();
    else if (item == MI_AIR_UNIT)     RequestAirUnit();
    else if (item == MI_SEND_BACKUP)
    {
        DismissBackup();
        Notify("Backup unit released.");
    }
    else if (item == MI_PATROL_CAR)
    {
        if (IS_PED_IN_ANY_VEHICLE(gPed, false))
            Notify("You're already in a vehicle.");
        else
        {
            ReleaseCar(&gCruiser);
            SpawnCruiser();
            Notify("A patrol car has been parked nearby.");
        }
    }
}

void DrawMenu(void)
{
    int i;
    float x = 0.16f;
    float top = 0.22f;
    float rowH = 0.04f;
    float w = 0.24f;

    /* title */
    DRAW_RECT(Vector2(x, top - rowH), Size(w, rowH), RGBA(20, 50, 120, 230));
    if (gMenuMode == MENU_LOCKER)
        DrawText("LOCKER ROOM", x, top - rowH - 0.016f, 0.45f, true, RGBA(255, 255, 255, 255));
    else
        DrawText("POLICE RADIO", x, top - rowH - 0.016f, 0.45f, true, RGBA(255, 255, 255, 255));

    for (i = 0; i < gMenuCount; i++)
    {
        float y = top + rowH * i;
        if (i == gMenuSel)
        {
            DRAW_RECT(Vector2(x, y), Size(w, rowH), RGBA(90, 160, 255, 220));
            DrawText(MenuLabel(gMenuItems[i]), x, y - 0.014f, 0.38f, true, RGBA(0, 0, 0, 255));
        }
        else
        {
            DRAW_RECT(Vector2(x, y), Size(w, rowH), RGBA(0, 0, 0, 170));
            DrawText(MenuLabel(gMenuItems[i]), x, y - 0.014f, 0.38f, true, RGBA(255, 255, 255, 255));
        }
    }

    DrawText("Up/Down: Move   X: Select   O: Close", x, top + rowH * gMenuCount - 0.008f, 0.30f, true, RGBA(220, 220, 220, 255));
}

void UpdateMenu(void)
{
    BlockGameControls();
    BuildMenu();

    /* walked out of the locker marker -> close the locker menu */
    if (gMenuMode == MENU_LOCKER && gStationHere < 0)
    {
        CloseMenu();
        return;
    }

    if (IS_DISABLED_CONTROL_JUST_PRESSED(2, KEY_MENU_DOWN))
    {
        gMenuSel++;
        if (gMenuSel >= gMenuCount) gMenuSel = 0;
        PLAY_SOUND_FRONTEND(-1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", true);
    }
    else if (IS_DISABLED_CONTROL_JUST_PRESSED(2, KEY_MENU_UP))
    {
        gMenuSel--;
        if (gMenuSel < 0) gMenuSel = gMenuCount - 1;
        PLAY_SOUND_FRONTEND(-1, "NAV_UP_DOWN", "HUD_FRONTEND_DEFAULT_SOUNDSET", true);
    }
    else if (IS_DISABLED_CONTROL_JUST_PRESSED(2, KEY_MENU_OK))
    {
        RunMenuItem(gMenuItems[gMenuSel]);
        return;
    }
    else if (IS_DISABLED_CONTROL_JUST_PRESSED(2, KEY_MENU_BACK))
    {
        CloseMenu();
        return;
    }
    DrawMenu();
}

/* Hold KEY_RADIO to open/close the Police Radio (a quick tap does nothing) */
void CheckRadioButton(void)
{
    if (IS_DISABLED_CONTROL_PRESSED(2, KEY_RADIO))
    {
        if (gRadioHoldStart == 0)
            gRadioHoldStart = Now();
        else if (!gRadioHoldUsed && Now() - gRadioHoldStart > RADIO_HOLD_MS)
        {
            gRadioHoldUsed = true;
            if (gMenuOpen) CloseMenu();
            else OpenMenu(MENU_RADIO);
        }
    }
    else
    {
        gRadioHoldStart = 0;
        gRadioHoldUsed = false;
    }
}

/* ===================================================================== */
/*  MAIN LOOP                                                            */
/* ===================================================================== */

void main(void)
{
    gOnDuty = false;
    gMenuOpen = false;
    gCallState = CS_NONE;
    gBackupState = BS_NONE;
    gStationHere = -1;

    ADD_RELATIONSHIP_GROUP("PATROL_SUSPECTS", &gSuspectGroup);
    CreateStationBlips();

    WAIT(3000);
    Notify("~b~Liberty City Patrol~s~ loaded. Go to a ~b~police station~s~ (badge on the map) to start your shift.");

    while (true)
    {
        WAIT(0);

        gPlayer = PLAYER_ID();
        gPed = PLAYER_PED_ID();

        if (!IS_PLAYER_PLAYING(gPlayer) || IS_PLAYER_DEAD(gPlayer))
        {
            if (gMenuOpen) CloseMenu();
            if (gCallState != CS_NONE)
                EndCallout(0);
            continue;
        }

        if (IS_PAUSE_MENU_ACTIVE())
            continue;

        gPrompt = 0;
        gActionPressed = !gMenuOpen && IS_DISABLED_CONTROL_JUST_PRESSED(0, KEY_ACTION);

        UpdateStations();
        CheckRadioButton();
        if (gMenuOpen)
            UpdateMenu();

        if (gOnDuty)
        {
            /* keep the radio wheel from popping up while holding D-pad Left in a car */
            DISABLE_CONTROL_ACTION(0, INPUT_VEH_RADIO_WHEEL, true);

            DrawDutyHud();
            UpdateCallouts();
            UpdateBackup();
            UpdateRoadblock();
            UpdateAirUnit();
        }

        if (gShowPos)
            DrawMyPosition();

        if (!gMenuOpen)
            DrawPrompt();
    }
}
