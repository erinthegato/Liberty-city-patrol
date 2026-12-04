/*
 * Liberty City Patrol - The Ballad of Gay Tony (PS3) edition
 * An LCPDFR-style police mod for GTA IV: Episodes from Liberty City on a CFW PS3.
 *
 * Compile with SC-CL (makes patrol.sco):
 *   SC-CL.exe -platform=PSX -target=GTAIV_TBOGT -g -name=patrol -out-dir=out\ patrol.c -- -I "path/to/SC-CL/bin/include"
 *
 * How it works:
 *   Go to a police station (blue badge on the map), stand in the blue marker
 *   and press D-pad Right to open the Locker Room: pick a uniform -> on duty.
 *   HOLD D-pad Left  = Police Radio menu (Up/Down move, X select, O close)
 *   D-pad Right      = the action shown in the help box (top left)
 *
 * SC-CL's GTA IV mode has problems with `switch` and function pointers,
 * so this file only uses if/else.
 * Offline only.
 */

/* Workaround: SC-CL never defines TARGET_RDR2, which breaks GTA IV builds. */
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

#define PAD             0
#define KEY_RADIO       DPAD_LEFT    /* HOLD: open/close the Police Radio        */
#define KEY_ACTION      DPAD_RIGHT   /* TAP: the action in the help box          */
#define KEY_MENU_UP     DPAD_UP
#define KEY_MENU_DOWN   DPAD_DOWN
#define KEY_MENU_OK     16           /* Cross (X) on PS3                         */
#define KEY_MENU_BACK   17           /* Circle (O) on PS3                        */
#define RADIO_HOLD_MS   500
#define ACTION_BTN      "D-pad Right"

#define CALLOUT_MIN_WAIT   45000
#define CALLOUT_MAX_WAIT   100000
#define OFFER_TIMEOUT      15000

/* Ped type used for script peds (Rockstar's own scripts use 26) */
#define PEDTYPE_MISSION 26

#define CALL_FOOT     1   /* robbery suspect on foot   */
#define CALL_ARMED    2   /* armed suspect             */
#define CALL_PURSUIT  3   /* stolen car / pursuit      */
#define CALL_TRAFFIC  4   /* traffic stop              */
#define CALL_FIGHT    5   /* street fight              */
#define CALL_SHOTS    6   /* shots fired, armed gang   */
#define CALL_LAST     6

#define CS_NONE     0
#define CS_OFFERED  1
#define CS_ACTIVE   2

#define BS_NONE     0
#define BS_DRIVING  1
#define BS_ONSCENE  2

#define CU_NONE        0
#define CU_ESCORT      1   /* suspect walks behind you      */
#define CU_LOADING     2   /* suspect getting into your car */
#define CU_DRIVING     3   /* drive to a station            */
#define CU_WAIT_VAN    4   /* transport van on its way      */
#define CU_VAN_LOADING 5   /* suspect getting into the van  */

#define MAX_EXTRA      2
#define STATION_COUNT  9
#define RB_COUNT       2

/* menus */
#define MENU_RADIO   0
#define MENU_LOCKER  1
#define MENU_MAX     12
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
#define MI_UNI_LCPD       20
#define MI_UNI_VETERAN    21
#define MI_UNI_TRAFFIC    22
#define MI_UNI_TROOPER    23
#define MI_UNI_NOOSE      24
#define MI_UNI_FIB        25
#define MI_UNI_OWN        26

/* ===================================================================== */
/*  GLOBAL STATE                                                         */
/* ===================================================================== */

Player  gPlayer;
Ped     gPed;
Vehicle gLastCar;        /* last car the player sat in */

bool    gOnDuty;
uint    gOldModel;
bool    gWearingUniform;
int     gUniformItem;
Vehicle gCruiser;

/* what you had before duty */
#define WEAPON_SLOTS 11
uint    gSavedWeapon[WEAPON_SLOTS];
uint    gSavedAmmo[WEAPON_SLOTS];
uint    gSavedCurrentWeapon;
uint    gSavedDrawable[11];
uint    gSavedTexture[11];
uint    gSavedProp[2];
bool    gHaveSavedLook;

/* callout */
int     gCallState;
int     gCallType;
uint    gNextCallTime;
uint    gOfferTime;
Ped     gSuspect;
Vehicle gSuspectCar;
Blip    gSuspectBlip;
Ped     gExtra[MAX_EXTRA];
Blip    gExtraBlip[MAX_EXTRA];
bool    gAlerted;
bool    gHostile;
bool    gSurrendered;
bool    gCuffed;
bool    gBailed;
uint    gSurrenderTime;
uint    gLastArrestTry;
uint    gStoppedSince;
int     gStopStage;
uint    gStopTime;

/* custody */
int     gCustody;
uint    gCustodyTime;
uint    gCustodyTaskTime;
int     gBookStation;
Vehicle gCustodyCar;
Vehicle gVan;
Ped     gVanCop;
Blip    gVanBlip;

/* backup */
int     gBackupState;
Vehicle gBackupCar;
Ped     gCop1;
Ped     gCop2;
Blip    gBackupBlip;
uint    gBackupTaskTime;
uint    gBackupIdleSince;
bool    gBackupFighting;

/* pursuit support */
Vehicle gRbCar[RB_COUNT];
Ped     gRbCop[RB_COUNT];
bool    gRoadblock;
uint    gRbTime;
Vehicle gHeli;
Ped     gPilot;
Blip    gHeliBlip;
bool    gHeliActive;
uint    gHeliTaskTime;

/* stations */
Blip    gStationBlip[STATION_COUNT];
float   gMarkerX[STATION_COUNT];
float   gMarkerY[STATION_COUNT];
float   gMarkerZ[STATION_COUNT];
bool    gMarkerReady[STATION_COUNT];
int     gStationHere;
bool    gShowPos;

/* controls / on-screen */
const char* gPrompt;
const char* gShownPrompt;
bool    gActionPressed;
uint    gRadioHoldStart;
bool    gRadioHoldUsed;

/* menus */
bool    gMenuOpen;
int     gMenuMode;
int     gMenuItems[MENU_MAX];
int     gMenuCount;
int     gMenuSel;

/* ===================================================================== */
/*  SMALL HELPERS                                                        */
/* ===================================================================== */

void Notify(const char* text)
{
    PRINT_STRING_WITH_LITERAL_STRING_NOW("STRING", text, 6000, 1);
}

void DrawText(const char* text, float x, float y, float scale, bool centre, int r, int g, int b)
{
    SET_TEXT_SCALE(scale * 0.7f, scale);
    SET_TEXT_COLOUR(r, g, b, 255);
    SET_TEXT_CENTRE(centre);
    SET_TEXT_DROPSHADOW(true, 0, 0, 0, 255);
    DISPLAY_TEXT_WITH_LITERAL_STRING(x, y, "STRING", text);
}

uint Now(void)
{
    uint t;
    GET_GAME_TIMER(&t);
    return t;
}

int RandInt(int min, int max)   /* max is exclusive */
{
    uint v;
    GENERATE_RANDOM_INT_IN_RANGE(min, max, &v);
    return v;
}

float RandFloat(float min, float max)
{
    float v;
    GENERATE_RANDOM_FLOAT_IN_RANGE(min, max, &v);
    return v;
}

bool LoadModel(uint model)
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

float DistToPed(Ped other)
{
    float px, py, pz, ox, oy, oz, d;
    GET_CHAR_COORDINATES(gPed, &px, &py, &pz);
    GET_CHAR_COORDINATES(other, &ox, &oy, &oz);
    GET_DISTANCE_BETWEEN_COORDS_3D(px, py, pz, ox, oy, oz, &d);
    return d;
}

float DistToCar(Vehicle v)
{
    float px, py, pz, ox, oy, oz, d;
    GET_CHAR_COORDINATES(gPed, &px, &py, &pz);
    GET_CAR_COORDINATES(v, &ox, &oy, &oz);
    GET_DISTANCE_BETWEEN_COORDS_3D(px, py, pz, ox, oy, oz, &d);
    return d;
}

float CarToPed(Vehicle v, Ped p)
{
    float ax, ay, az, bx, by, bz, d;
    GET_CAR_COORDINATES(v, &ax, &ay, &az);
    GET_CHAR_COORDINATES(p, &bx, &by, &bz);
    GET_DISTANCE_BETWEEN_COORDS_3D(ax, ay, az, bx, by, bz, &d);
    return d;
}

float FlatDistToPlayer(float x, float y)
{
    float px, py, pz, d;
    GET_CHAR_COORDINATES(gPed, &px, &py, &pz);
    GET_DISTANCE_BETWEEN_COORDS_2D(px, py, x, y, &d);
    return d;
}

/* Find a road spot between minDist and maxDist metres from the player */
bool FindRoadSpot(float minDist, float maxDist, float* x, float* y, float* z, float* heading)
{
    float px, py, pz, d;
    int tries;
    GET_CHAR_COORDINATES(gPed, &px, &py, &pz);
    for (tries = 0; tries < 15; tries++)
    {
        float tx = px + RandFloat(-maxDist, maxDist);
        float ty = py + RandFloat(-maxDist, maxDist);
        if (GET_CLOSEST_CAR_NODE_WITH_HEADING(tx, ty, pz, x, y, z, heading))
        {
            GET_DISTANCE_BETWEEN_COORDS_3D(px, py, pz, *x, *y, *z, &d);
            if (d >= minDist && d <= maxDist)
                return true;
        }
    }
    return false;
}

bool PedOk(Ped p)
{
    return DOES_CHAR_EXIST(p) && !IS_CHAR_DEAD(p) && !IS_CHAR_FATALLY_INJURED(p);
}

bool CarOk(Vehicle v)
{
    return DOES_VEHICLE_EXIST(v) && !IS_CAR_DEAD(v);
}

void ReleasePed(Ped* p)
{
    if (DOES_CHAR_EXIST(*p))
        MARK_CHAR_AS_NO_LONGER_NEEDED(p);
    *p = 0;
}

void ReleaseCar(Vehicle* v)
{
    if (DOES_VEHICLE_EXIST(*v))
        MARK_CAR_AS_NO_LONGER_NEEDED(v);
    *v = 0;
}

void RemoveBlipSafe(Blip* b)
{
    if (DOES_BLIP_EXIST(*b))
        REMOVE_BLIP(*b);
    *b = 0;
}

Blip BlipChar(Ped p, int colour, const char* name)
{
    Blip b;
    ADD_BLIP_FOR_CHAR(p, &b);
    CHANGE_BLIP_COLOUR(b, colour);
    CHANGE_BLIP_NAME_FROM_ASCII(b, name);
    return b;
}

Blip BlipCar(Vehicle v, int colour, const char* name)
{
    Blip b;
    ADD_BLIP_FOR_CAR(v, &b);
    CHANGE_BLIP_COLOUR(b, colour);
    CHANGE_BLIP_NAME_FROM_ASCII(b, name);
    SET_BLIP_AS_FRIENDLY(b, true);
    return b;
}

/* ---- police stations (X/Y of the station building) ---- */

float StationX(int i)
{
    if (i == 0) return 50.1f;     /* Middle Park East     */
    if (i == 1) return 85.2f;     /* East Holland         */
    if (i == 2) return 435.4f;    /* Fortside             */
    if (i == 3) return 974.9f;    /* Northern Gardens     */
    if (i == 4) return 2170.9f;   /* Francis Intl Airport */
    if (i == 5) return 1233.3f;   /* South Slopes         */
    if (i == 6) return 895.0f;    /* Hove Beach           */
    if (i == 7) return -927.7f;   /* Leftwood             */
    return -1715.0f;              /* Acter                */
}

float StationY(int i)
{
    if (i == 0) return 679.9f;
    if (i == 1) return 1189.8f;
    if (i == 2) return 1592.3f;
    if (i == 3) return 1870.5f;
    if (i == 4) return 448.9f;
    if (i == 5) return -89.1f;
    if (i == 6) return -357.4f;
    if (i == 7) return 1263.6f;
    return 276.3f;
}

int NearestStation(void)
{
    int i, best = 0;
    float d, bestD = 999999.0f;
    for (i = 0; i < STATION_COUNT; i++)
    {
        d = FlatDistToPlayer(StationX(i), StationY(i));
        if (d < bestD)
        {
            bestD = d;
            best = i;
        }
    }
    return best;
}

/* ---- the help box (top left) ---- */
void UpdatePrompt(void)
{
    if (gPrompt == gShownPrompt)
        return;
    if (gPrompt == 0)
        CLEAR_HELP();
    else
        PRINT_HELP_FOREVER_WITH_STRING_NO_SOUND("STRING", gPrompt);
    gShownPrompt = gPrompt;
}

void DrawDutyHud(void)
{
    DrawText("LCPD - ON DUTY", 0.90f, 0.05f, 0.40f, true, 90, 160, 255);
}

/* ===================================================================== */
/*  BACKUP                                                               */
/* ===================================================================== */

void SetupCop(Ped cop)
{
    SET_CHAR_RELATIONSHIP_GROUP(cop, RELATIONSHIP_GROUP_COP);
    SET_CHAR_RELATIONSHIP(cop, RELATIONSHIP_COMPANION, RELATIONSHIP_GROUP_PLAYER);
    GIVE_WEAPON_TO_CHAR(cop, WEAPON_PISTOL, 500, false);
    SET_CHAR_ACCURACY(cop, 70);
    SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(cop, true);
    SET_CHAR_KEEP_TASK(cop, true);
}

void DismissBackup(void)
{
    RemoveBlipSafe(&gBackupBlip);
    ReleasePed(&gCop1);
    ReleasePed(&gCop2);
    ReleaseCar(&gBackupCar);
    gBackupState = BS_NONE;
}

void BackupDriveToPlayer(void)
{
    float px, py, pz;
    GET_CHAR_COORDINATES(gPed, &px, &py, &pz);
    /* x, y, z, speed, ?, ?, driving mode, stop distance, ? */
    TASK_CAR_DRIVE_TO_COORD(gCop1, gBackupCar, px, py, pz, 25.0f, 1, 0, 2, 15.0f, -1);
}

void CallBackup(void)
{
    float x, y, z, h;
    uint carModel = GET_HASH_KEY("POLICE");
    uint copModel = GET_HASH_KEY("M_Y_COP");

    if (gBackupState != BS_NONE)
    {
        Notify("~b~Dispatch:~s~ A unit is already assigned to you.");
        return;
    }
    if (!FindRoadSpot(100.0f, 220.0f, &x, &y, &z, &h) || !LoadModel(carModel) || !LoadModel(copModel))
    {
        Notify("~b~Dispatch:~s~ No units available. Try again.");
        return;
    }

    CREATE_CAR(carModel, x, y, z, &gBackupCar, true);
    SET_CAR_HEADING(gBackupCar, h);
    SET_CAR_ON_GROUND_PROPERLY(gBackupCar);
    CREATE_CHAR_INSIDE_CAR(gBackupCar, PEDTYPE_MISSION, copModel, &gCop1);
    CREATE_CHAR_AS_PASSENGER(gBackupCar, PEDTYPE_MISSION, copModel, 0, &gCop2);
    MARK_MODEL_AS_NO_LONGER_NEEDED(carModel);
    MARK_MODEL_AS_NO_LONGER_NEEDED(copModel);
    SetupCop(gCop1);
    SetupCop(gCop2);
    SWITCH_CAR_SIREN(gBackupCar, true);
    gBackupBlip = BlipCar(gBackupCar, BLIP_COLOR_CYAN, "Backup");

    BackupDriveToPlayer();
    gBackupState = BS_DRIVING;
    gBackupTaskTime = Now();
    gBackupFighting = false;
    Notify("~b~Dispatch:~s~ Backup unit responding, code 3.");
}

void UpdateBackup(void)
{
    bool cop1ok, cop2ok, suspectActive;
    float sx, sy, sz, px, py, pz;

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
    if (DistToPed(cop1ok ? gCop1 : gCop2) > 400.0f)
    {
        DismissBackup();
        return;
    }

    suspectActive = gCallState == CS_ACTIVE && PedOk(gSuspect) && !gSurrendered;

    if (gBackupState == BS_DRIVING)
    {
        if (Now() - gBackupTaskTime < 3000)
            return;
        gBackupTaskTime = Now();

        /* during a car chase, the backup car chases the suspect */
        if (cop1ok && CarOk(gBackupCar) && suspectActive && gAlerted && IS_CHAR_IN_ANY_CAR(gSuspect))
        {
            TASK_CAR_MISSION_PED_TARGET(gCop1, gBackupCar, gSuspect, 4, 35.0f, 1, 5, 10);
            return;
        }
        if (!cop1ok || !CarOk(gBackupCar) || DistToPed(gCop1) < 30.0f)
        {
            if (cop1ok) TASK_LEAVE_CAR(gCop1, gBackupCar);
            if (cop2ok) TASK_LEAVE_CAR(gCop2, gBackupCar);
            if (DOES_VEHICLE_EXIST(gBackupCar)) SWITCH_CAR_SIREN(gBackupCar, false);
            gBackupState = BS_ONSCENE;
            gBackupIdleSince = Now();
            Notify("Backup has arrived on scene.");
            return;
        }
        BackupDriveToPlayer();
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
                if (cop1ok) TASK_COMBAT(gCop1, gSuspect);
                if (cop2ok) TASK_COMBAT(gCop2, gSuspect);
                gBackupFighting = true;
            }
        }
        else
        {
            GET_CHAR_COORDINATES(gSuspect, &sx, &sy, &sz);
            if (cop1ok) TASK_FOLLOW_NAV_MESH_TO_COORD(gCop1, sx, sy, sz, 2, -1, 1.0f);
            if (cop2ok) TASK_FOLLOW_NAV_MESH_TO_COORD(gCop2, sx, sy, sz, 2, -1, 1.0f);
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
    GET_CHAR_COORDINATES(gPed, &px, &py, &pz);
    if (cop1ok && DistToPed(gCop1) > 8.0f) TASK_FOLLOW_NAV_MESH_TO_COORD(gCop1, px + 2.0f, py, pz, 2, -1, 1.0f);
    if (cop2ok && DistToPed(gCop2) > 8.0f) TASK_FOLLOW_NAV_MESH_TO_COORD(gCop2, px - 2.0f, py, pz, 2, -1, 1.0f);
}

/* ===================================================================== */
/*  PURSUIT SUPPORT: roadblock + air unit, transport van                 */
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
    Vehicle sCar;
    float ax, ay, az, nx, ny, nz, h, cx, cy, cz;
    int i;
    uint carModel = GET_HASH_KEY("POLICE");
    uint copModel = GET_HASH_KEY("M_Y_COP");

    if (gRoadblock)
    {
        Notify("A roadblock is already set up.");
        return;
    }
    if (!(gCallState == CS_ACTIVE && gAlerted && PedOk(gSuspect) && IS_CHAR_IN_ANY_CAR(gSuspect)))
    {
        Notify("Roadblocks are only for vehicle pursuits.");
        return;
    }
    GET_CAR_CHAR_IS_USING(gSuspect, &sCar);
    GET_OFFSET_FROM_CAR_IN_WORLD_COORDS(sCar, 0.0f, 180.0f, 0.0f, &ax, &ay, &az);
    if (!GET_CLOSEST_CAR_NODE_WITH_HEADING(ax, ay, az, &nx, &ny, &nz, &h) || !LoadModel(carModel) || !LoadModel(copModel))
    {
        Notify("~b~Dispatch:~s~ Can't set up a roadblock there.");
        return;
    }

    /* two cars parked across the road, an officer behind each */
    CREATE_CAR(carModel, nx, ny, nz, &gRbCar[0], true);
    SET_CAR_HEADING(gRbCar[0], h + 90.0f);
    GET_OFFSET_FROM_CAR_IN_WORLD_COORDS(gRbCar[0], 0.0f, -2.8f, 0.0f, &cx, &cy, &cz);
    SET_CAR_COORDINATES(gRbCar[0], cx, cy, cz);
    GET_OFFSET_FROM_CAR_IN_WORLD_COORDS(gRbCar[0], 0.0f, 5.6f, 0.0f, &cx, &cy, &cz);
    CREATE_CAR(carModel, cx, cy, cz, &gRbCar[1], true);
    SET_CAR_HEADING(gRbCar[1], h + 90.0f);
    for (i = 0; i < RB_COUNT; i++)
    {
        SET_CAR_ON_GROUND_PROPERLY(gRbCar[i]);
        SWITCH_CAR_SIREN(gRbCar[i], true);
        GET_OFFSET_FROM_CAR_IN_WORLD_COORDS(gRbCar[i], -2.5f, 0.0f, 0.0f, &cx, &cy, &cz);
        CREATE_CHAR(PEDTYPE_MISSION, copModel, cx, cy, cz, &gRbCop[i], true);
        SetupCop(gRbCop[i]);
        TASK_AIM_GUN_AT_CHAR(gRbCop[i], gSuspect, 60000);
    }
    MARK_MODEL_AS_NO_LONGER_NEEDED(carModel);
    MARK_MODEL_AS_NO_LONGER_NEEDED(copModel);

    gRoadblock = true;
    gRbTime = Now();
    Notify("~b~Dispatch:~s~ Roadblock set up ahead of the suspect.");
}

void UpdateRoadblock(void)
{
    if (gRoadblock && (gCallState != CS_ACTIVE || Now() - gRbTime > 90000))
        ClearRoadblock();
}

void ReleaseAirUnit(void)
{
    RemoveBlipSafe(&gHeliBlip);
    ReleasePed(&gPilot);
    ReleaseCar(&gHeli);
    gHeliActive = false;
}

void HeliFollowSuspect(void)
{
    float sx, sy, sz;
    GET_CHAR_COORDINATES(gSuspect, &sx, &sy, &sz);
    TASK_HELI_MISSION(gPilot, gHeli, 0, 0, sx, sy, sz + 40.0f, 4, 30.0f, 5, -1.0f, (uint)sz + 1, 40);
}

void RequestAirUnit(void)
{
    float sx, sy, sz;
    uint heliModel = GET_HASH_KEY("POLMAV");
    uint pilotModel = GET_HASH_KEY("M_Y_COP");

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
    GET_CHAR_COORDINATES(gSuspect, &sx, &sy, &sz);
    CREATE_CAR(heliModel, sx + 80.0f, sy + 80.0f, sz + 80.0f, &gHeli, true);
    SET_CAR_ENGINE_ON(gHeli, true, true);
    SET_HELI_BLADES_FULL_SPEED(gHeli);
    CREATE_CHAR_INSIDE_CAR(gHeli, PEDTYPE_MISSION, pilotModel, &gPilot);
    SetupCop(gPilot);
    MARK_MODEL_AS_NO_LONGER_NEEDED(heliModel);
    MARK_MODEL_AS_NO_LONGER_NEEDED(pilotModel);
    HeliFollowSuspect();

    gHeliBlip = BlipCar(gHeli, BLIP_COLOR_CYAN, "Air Unit");
    gHeliTaskTime = Now();
    gHeliActive = true;
    Notify("~b~Air unit:~s~ Air One is up, tracking the suspect.");
}

void UpdateAirUnit(void)
{
    if (!gHeliActive)
        return;
    if (!CarOk(gHeli) || !PedOk(gPilot))
    {
        Notify("~r~Air unit is down!~s~");
        ReleaseAirUnit();
        return;
    }
    if (gCallState != CS_ACTIVE || !PedOk(gSuspect) || gSurrendered)
    {
        Notify("~b~Air unit:~s~ Air One returning to base.");
        ReleaseAirUnit();
        return;
    }
    if (Now() - gHeliTaskTime > 3000)
    {
        HeliFollowSuspect();
        gHeliTaskTime = Now();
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
    gNextCallTime = Now() + RandInt(CALLOUT_MIN_WAIT, CALLOUT_MAX_WAIT);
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
    ClearRoadblock();
    ReleaseVan();
    if (gCustody == CU_DRIVING)
        SET_ROUTE(gStationBlip[gBookStation], false);
    gCustody = CU_NONE;
    gCallState = CS_NONE;
    ScheduleNextCallout();
}

int RandomCallType(void)
{
    return RandInt(CALL_FOOT, CALL_LAST + 1);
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

uint PickSuspectModel(void)
{
    int r = RandInt(0, 3);
    if (r == 0) return GET_HASH_KEY("M_Y_THIEF");
    if (r == 1) return GET_HASH_KEY("M_Y_GRUS_LO_01");
    return GET_HASH_KEY("M_Y_DRUG_01");
}

uint PickGangModel(void)
{
    if (RandInt(0, 2) == 0) return GET_HASH_KEY("M_Y_GAFR_LO_01");
    return GET_HASH_KEY("M_Y_GJAM_LO_01");
}

uint PickCarModel(void)
{
    int r = RandInt(0, 4);
    if (r == 0) return GET_HASH_KEY("SULTAN");
    if (r == 1) return GET_HASH_KEY("PRIMO");
    if (r == 2) return GET_HASH_KEY("ORACLE");
    return GET_HASH_KEY("ESPERANTO");
}

void SetupSuspect(Ped p)
{
    SET_CHAR_RELATIONSHIP_GROUP(p, RELATIONSHIP_GROUP_CRIMINAL);
    SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(p, true);
    SET_CHAR_KEEP_TASK(p, true);
    SET_CHAR_DROPS_WEAPONS_WHEN_DEAD(p, false);
}

void StartCallout(void)
{
    float x, y, z, h;
    int i;
    uint pedModel, carModel;

    if (!FindRoadSpot(150.0f, 300.0f, &x, &y, &z, &h))
    {
        EndCallout("~b~Dispatch:~s~ Lost contact with the caller. Stand by.");
        return;
    }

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
            MARK_MODEL_AS_NO_LONGER_NEEDED(pedModel);
            EndCallout("~b~Dispatch:~s~ Callout cancelled.");
            return;
        }
        CREATE_CAR(carModel, x, y, z, &gSuspectCar, true);
        SET_CAR_HEADING(gSuspectCar, h);
        SET_CAR_ON_GROUND_PROPERLY(gSuspectCar);
        CREATE_CHAR_INSIDE_CAR(gSuspectCar, PEDTYPE_MISSION, pedModel, &gSuspect);
        MARK_MODEL_AS_NO_LONGER_NEEDED(carModel);
        TASK_CAR_DRIVE_WANDER(gSuspect, gSuspectCar, 14.0f, DRIVING_STYLE_NORMAL);
    }
    else
    {
        CREATE_CHAR(PEDTYPE_MISSION, pedModel, x, y, z, &gSuspect, true);
        SET_CHAR_HEADING(gSuspect, h);
        if (gCallType == CALL_ARMED)
            GIVE_WEAPON_TO_CHAR(gSuspect, WEAPON_PISTOL, 300, false);
        if (gCallType == CALL_SHOTS)
            GIVE_WEAPON_TO_CHAR(gSuspect, WEAPON_MICRO_UZI, 500, false);

        if (gCallType == CALL_FIGHT || gCallType == CALL_SHOTS)
        {
            for (i = 0; i < MAX_EXTRA; i++)
            {
                if (gCallType == CALL_FIGHT && i > 0)
                    break;
                CREATE_CHAR(PEDTYPE_MISSION, pedModel, x + 1.5f + i, y + 1.0f, z, &gExtra[i], true);
                SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(gExtra[i], true);
                SET_CHAR_KEEP_TASK(gExtra[i], true);
                if (gCallType == CALL_SHOTS)
                {
                    SetupSuspect(gExtra[i]);
                    GIVE_WEAPON_TO_CHAR(gExtra[i], WEAPON_PISTOL, 300, false);
                    gExtraBlip[i] = BlipChar(gExtra[i], BLIP_COLOR_RED, "Suspect");
                    CHANGE_BLIP_SCALE(gExtraBlip[i], 0.7f);
                }
            }
        }

        if (gCallType == CALL_FIGHT)
        {
            TASK_COMBAT(gSuspect, gExtra[0]);
            TASK_COMBAT(gExtra[0], gSuspect);
        }
        else
            TASK_WANDER_STANDARD(gSuspect);
    }
    MARK_MODEL_AS_NO_LONGER_NEEDED(pedModel);
    SetupSuspect(gSuspect);

    if (gCallType == CALL_TRAFFIC)
        gSuspectBlip = BlipChar(gSuspect, BLIP_COLOR_YELLOW, "Traffic Stop");
    else
        gSuspectBlip = BlipChar(gSuspect, BLIP_COLOR_RED, "Suspect");
    SET_ROUTE(gSuspectBlip, true);

    gAlerted = false;
    gHostile = false;
    gSurrendered = false;
    gCuffed = false;
    gBailed = false;
    gStopStage = 0;
    gStoppedSince = 0;
    gLastArrestTry = 0;
    gCustody = CU_NONE;
    gCallState = CS_ACTIVE;
    Notify("Responding. Follow the GPS route on your map.");
}

void SuspectFlee(void)
{
    CLEAR_CHAR_TASKS(gSuspect);
    TASK_SMART_FLEE_CHAR(gSuspect, gPed, 300.0f, 600000);
}

void PedFight(Ped p)
{
    SET_CHAR_AS_ENEMY(p, true);
    SET_CHAR_WANTED_BY_POLICE(p, true);
    CLEAR_CHAR_TASKS(p);
    TASK_COMBAT(p, gPed);
}

void SuspectFight(void)
{
    gHostile = true;
    PedFight(gSuspect);
}

void AlertSuspect(void)
{
    int i;
    gAlerted = true;
    SET_ROUTE(gSuspectBlip, false);

    if (gCallType == CALL_FOOT)
    {
        SuspectFlee();
        Notify("The suspect is ~r~running~s~! Catch up to arrest them.");
    }
    else if (gCallType == CALL_ARMED)
    {
        if (RandInt(0, 100) < 60)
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
        if (PedOk(gExtra[0]))
        {
            CLEAR_CHAR_TASKS(gExtra[0]);
            TASK_SMART_FLEE_CHAR(gExtra[0], gSuspect, 200.0f, 60000);
        }
        ReleaseExtras();
        if (RandInt(0, 100) < 50)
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
        CLEAR_CHAR_TASKS(gSuspect);
        TASK_CAR_DRIVE_WANDER(gSuspect, gSuspectCar, 40.0f, DRIVING_STYLE_IGNORE_LIGHTS_AND_LANES);
        SET_CHAR_WANTED_BY_POLICE(gSuspect, true);
        Notify("~r~PURSUIT IN PROGRESS!~s~ Stop the vehicle.");
    }
}

/* Current suspect is dead or in custody. If more are still active
   (shots fired), the next one becomes the suspect. */
void FinishSuspect(const char* doneMessage)
{
    int i;
    RemoveBlipSafe(&gSuspectBlip);
    ReleasePed(&gSuspect);

    for (i = 0; i < MAX_EXTRA; i++)
    {
        if (PedOk(gExtra[i]) && DistToPed(gExtra[i]) < 250.0f)
        {
            gSuspect = gExtra[i];
            gExtra[i] = 0;
            RemoveBlipSafe(&gExtraBlip[i]);
            gSuspectBlip = BlipChar(gSuspect, BLIP_COLOR_RED, "Suspect");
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

void UpdateExtras(void)
{
    int i;
    for (i = 0; i < MAX_EXTRA; i++)
    {
        if (DOES_CHAR_EXIST(gExtra[i]) && !PedOk(gExtra[i]))
        {
            RemoveBlipSafe(&gExtraBlip[i]);
            ReleasePed(&gExtra[i]);
        }
    }
}

/* ---- after the cuffs: escort -> your car -> station, or a transport van ---- */

void CallTransportVan(void)
{
    float x, y, z, h, sx, sy, sz;
    uint vanModel = GET_HASH_KEY("PSTOCKADE");
    uint copModel = GET_HASH_KEY("M_Y_COP");

    if (!FindRoadSpot(60.0f, 160.0f, &x, &y, &z, &h) || !LoadModel(vanModel) || !LoadModel(copModel))
    {
        DELETE_CHAR(&gSuspect);
        FinishSuspect("Suspect ~g~in custody~s~ and transported. Good work, officer!");
        return;
    }
    CREATE_CAR(vanModel, x, y, z, &gVan, true);
    SET_CAR_HEADING(gVan, h);
    CREATE_CHAR_INSIDE_CAR(gVan, PEDTYPE_MISSION, copModel, &gVanCop);
    SetupCop(gVanCop);
    MARK_MODEL_AS_NO_LONGER_NEEDED(vanModel);
    MARK_MODEL_AS_NO_LONGER_NEEDED(copModel);
    gVanBlip = BlipCar(gVan, BLIP_COLOR_CYAN, "Transport Van");

    GET_CHAR_COORDINATES(gSuspect, &sx, &sy, &sz);
    TASK_CAR_DRIVE_TO_COORD(gVanCop, gVan, sx, sy, sz, 18.0f, 1, 0, 2, 8.0f, -1);
    CLEAR_CHAR_TASKS(gSuspect);
    TASK_STAND_STILL(gSuspect, -1);

    gCustody = CU_WAIT_VAN;
    gCustodyTime = Now();
    gCustodyTaskTime = Now();
    Notify("~b~Dispatch:~s~ Transport van is on the way. Wait with the suspect.");
}

void UpdateCustody(void)
{
    uint seats;
    bool roomInCar;
    float sx, sy, sz;

    /* hands up -> cuffs */
    if (!gCuffed)
    {
        if (Now() - gSurrenderTime > 2500)
        {
            gCuffed = true;
            gCustody = CU_ESCORT;
            gCustodyTaskTime = 0;
            Notify("Suspect ~g~cuffed~s~. Walk them to your car, or call a transport van.");
        }
        return;
    }

    if (gCustody == CU_ESCORT)
    {
        if (Now() - gCustodyTaskTime > 3000)
        {
            TASK_GOTO_CHAR_OFFSET(gSuspect, gPed, -1, 0.6f, -1.2f);
            gCustodyTaskTime = Now();
        }
        if (!IS_CHAR_ON_FOOT(gPed))
            return;

        roomInCar = false;
        if (CarOk(gLastCar) && DistToCar(gLastCar) < 6.0f)
        {
            GET_MAXIMUM_NUMBER_OF_PASSENGERS(gLastCar, &seats);
            roomInCar = seats >= 3 && IS_CAR_PASSENGER_SEAT_FREE(gLastCar, 1);
        }
        if (roomInCar)
        {
            gPrompt = "Press " ACTION_BTN " to put the suspect in the back seat.";
            if (gActionPressed)
            {
                gCustodyCar = gLastCar;
                CLEAR_CHAR_TASKS(gSuspect);
                TASK_ENTER_CAR_AS_PASSENGER(gSuspect, gCustodyCar, 10000, 1);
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
        if (IS_CHAR_IN_CAR(gSuspect, gCustodyCar))
        {
            gCustody = CU_DRIVING;
            gBookStation = NearestStation();
            RemoveBlipSafe(&gSuspectBlip);
            SET_ROUTE(gStationBlip[gBookStation], true);
            Notify("Suspect is in the car. Drive to the ~b~police station~s~ to book them.");
        }
        else if (Now() - gCustodyTime > 12000 && CarOk(gCustodyCar))
            WARP_CHAR_INTO_CAR_AS_PASSENGER(gSuspect, gCustodyCar, 1);
        return;
    }

    if (gCustody == CU_DRIVING)
    {
        if (!CarOk(gCustodyCar) || !IS_CHAR_IN_CAR(gSuspect, gCustodyCar))
        {
            SET_ROUTE(gStationBlip[gBookStation], false);
            gSuspectBlip = BlipChar(gSuspect, BLIP_COLOR_RED, "Suspect");
            gCustody = CU_ESCORT;
            gCustodyTaskTime = 0;
            return;
        }
        if (FlatDistToPlayer(StationX(gBookStation), StationY(gBookStation)) < 40.0f)
        {
            SET_ROUTE(gStationBlip[gBookStation], false);
            DELETE_CHAR(&gSuspect);
            gCustody = CU_NONE;
            FinishSuspect("Suspect ~g~booked~s~ at the station. Good work, officer! Code 4.");
        }
        return;
    }

    if (gCustody == CU_WAIT_VAN)
    {
        if (!CarOk(gVan) || !PedOk(gVanCop) || Now() - gCustodyTime > 120000)
        {
            ReleaseVan();
            DELETE_CHAR(&gSuspect);
            gCustody = CU_NONE;
            FinishSuspect("Suspect ~g~in custody~s~ and transported. Good work, officer!");
            return;
        }
        if (CarToPed(gVan, gSuspect) < 15.0f)
        {
            TASK_ENTER_CAR_AS_PASSENGER(gSuspect, gVan, 15000, 1);
            gCustody = CU_VAN_LOADING;
            gCustodyTime = Now();
        }
        else if (Now() - gCustodyTaskTime > 6000)
        {
            GET_CHAR_COORDINATES(gSuspect, &sx, &sy, &sz);
            TASK_CAR_DRIVE_TO_COORD(gVanCop, gVan, sx, sy, sz, 18.0f, 1, 0, 2, 8.0f, -1);
            gCustodyTaskTime = Now();
        }
        return;
    }

    if (gCustody == CU_VAN_LOADING)
    {
        if (Now() - gCustodyTime > 15000 && CarOk(gVan) && !IS_CHAR_IN_CAR(gSuspect, gVan))
            WARP_CHAR_INTO_CAR_AS_PASSENGER(gSuspect, gVan, 1);
        if (IS_CHAR_IN_CAR(gSuspect, gVan))
        {
            TASK_CAR_DRIVE_WANDER(gVanCop, gVan, 15.0f, DRIVING_STYLE_NORMAL);
            ReleaseVan();
            gCustody = CU_NONE;
            FinishSuspect("The transport van has the suspect. ~g~Code 4.~s~");
        }
    }
}

void TryArrest(void)
{
    int chance;
    uint health;

    gLastArrestTry = Now();

    if (gCallType == CALL_FOOT) chance = 60;
    else if (gCallType == CALL_ARMED) chance = 35;
    else if (gCallType == CALL_FIGHT) chance = 55;
    else if (gCallType == CALL_SHOTS) chance = 25;
    else chance = 50;

    GET_CHAR_HEALTH(gSuspect, &health);
    if (health < 150) chance = 90;   /* a hurt suspect almost always gives up */

    if (RandInt(0, 100) < chance)
    {
        CLEAR_CHAR_TASKS_IMMEDIATELY(gSuspect);
        REMOVE_ALL_CHAR_WEAPONS(gSuspect);
        SET_CHAR_AS_ENEMY(gSuspect, false);
        SET_CHAR_WANTED_BY_POLICE(gSuspect, false);
        TASK_HANDS_UP(gSuspect, 10000);
        gSurrendered = true;
        gSurrenderTime = Now();
        Notify("\"OK, OK! Don't shoot!\"");
    }
    else
    {
        Notify("The suspect ~r~refuses to comply~s~!");
        if ((gCallType == CALL_ARMED || gCallType == CALL_SHOTS || gCallType == CALL_FIGHT) && RandInt(0, 100) < 50)
            SuspectFight();
        else
            SuspectFlee();
    }
}

/* Traffic stop: pull the car over, then talk to the driver */
void UpdateTrafficStop(float dist)
{
    float speed;
    int r;

    if (!CarOk(gSuspectCar))
    {
        gCallType = CALL_PURSUIT;
        gAlerted = true;
        return;
    }

    if (gStopStage == 0)
    {
        if (dist < 35.0f && IS_CHAR_IN_ANY_CAR(gPed))
        {
            gPrompt = "Press " ACTION_BTN " to pull the vehicle over.";
            if (gActionPressed)
            {
                SET_ROUTE(gSuspectBlip, false);
                if (RandInt(0, 100) < 20)
                {
                    gCallType = CALL_PURSUIT;
                    AlertSuspect();
                    Notify("The driver ~r~won't stop~s~!");
                }
                else
                {
                    TASK_CAR_TEMP_ACTION(gSuspect, gSuspectCar, 1, 120000);
                    gStopStage = 1;
                    gStopTime = Now();
                    Notify("The driver is pulling over...");
                }
            }
        }
        return;
    }

    if (gStopStage == 1)
    {
        GET_CAR_SPEED(gSuspectCar, &speed);
        if (speed < 1.0f)
        {
            gStopStage = 2;
            Notify("The vehicle has stopped. Walk up to the driver's window.");
        }
        else if (Now() - gStopTime > 8000)
            SET_CAR_FORWARD_SPEED(gSuspectCar, 0.0f);   /* still rolling: stop it */
        return;
    }

    if (dist < 4.0f && IS_CHAR_ON_FOOT(gPed))
    {
        gPrompt = "Press " ACTION_BTN " to talk to the driver.";
        if (gActionPressed)
        {
            r = RandInt(0, 100);
            if (r < 65)
            {
                Notify("\"Sorry officer, I didn't see the sign.\" You issue a ~g~ticket~s~.");
                CLEAR_CHAR_TASKS(gSuspect);
                TASK_CAR_DRIVE_WANDER(gSuspect, gSuspectCar, 12.0f, DRIVING_STYLE_NORMAL);
                EndCallout("Traffic stop complete. Code 4.");
            }
            else if (r < 85)
            {
                gCallType = CALL_PURSUIT;
                CLEAR_CHAR_TASKS(gSuspect);
                AlertSuspect();
                Notify("The driver ~r~floors it~s~!");
            }
            else
            {
                Notify("~b~Dispatch:~s~ The driver has an ~r~outstanding warrant~s~!");
                gCallType = CALL_PURSUIT;   /* the pursuit code makes them bail and run */
                gAlerted = true;
                CLEAR_CHAR_TASKS(gSuspect);
                TASK_LEAVE_CAR(gSuspect, gSuspectCar);
            }
        }
    }
}

void UpdateCallouts(void)
{
    float dist, speed, alertRange;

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

    if (!DOES_CHAR_EXIST(gSuspect))
    {
        EndCallout("~b~Dispatch:~s~ Callout closed.");
        return;
    }
    if (IS_CHAR_DEAD(gSuspect) || IS_CHAR_FATALLY_INJURED(gSuspect))
    {
        FinishSuspect("Suspect is down. ~g~Callout complete.~s~ Code 4.");
        return;
    }

    dist = DistToPed(gSuspect);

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
        if (IS_CHAR_IN_ANY_CAR(gSuspect) && CarOk(gSuspectCar))
        {
            GET_CAR_SPEED(gSuspectCar, &speed);
            if (speed < 2.0f)
            {
                if (gStoppedSince == 0) gStoppedSince = Now();
                if (Now() - gStoppedSince > 4000)
                {
                    TASK_LEAVE_CAR(gSuspect, gSuspectCar);
                    gStoppedSince = 0;
                }
            }
            else
                gStoppedSince = 0;
        }
        else if (!IS_CHAR_IN_ANY_CAR(gSuspect))
        {
            gBailed = true;
            SuspectFlee();
            Notify("The suspect ~r~bailed out~s~ and is running on foot!");
        }
        return;
    }

    if (dist < 5.0f && !IS_CHAR_IN_ANY_CAR(gSuspect) && IS_CHAR_ON_FOOT(gPed))
    {
        gPrompt = "Press " ACTION_BTN " to arrest the suspect.";
        if (gActionPressed && Now() - gLastArrestTry > 1500)
            TryArrest();
    }
}

/* ===================================================================== */
/*  DUTY                                                                 */
/* ===================================================================== */

uint UniformModel(int item)
{
    if (item == MI_UNI_LCPD)    return GET_HASH_KEY("M_Y_COP");
    if (item == MI_UNI_VETERAN) return GET_HASH_KEY("M_M_FATCOP_01");
    if (item == MI_UNI_TRAFFIC) return GET_HASH_KEY("M_Y_COP_TRAFFIC");
    if (item == MI_UNI_TROOPER) return GET_HASH_KEY("M_Y_STROOPER");
    if (item == MI_UNI_NOOSE)   return GET_HASH_KEY("M_Y_SWAT");
    if (item == MI_UNI_FIB)     return GET_HASH_KEY("M_M_FBI");
    return 0;
}

uint CruiserModel(void)
{
    if (gUniformItem == MI_UNI_VETERAN || gUniformItem == MI_UNI_TRAFFIC) return GET_HASH_KEY("POLICE2");
    if (gUniformItem == MI_UNI_TROOPER) return GET_HASH_KEY("POLPATRIOT");
    if (gUniformItem == MI_UNI_NOOSE)   return GET_HASH_KEY("NOOSE");
    if (gUniformItem == MI_UNI_FIB)     return GET_HASH_KEY("FBI");
    return GET_HASH_KEY("POLICE");
}

void SpawnCruiser(void)
{
    float px, py, pz, x, y, z, h;
    uint model = CruiserModel();

    GET_CHAR_COORDINATES(gPed, &px, &py, &pz);
    if (!GET_CLOSEST_CAR_NODE_WITH_HEADING(px, py, pz, &x, &y, &z, &h) || !LoadModel(model))
        return;
    CREATE_CAR(model, x, y, z, &gCruiser, true);
    SET_CAR_HEADING(gCruiser, h);
    SET_CAR_ON_GROUND_PROPERLY(gCruiser);
    MARK_MODEL_AS_NO_LONGER_NEEDED(model);
}

void SaveLoadout(void)
{
    uint i, w, a0, a1;
    for (i = 0; i < WEAPON_SLOTS; i++)
    {
        GET_CHAR_WEAPON_IN_SLOT(gPed, i, &w, &a0, &a1);
        gSavedWeapon[i] = w;
        gSavedAmmo[i] = a0 + a1;
    }
    GET_CURRENT_CHAR_WEAPON(gPed, &gSavedCurrentWeapon);

    for (i = 0; i < 11; i++)
    {
        gSavedDrawable[i] = GET_CHAR_DRAWABLE_VARIATION(gPed, i);
        gSavedTexture[i]  = GET_CHAR_TEXTURE_VARIATION(gPed, i);
    }
    GET_CHAR_PROP_INDEX(gPed, 0, &gSavedProp[0]);
    GET_CHAR_PROP_INDEX(gPed, 1, &gSavedProp[1]);
    gHaveSavedLook = true;
}

void RestoreClothes(void)
{
    uint i;
    if (!gHaveSavedLook)
        return;
    for (i = 0; i < 11; i++)
        SET_CHAR_COMPONENT_VARIATION(gPed, i, gSavedDrawable[i], gSavedTexture[i]);
    for (i = 0; i < 2; i++)
    {
        if (gSavedProp[i] == 0xFFFFFFFF)
            CLEAR_CHAR_PROP(gPed, i);
        else
            SET_CHAR_PROP_INDEX(gPed, i, gSavedProp[i]);
    }
}

void RestoreWeapons(void)
{
    int i;
    REMOVE_ALL_CHAR_WEAPONS(gPed);   /* hand back the police kit */
    for (i = 0; i < WEAPON_SLOTS; i++)
        if (gSavedWeapon[i] != WEAPON_UNARMED)
            GIVE_WEAPON_TO_CHAR(gPed, gSavedWeapon[i], gSavedAmmo[i], false);
    if (gSavedCurrentWeapon != WEAPON_UNARMED)
        SET_CURRENT_CHAR_WEAPON(gPed, gSavedCurrentWeapon, true);
}

void WearModel(uint model)
{
    if (!LoadModel(model))
        return;
    CHANGE_PLAYER_MODEL(gPlayer, model);
    GET_PLAYER_CHAR(gPlayer, &gPed);   /* the player ped changes after a model swap */
    SET_CHAR_DEFAULT_COMPONENT_VARIATION(gPed);
    MARK_MODEL_AS_NO_LONGER_NEEDED(model);
}

void GiveCopKit(void)
{
    GIVE_WEAPON_TO_CHAR(gPed, WEAPON_SHOTGUN, 60, false);
    if (gUniformItem == MI_UNI_NOOSE)
        GIVE_WEAPON_TO_CHAR(gPed, WEAPON_M4, 300, false);
    if (gUniformItem == MI_UNI_FIB)
        GIVE_WEAPON_TO_CHAR(gPed, WEAPON_MP5, 300, false);
    GIVE_WEAPON_TO_CHAR(gPed, WEAPON_PISTOL, 250, false);
    SET_CURRENT_CHAR_WEAPON(gPed, WEAPON_PISTOL, true);
    ADD_ARMOUR_TO_CHAR(gPed, 100);
}

void PutOnUniform(int item)
{
    uint model = UniformModel(item);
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
    GiveCopKit();   /* a model swap removes weapons */
}

void GoOnDuty(int uniformItem)
{
    SaveLoadout();
    GET_CHAR_MODEL(gPed, &gOldModel);
    gWearingUniform = false;
    PutOnUniform(uniformItem);

    CLEAR_WANTED_LEVEL(gPlayer);
    SET_MAX_WANTED_LEVEL(0);
    SET_POLICE_IGNORE_PLAYER(gPlayer, true);

    ReleaseCar(&gCruiser);
    SpawnCruiser();

    gOnDuty = true;
    gCallState = CS_NONE;
    gNextCallTime = Now() + 20000;
    Notify("You are now ~b~ON DUTY~s~. Your patrol car is outside. Hold D-pad Left for the Police Radio.");
}

void GoOffDuty(void)
{
    if (!IS_CHAR_ON_FOOT(gPed))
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

    SET_MAX_WANTED_LEVEL(6);
    SET_POLICE_IGNORE_PLAYER(gPlayer, false);
    gOnDuty = false;
    Notify("You are now ~r~OFF DUTY~s~.");
}

/* ===================================================================== */
/*  STATIONS                                                             */
/* ===================================================================== */

void CreateStationBlips(void)
{
    int i;
    for (i = 0; i < STATION_COUNT; i++)
    {
        ADD_BLIP_FOR_COORD(StationX(i), StationY(i), 0.0f, &gStationBlip[i]);
        CHANGE_BLIP_SPRITE(gStationBlip[i], BLIP_POLICE_STATION);
        CHANGE_BLIP_COLOUR(gStationBlip[i], BLIP_COLOR_CYAN);
        SET_BLIP_AS_SHORT_RANGE(gStationBlip[i], true);
        CHANGE_BLIP_NAME_FROM_ASCII(gStationBlip[i], "Police Station");
    }
}

void SetGpsToNearestStation(void)
{
    int i, n = NearestStation();
    for (i = 0; i < STATION_COUNT; i++)
        SET_ROUTE(gStationBlip[i], i == n);
    Notify("GPS set to the nearest ~b~police station~s~.");
}

/* The station X/Y is the building itself, so the marker goes on the
   nearest pavement in front of it. Worked out once, when you get close. */
void PlaceMarker(int i)
{
    float px, py, pz, x, y, z;
    GET_CHAR_COORDINATES(gPed, &px, &py, &pz);
    if (GET_SAFE_POSITION_FOR_CHAR(StationX(i), StationY(i), pz, true, &x, &y, &z))
    {
        gMarkerX[i] = x;
        gMarkerY[i] = y;
        gMarkerZ[i] = z;
        gMarkerReady[i] = true;
    }
    else if (GET_CLOSEST_CAR_NODE(StationX(i), StationY(i), pz, &x, &y, &z))
    {
        gMarkerX[i] = x;
        gMarkerY[i] = y;
        gMarkerZ[i] = z;
        gMarkerReady[i] = true;
    }
}

void UpdateStations(void)
{
    int i;
    float d;

    gStationHere = -1;
    for (i = 0; i < STATION_COUNT; i++)
    {
        if (FlatDistToPlayer(StationX(i), StationY(i)) > 120.0f)
            continue;
        if (!gMarkerReady[i])
            PlaceMarker(i);
        if (!gMarkerReady[i])
            continue;
        DRAW_CHECKPOINT(gMarkerX[i], gMarkerY[i], gMarkerZ[i], 1.0f, 90, 160, 255);
        d = FlatDistToPlayer(gMarkerX[i], gMarkerY[i]);
        if (d < 1.5f && IS_CHAR_ON_FOOT(gPed))
            gStationHere = i;
    }
}

/* Debug readout: shows your exact X / Y / Z */
void DrawMyPosition(void)
{
    float px, py, pz;
    GET_CHAR_COORDINATES(gPed, &px, &py, &pz);
    DRAW_RECT(0.5f, 0.06f, 0.42f, 0.05f, 0, 0, 0, 170);
    DrawText("X", 0.31f, 0.045f, 0.40f, false, 90, 160, 255);
    SET_TEXT_SCALE(0.28f, 0.40f);
    DISPLAY_TEXT_WITH_FLOAT(0.325f, 0.045f, "NUMBER", px, 1);
    DrawText("Y", 0.44f, 0.045f, 0.40f, false, 90, 160, 255);
    SET_TEXT_SCALE(0.28f, 0.40f);
    DISPLAY_TEXT_WITH_FLOAT(0.455f, 0.045f, "NUMBER", py, 1);
    DrawText("Z", 0.57f, 0.045f, 0.40f, false, 90, 160, 255);
    SET_TEXT_SCALE(0.28f, 0.40f);
    DISPLAY_TEXT_WITH_FLOAT(0.585f, 0.045f, "NUMBER", pz, 1);
}

/* ===================================================================== */
/*  MENUS (Police Radio + Locker Room)                                   */
/* ===================================================================== */

const char* MenuLabel(int item)
{
    if (item == MI_GO_OFF_DUTY)  return "Go Off Duty";
    if (item == MI_REQUEST_CALL) return "Request Callout";
    if (item == MI_RESPOND_CALL) return "Respond to Callout";
    if (item == MI_END_CALL)     return "End Current Callout";
    if (item == MI_CALL_BACKUP)  return "Call for Backup";
    if (item == MI_SEND_BACKUP)  return "Send Backup Away";
    if (item == MI_PATROL_CAR)   return "Get a Patrol Car";
    if (item == MI_GPS_STATION)  return "GPS to Nearest Station";
    if (item == MI_SHOW_POS)     return gShowPos ? "Hide My Position" : "Show My Position";
    if (item == MI_ROADBLOCK)    return "Request Roadblock";
    if (item == MI_AIR_UNIT)     return "Request Air Unit";
    if (item == MI_UNI_LCPD)     return "LCPD Officer";
    if (item == MI_UNI_VETERAN)  return "LCPD Veteran Officer";
    if (item == MI_UNI_TRAFFIC)  return "LCPD Traffic Officer";
    if (item == MI_UNI_TROOPER)  return "State Trooper";
    if (item == MI_UNI_NOOSE)    return "NOOSE";
    if (item == MI_UNI_FIB)      return "FIB Agent";
    if (item == MI_UNI_OWN)      return "Keep My Own Clothes";
    return "Close";
}

bool IsUniformItem(int item)
{
    return item >= MI_UNI_LCPD && item <= MI_UNI_OWN;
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
        AddMenuItem(MI_UNI_LCPD);
        AddMenuItem(MI_UNI_VETERAN);
        AddMenuItem(MI_UNI_TRAFFIC);
        AddMenuItem(MI_UNI_TROOPER);
        AddMenuItem(MI_UNI_NOOSE);
        AddMenuItem(MI_UNI_FIB);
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

        if (gCallState == CS_ACTIVE && gAlerted && !gSurrendered)
        {
            if (!gRoadblock && PedOk(gSuspect) && IS_CHAR_IN_ANY_CAR(gSuspect))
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
    SET_PLAYER_CONTROL(gPlayer, false);   /* so the D-pad doesn't open the phone */
}

void CloseMenu(void)
{
    gMenuOpen = false;
    SET_PLAYER_CONTROL(gPlayer, true);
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
        if (gOnDuty)
        {
            PutOnUniform(item);
            Notify("Uniform changed.");
        }
        else
            GoOnDuty(item);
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
        if (IS_CHAR_IN_ANY_CAR(gPed))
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
    float y;

    DRAW_RECT(x, top - rowH, w, rowH, 20, 50, 120, 230);
    if (gMenuMode == MENU_LOCKER)
        DrawText("LOCKER ROOM", x, top - rowH - 0.016f, 0.45f, true, 255, 255, 255);
    else
        DrawText("POLICE RADIO", x, top - rowH - 0.016f, 0.45f, true, 255, 255, 255);

    for (i = 0; i < gMenuCount; i++)
    {
        y = top + rowH * i;
        if (i == gMenuSel)
        {
            DRAW_RECT(x, y, w, rowH, 90, 160, 255, 220);
            DrawText(MenuLabel(gMenuItems[i]), x, y - 0.014f, 0.38f, true, 0, 0, 0);
        }
        else
        {
            DRAW_RECT(x, y, w, rowH, 0, 0, 0, 170);
            DrawText(MenuLabel(gMenuItems[i]), x, y - 0.014f, 0.38f, true, 255, 255, 255);
        }
    }
    DrawText("Up/Down: Move   X: Select   O: Close", x, top + rowH * gMenuCount - 0.008f, 0.30f, true, 220, 220, 220);
}

void UpdateMenu(void)
{
    BuildMenu();

    if (IS_BUTTON_JUST_PRESSED(PAD, KEY_MENU_DOWN))
    {
        gMenuSel++;
        if (gMenuSel >= gMenuCount) gMenuSel = 0;
    }
    else if (IS_BUTTON_JUST_PRESSED(PAD, KEY_MENU_UP))
    {
        gMenuSel--;
        if (gMenuSel < 0) gMenuSel = gMenuCount - 1;
    }
    else if (IS_BUTTON_JUST_PRESSED(PAD, KEY_MENU_OK))
    {
        RunMenuItem(gMenuItems[gMenuSel]);
        return;
    }
    else if (IS_BUTTON_JUST_PRESSED(PAD, KEY_MENU_BACK))
    {
        CloseMenu();
        return;
    }
    DrawMenu();
}

/* Hold KEY_RADIO to open/close the Police Radio (a quick tap does nothing) */
void CheckRadioButton(void)
{
    if (IS_BUTTON_PRESSED(PAD, KEY_RADIO))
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
    Vehicle car;

    gOnDuty = false;
    gMenuOpen = false;
    gCallState = CS_NONE;
    gBackupState = BS_NONE;
    gCustody = CU_NONE;
    gStationHere = -1;
    gShownPrompt = 0;

    CreateStationBlips();

    WAIT(3000);
    Notify("~b~Liberty City Patrol~s~ loaded. Go to a ~b~police station~s~ (badge on the map) to start your shift.");

    while (true)
    {
        WAIT(0);

        gPlayer = CONVERT_INT_TO_PLAYERINDEX(GET_PLAYER_ID());
        if (!IS_PLAYER_PLAYING(gPlayer))
        {
            if (gMenuOpen) CloseMenu();
            if (gCallState != CS_NONE)
                EndCallout(0);
            continue;
        }
        GET_PLAYER_CHAR(gPlayer, &gPed);

        if (IS_PAUSE_MENU_ACTIVE())
            continue;

        /* remember the last car the player sat in (for putting suspects in it) */
        if (IS_CHAR_IN_ANY_CAR(gPed))
        {
            GET_CAR_CHAR_IS_USING(gPed, &car);
            gLastCar = car;
        }

        gPrompt = 0;
        gActionPressed = !gMenuOpen && IS_BUTTON_JUST_PRESSED(PAD, KEY_ACTION);

        UpdateStations();
        if (gStationHere >= 0 && !gMenuOpen)
        {
            if (gOnDuty) gPrompt = "Press " ACTION_BTN " to open the locker room (change uniform or go off duty).";
            else         gPrompt = "Press " ACTION_BTN " to open the locker room and go on duty.";
            if (gActionPressed)
            {
                gActionPressed = false;
                OpenMenu(MENU_LOCKER);
            }
        }

        CheckRadioButton();
        if (gMenuOpen)
            UpdateMenu();

        if (gOnDuty)
        {
            DrawDutyHud();
            UpdateCallouts();
            UpdateBackup();
            UpdateRoadblock();
            UpdateAirUnit();
        }

        if (gShowPos)
            DrawMyPosition();

        if (gMenuOpen)
            gPrompt = 0;
        UpdatePrompt();
    }
}
