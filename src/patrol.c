/*
 * Liberty City Patrol - an LCPDFR-style police mod for GTA IV: Episodes from
 * Liberty City (The Lost and Damned / The Ballad of Gay Tony) on PS3.
 *
 * Compile with SC-CL:
 *   SC-CL.exe -platform=PSX -target=GTAIV_TBOGT -name=patrol patrol.c -- -I "path/to/SC-CL/bin/include"
 *   (use -target=GTAIV_TLAD for The Lost and Damned)
 *
 * Controls: HOLD D-pad Left = Police Radio menu, TAP D-pad Right = on-screen action.
 *
 * NOTE for SC-CL + GTA IV: the compiler's GTA IV mode has known problems with
 * `switch` statements and function pointers, so this file only uses if/else.
 */

/* Workaround: current SC-CL never defines TARGET_RDR2, so for GTA IV builds
   "TARGET == TARGET_RDR2" is (0 == 0) and it tries to include missing RDR2
   headers. Giving it a dummy value fixes that. */
#ifndef TARGET_RDR2
#define TARGET_RDR2 99
#endif

#include "types.h"
#include "constants.h"
#include "intrinsics.h"
#include "natives.h"

/* ===================================================================== */
/*  SETTINGS - change these if a button combo clashes with something     */
/* ===================================================================== */

#define PAD             0            /* controller 1 */
#define KEY_RADIO       DPAD_LEFT    /* HOLD to open the Police Radio menu          */
#define KEY_ACTION      DPAD_RIGHT   /* TAP for the action shown on screen          */
#define KEY_MENU_UP     DPAD_UP      /* menu: move up                               */
#define KEY_MENU_DOWN   DPAD_DOWN    /* menu: move down                             */
#define KEY_MENU_OK     16           /* menu: select  (Cross / X on PS3)            */
#define KEY_MENU_BACK   17           /* menu: close   (Circle on PS3)               */
#define RADIO_HOLD_MS   500          /* how long to hold KEY_RADIO                  */

#define USE_COP_UNIFORM 1            /* 1 = turn into a cop on duty, 0 = keep your character */

#define CALLOUT_MIN_WAIT   45000     /* ms between callouts (minimum) */
#define CALLOUT_MAX_WAIT   100000    /* ms between callouts (maximum) */
#define OFFER_TIMEOUT      15000     /* ms you have to accept a callout */

/* Ped type used for script-created peds. 26 is the "mission ped" type
   that Rockstar's own scripts use with CREATE_CHAR. */
#define PEDTYPE_MISSION 26

/* Callout types */
#define CALL_FOOT     1   /* suspect fleeing on foot   */
#define CALL_ARMED    2   /* armed suspect             */
#define CALL_PURSUIT  3   /* stolen car / pursuit      */

/* Callout states */
#define CS_NONE     0
#define CS_OFFERED  1
#define CS_ACTIVE   2

/* Backup states */
#define BS_NONE     0
#define BS_DRIVING  1
#define BS_ONSCENE  2

/* ===================================================================== */
/*  GLOBAL STATE                                                         */
/* ===================================================================== */

Player gPlayer;
Ped    gPed;

bool    gOnDuty;
uint    gOldModel;
Vehicle gCruiser;

/* callout */
int     gCallState;
int     gCallType;
uint    gNextCallTime;
uint    gOfferTime;
Ped     gSuspect;
Vehicle gSuspectCar;
Blip    gSuspectBlip;
bool    gAlerted;        /* suspect has noticed you                     */
bool    gHostile;        /* suspect is shooting at you                  */
bool    gSurrendered;    /* hands up, being cuffed                      */
bool    gBailed;         /* pursuit suspect has left the car            */
uint    gSurrenderTime;
uint    gLastArrestTry;
uint    gStoppedSince;

/* backup */
int     gBackupState;
Vehicle gBackupCar;
Ped     gCop1;
Ped     gCop2;
Blip    gBackupBlip;
uint    gBackupTaskTime;
uint    gBackupIdleSince;
bool    gBackupFighting;

/* controls / on-screen */
const char* gPrompt;     /* action shown at the bottom of the screen (D-pad Right) */
bool    gActionPressed;  /* D-pad Right was tapped this frame */
uint    gRadioHoldStart;
bool    gRadioHoldUsed;

/* Police Radio menu */
#define MENU_MAX 8
#define MI_GO_ON_DUTY     1
#define MI_GO_OFF_DUTY    2
#define MI_REQUEST_CALL   3
#define MI_RESPOND_CALL   4
#define MI_END_CALL       5
#define MI_CALL_BACKUP    6
#define MI_SEND_BACKUP    7
#define MI_PATROL_CAR     8
#define MI_CLOSE          9
bool    gMenuOpen;
int     gMenuItems[MENU_MAX];
int     gMenuCount;
int     gMenuSel;

/* ===================================================================== */
/*  SMALL HELPERS                                                        */
/* ===================================================================== */

void Notify(const char* text)
{
    CLEAR_PRINTS();
    PRINT_STRING_WITH_LITERAL_STRING_NOW("STRING", text, 6000, 1);
}

uint Now(void)
{
    uint t;
    GET_GAME_TIMER(&t);
    return t;
}

int RandInt(int min, int max)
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

/* Ask the game to load a model, wait up to ~5 seconds for it */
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

void DrawDutyHud(void)
{
    SET_TEXT_SCALE(0.3f, 0.45f);
    SET_TEXT_COLOUR(90, 160, 255, 255);
    SET_TEXT_DROPSHADOW(true, 0, 0, 0, 255);
    DISPLAY_TEXT_WITH_LITERAL_STRING(0.80f, 0.06f, "STRING", "LCPD - ON DUTY");
}

/* The action prompt at the bottom of the screen */
void DrawPrompt(void)
{
    if (gPrompt == 0)
        return;
    DRAW_RECT(0.5f, 0.885f, 0.30f, 0.045f, 0, 0, 0, 160);
    SET_TEXT_SCALE(0.32f, 0.48f);
    SET_TEXT_CENTRE(true);
    SET_TEXT_COLOUR(255, 255, 255, 255);
    SET_TEXT_DROPSHADOW(true, 0, 0, 0, 255);
    DISPLAY_TEXT_WITH_LITERAL_STRING(0.5f, 0.87f, "STRING", gPrompt);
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
    SET_CHAR_RELATIONSHIP_GROUP(cop, RELATIONSHIP_GROUP_COP);
    SET_CHAR_RELATIONSHIP(cop, RELATIONSHIP_COMPANION, RELATIONSHIP_GROUP_PLAYER);
    GIVE_WEAPON_TO_CHAR(cop, WEAPON_PISTOL, 500, false);
    SET_CHAR_ACCURACY(cop, 70);
    SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(cop, true);
}

void CallBackup(void)
{
    float x, y, z, h, px, py, pz;
    uint carModel, copModel;

    if (gBackupState != BS_NONE)
    {
        Notify("Dispatch: A unit is already assigned to you.");
        return;
    }
    if (!FindRoadSpot(100.0f, 220.0f, &x, &y, &z, &h))
    {
        Notify("Dispatch: No units available right now. Try again.");
        return;
    }

    carModel = GET_HASH_KEY("POLICE");
    copModel = GET_HASH_KEY("M_Y_COP");
    if (!LoadModel(carModel) || !LoadModel(copModel))
    {
        Notify("Dispatch: Backup could not be loaded.");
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

    ADD_BLIP_FOR_CAR(gBackupCar, &gBackupBlip);
    CHANGE_BLIP_COLOUR(gBackupBlip, BLIP_COLOR_CYAN);
    SET_BLIP_AS_FRIENDLY(gBackupBlip, true);
    CHANGE_BLIP_NAME_FROM_ASCII(gBackupBlip, "Backup");

    GET_CHAR_COORDINATES(gPed, &px, &py, &pz);
    /* x, y, z, speed, ?, ?, driving mode, stop distance, ? */
    TASK_CAR_DRIVE_TO_COORD(gCop1, gBackupCar, px, py, pz, 25.0f, 1, 0, 2, 15.0f, -1);

    gBackupState = BS_DRIVING;
    gBackupTaskTime = Now();
    gBackupFighting = false;
    Notify("Dispatch: Backup unit is on the way, code 3.");
}

void UpdateBackup(void)
{
    float px, py, pz, sx, sy, sz;
    bool cop1ok, cop2ok;

    if (gBackupState == BS_NONE)
        return;

    cop1ok = PedOk(gCop1);
    cop2ok = PedOk(gCop2);
    if (!cop1ok && !cop2ok)
    {
        Notify("Dispatch: Officers down! Backup unit lost.");
        DismissBackup();
        return;
    }
    if (DistToPed(cop1ok ? gCop1 : gCop2) > 350.0f)
    {
        DismissBackup();
        return;
    }

    if (gBackupState == BS_DRIVING)
    {
        if (!cop1ok || !DOES_VEHICLE_EXIST(gBackupCar) || IS_CAR_DEAD(gBackupCar) || DistToPed(gCop1) < 30.0f)
        {
            if (cop1ok) TASK_LEAVE_CAR(gCop1, gBackupCar);
            if (cop2ok) TASK_LEAVE_CAR(gCop2, gBackupCar);
            if (DOES_VEHICLE_EXIST(gBackupCar)) SWITCH_CAR_SIREN(gBackupCar, false);
            gBackupState = BS_ONSCENE;
            gBackupTaskTime = Now();
            gBackupIdleSince = Now();
            Notify("Backup has arrived on scene.");
            return;
        }
        /* refresh destination every 5 s because the player moves */
        if (Now() - gBackupTaskTime > 5000)
        {
            GET_CHAR_COORDINATES(gPed, &px, &py, &pz);
            TASK_CAR_DRIVE_TO_COORD(gCop1, gBackupCar, px, py, pz, 25.0f, 1, 0, 2, 15.0f, -1);
            gBackupTaskTime = Now();
        }
        return;
    }

    /* BS_ONSCENE: help with the suspect, or follow the player */
    if (Now() - gBackupTaskTime < 3000)
        return;
    gBackupTaskTime = Now();

    if (gCallState == CS_ACTIVE && PedOk(gSuspect) && !gSurrendered)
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

    /* nothing to do for 40 s -> unit goes back on patrol */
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
/*  CALLOUTS                                                             */
/* ===================================================================== */

void ScheduleNextCallout(void)
{
    gNextCallTime = Now() + RandInt(CALLOUT_MIN_WAIT, CALLOUT_MAX_WAIT);
}

void EndCallout(const char* message)
{
    if (message)
        Notify(message);
    RemoveBlipSafe(&gSuspectBlip);
    ReleasePed(&gSuspect);
    ReleaseCar(&gSuspectCar);
    gCallState = CS_NONE;
    ScheduleNextCallout();
}

void OfferCallout(void)
{
    gCallType = RandInt(CALL_FOOT, CALL_PURSUIT + 1);   /* max is exclusive */
    if (gCallType == CALL_FOOT)
        Notify("DISPATCH: Robbery suspect fleeing on foot nearby.");
    else if (gCallType == CALL_ARMED)
        Notify("DISPATCH: Armed suspect reported nearby.");
    else
        Notify("DISPATCH: Stolen vehicle spotted nearby.");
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

uint PickCarModel(void)
{
    int r = RandInt(0, 3);
    if (r == 0) return GET_HASH_KEY("SULTAN");
    if (r == 1) return GET_HASH_KEY("PRIMO");
    return GET_HASH_KEY("ESPERANTO");
}

void StartCallout(void)
{
    float x, y, z, h;
    uint pedModel, carModel;

    if (!FindRoadSpot(150.0f, 300.0f, &x, &y, &z, &h))
    {
        EndCallout("Dispatch: Lost contact with the caller. Stand by.");
        return;
    }

    pedModel = PickSuspectModel();
    if (!LoadModel(pedModel))
    {
        EndCallout("Dispatch: Callout cancelled.");
        return;
    }

    if (gCallType == CALL_PURSUIT)
    {
        carModel = PickCarModel();
        if (!LoadModel(carModel))
        {
            MARK_MODEL_AS_NO_LONGER_NEEDED(pedModel);
            EndCallout("Dispatch: Callout cancelled.");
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
    }
    MARK_MODEL_AS_NO_LONGER_NEEDED(pedModel);

    SET_CHAR_RELATIONSHIP_GROUP(gSuspect, RELATIONSHIP_GROUP_CRIMINAL);
    SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(gSuspect, true);
    SET_CHAR_KEEP_TASK(gSuspect, true);

    ADD_BLIP_FOR_CHAR(gSuspect, &gSuspectBlip);
    CHANGE_BLIP_COLOUR(gSuspectBlip, BLIP_COLOR_RED);
    CHANGE_BLIP_NAME_FROM_ASCII(gSuspectBlip, "Suspect");
    SET_ROUTE(gSuspectBlip, true);

    gAlerted = false;
    gHostile = false;
    gSurrendered = false;
    gBailed = false;
    gStoppedSince = 0;
    gLastArrestTry = 0;
    gCallState = CS_ACTIVE;
    Notify("Responding. Suspect is marked in red on your map.");
}

void SuspectFlee(void)
{
    CLEAR_CHAR_TASKS(gSuspect);
    TASK_SMART_FLEE_CHAR(gSuspect, gPed, 300.0f, 600000);
}

void SuspectFight(void)
{
    gHostile = true;
    SET_CHAR_AS_ENEMY(gSuspect, true);
    SET_CHAR_WANTED_BY_POLICE(gSuspect, true);
    TASK_COMBAT(gSuspect, gPed);
}

/* First time the suspect notices you */
void AlertSuspect(void)
{
    gAlerted = true;
    SET_ROUTE(gSuspectBlip, false);

    if (gCallType == CALL_FOOT)
    {
        SuspectFlee();
        Notify("The suspect is running! Catch up to arrest them.");
    }
    else if (gCallType == CALL_ARMED)
    {
        if (RandInt(0, 100) < 60)
        {
            SuspectFight();
            Notify("Shots fired! The suspect is armed and hostile!");
        }
        else
        {
            SuspectFlee();
            Notify("The armed suspect is fleeing! Use caution.");
        }
    }
    else
    {
        CLEAR_CHAR_TASKS(gSuspect);
        TASK_CAR_DRIVE_WANDER(gSuspect, gSuspectCar, 40.0f, DRIVING_STYLE_IGNORE_LIGHTS_AND_LANES);
        SET_CHAR_WANTED_BY_POLICE(gSuspect, true);
        Notify("PURSUIT IN PROGRESS! Stop the vehicle.");
    }
}

void TryArrest(void)
{
    int chance;
    uint health;

    gLastArrestTry = Now();

    if (gCallType == CALL_FOOT) chance = 60;
    else if (gCallType == CALL_ARMED) chance = 35;
    else chance = 50;

    /* an injured suspect almost always gives up */
    GET_CHAR_HEALTH(gSuspect, &health);
    if (health < 150) chance = 90;

    if (RandInt(0, 100) < chance)
    {
        CLEAR_CHAR_TASKS_IMMEDIATELY(gSuspect);
        REMOVE_ALL_CHAR_WEAPONS(gSuspect);
        SET_CHAR_AS_ENEMY(gSuspect, false);
        TASK_HANDS_UP(gSuspect, 10000);
        gSurrendered = true;
        gSurrenderTime = Now();
        Notify("\"OK, OK! Don't shoot!\" - Cuffing the suspect...");
    }
    else
    {
        Notify("The suspect refuses to comply!");
        if (gCallType == CALL_ARMED && RandInt(0, 100) < 50)
            SuspectFight();
        else
            SuspectFlee();
    }
}

void UpdateCallouts(void)
{
    float dist, speed;
    float alertRange;

    if (gCallState == CS_NONE)
    {
        if (Now() > gNextCallTime)
            OfferCallout();
        return;
    }

    if (gCallState == CS_OFFERED)
    {
        gPrompt = "D-pad Right: Respond to callout";
        if (gActionPressed)
            StartCallout();
        else if (Now() - gOfferTime > OFFER_TIMEOUT)
        {
            gCallState = CS_NONE;
            ScheduleNextCallout();
            Notify("Dispatch: Another unit has taken that call.");
        }
        return;
    }

    /* ---- CS_ACTIVE ---- */
    if (!DOES_CHAR_EXIST(gSuspect))
    {
        EndCallout("Dispatch: Callout closed.");
        return;
    }
    if (IS_CHAR_DEAD(gSuspect) || IS_CHAR_FATALLY_INJURED(gSuspect))
    {
        EndCallout("Suspect is down. Callout complete. Code 4.");
        return;
    }

    dist = DistToPed(gSuspect);

    /* finishing the arrest */
    if (gSurrendered)
    {
        if (Now() - gSurrenderTime > 4000)
        {
            DELETE_CHAR(&gSuspect);
            EndCallout("Suspect in custody and transported. Good work, officer! Code 4.");
        }
        return;
    }

    if (gAlerted && dist > 450.0f)
    {
        EndCallout("You lost the suspect. Dispatch has closed the call.");
        return;
    }

    if (!gAlerted)
    {
        alertRange = (gCallType == CALL_PURSUIT) ? 70.0f : 40.0f;
        if (dist < alertRange)
            AlertSuspect();
        return;
    }

    /* pursuit: when the car stops, the driver bails out and runs */
    if (gCallType == CALL_PURSUIT && !gBailed)
    {
        if (IS_CHAR_IN_ANY_CAR(gSuspect) && DOES_VEHICLE_EXIST(gSuspectCar) && !IS_CAR_DEAD(gSuspectCar))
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
        else
        {
            gBailed = true;
            SuspectFlee();
            Notify("The suspect bailed out and is running on foot!");
        }
        return;
    }

    /* arrest when close and on foot */
    if (dist < 5.0f && !IS_CHAR_IN_ANY_CAR(gSuspect))
    {
        gPrompt = "D-pad Right: Arrest suspect";
        if (gActionPressed && Now() - gLastArrestTry > 1500)
            TryArrest();
    }
}

/* ===================================================================== */
/*  DUTY                                                                 */
/* ===================================================================== */

void SpawnCruiser(void)
{
    float px, py, pz, x, y, z, h;
    uint model = GET_HASH_KEY("POLICE");

    GET_CHAR_COORDINATES(gPed, &px, &py, &pz);
    if (!GET_CLOSEST_CAR_NODE_WITH_HEADING(px, py, pz, &x, &y, &z, &h))
        return;
    if (!LoadModel(model))
        return;
    CREATE_CAR(model, x, y, z, &gCruiser, true);
    SET_CAR_HEADING(gCruiser, h);
    SET_CAR_ON_GROUND_PROPERLY(gCruiser);
    MARK_MODEL_AS_NO_LONGER_NEEDED(model);
}

void GoOnDuty(void)
{
    if (!IS_CHAR_ON_FOOT(gPed))
    {
        Notify("Get out of your vehicle to go on duty.");
        return;
    }

#if USE_COP_UNIFORM
    {
        uint copModel = GET_HASH_KEY("M_Y_COP");
        if (LoadModel(copModel))
        {
            GET_CHAR_MODEL(gPed, &gOldModel);
            CHANGE_PLAYER_MODEL(gPlayer, copModel);
            GET_PLAYER_CHAR(gPlayer, &gPed);        /* the player ped changes after a model swap */
            SET_CHAR_DEFAULT_COMPONENT_VARIATION(gPed);
            MARK_MODEL_AS_NO_LONGER_NEEDED(copModel);
        }
    }
#endif

    GIVE_WEAPON_TO_CHAR(gPed, WEAPON_PISTOL, 250, false);
    GIVE_WEAPON_TO_CHAR(gPed, WEAPON_SHOTGUN, 60, false);
    SET_CURRENT_CHAR_WEAPON(gPed, WEAPON_PISTOL, true);
    ADD_ARMOUR_TO_CHAR(gPed, 100);

    CLEAR_WANTED_LEVEL(gPlayer);
    SET_MAX_WANTED_LEVEL(0);
    SET_POLICE_IGNORE_PLAYER(gPlayer, true);

    SpawnCruiser();

    gOnDuty = true;
    gCallState = CS_NONE;
    gNextCallTime = Now() + 20000;   /* first callout ~20 s after going on duty */
    Notify("You are now ON DUTY. Hold D-pad Left for the Police Radio.");
}

void GoOffDuty(void)
{
    if (gCallState != CS_NONE)
        EndCallout(0);
    DismissBackup();
    ReleaseCar(&gCruiser);

#if USE_COP_UNIFORM
    if (gOldModel != 0 && IS_CHAR_ON_FOOT(gPed) && LoadModel(gOldModel))
    {
        CHANGE_PLAYER_MODEL(gPlayer, gOldModel);
        GET_PLAYER_CHAR(gPlayer, &gPed);
        SET_CHAR_DEFAULT_COMPONENT_VARIATION(gPed);
        MARK_MODEL_AS_NO_LONGER_NEEDED(gOldModel);
    }
#endif

    SET_MAX_WANTED_LEVEL(6);
    SET_POLICE_IGNORE_PLAYER(gPlayer, false);
    gOnDuty = false;
    Notify("You are now OFF DUTY.");
}

/* ===================================================================== */
/*  POLICE RADIO MENU                                                    */
/* ===================================================================== */

const char* MenuLabel(int item)
{
    if (item == MI_GO_ON_DUTY)   return "Go On Duty";
    if (item == MI_GO_OFF_DUTY)  return "Go Off Duty";
    if (item == MI_REQUEST_CALL) return "Request Callout";
    if (item == MI_RESPOND_CALL) return "Respond to Callout";
    if (item == MI_END_CALL)     return "End Current Callout";
    if (item == MI_CALL_BACKUP)  return "Call for Backup";
    if (item == MI_SEND_BACKUP)  return "Send Backup Away";
    if (item == MI_PATROL_CAR)   return "Get a Patrol Car";
    return "Close";
}

void AddMenuItem(int item)
{
    if (gMenuCount < MENU_MAX)
    {
        gMenuItems[gMenuCount] = item;
        gMenuCount++;
    }
}

/* The menu only shows what makes sense right now */
void BuildMenu(void)
{
    gMenuCount = 0;
    if (!gOnDuty)
    {
        AddMenuItem(MI_GO_ON_DUTY);
    }
    else
    {
        if (gCallState == CS_OFFERED)     AddMenuItem(MI_RESPOND_CALL);
        else if (gCallState == CS_ACTIVE) AddMenuItem(MI_END_CALL);
        else                              AddMenuItem(MI_REQUEST_CALL);

        if (gBackupState == BS_NONE) AddMenuItem(MI_CALL_BACKUP);
        else                         AddMenuItem(MI_SEND_BACKUP);

        AddMenuItem(MI_PATROL_CAR);
        AddMenuItem(MI_GO_OFF_DUTY);
    }
    AddMenuItem(MI_CLOSE);
    if (gMenuSel >= gMenuCount)
        gMenuSel = 0;
}

void OpenMenu(void)
{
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
    gCallType = RandInt(CALL_FOOT, CALL_PURSUIT + 1);
    StartCallout();
}

void RunMenuItem(int item)
{
    CloseMenu();
    if (item == MI_GO_ON_DUTY)        GoOnDuty();
    else if (item == MI_GO_OFF_DUTY)  GoOffDuty();
    else if (item == MI_REQUEST_CALL) RequestCallout();
    else if (item == MI_RESPOND_CALL) StartCallout();
    else if (item == MI_END_CALL)     EndCallout("Dispatch: Callout cancelled. Back on patrol.");
    else if (item == MI_CALL_BACKUP)  CallBackup();
    else if (item == MI_SEND_BACKUP)
    {
        DismissBackup();
        Notify("Backup unit released. Thanks for the help.");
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
    float top = 0.22f;
    float rowH = 0.045f;
    float x = 0.16f;

    /* title bar */
    DRAW_RECT(x, top - rowH, 0.24f, rowH, 20, 50, 120, 230);
    SET_TEXT_SCALE(0.34f, 0.50f);
    SET_TEXT_CENTRE(true);
    SET_TEXT_COLOUR(255, 255, 255, 255);
    DISPLAY_TEXT_WITH_LITERAL_STRING(x, top - rowH - 0.015f, "STRING", "POLICE RADIO");

    for (i = 0; i < gMenuCount; i++)
    {
        float y = top + rowH * i;
        if (i == gMenuSel)
            DRAW_RECT(x, y, 0.24f, rowH, 90, 160, 255, 220);
        else
            DRAW_RECT(x, y, 0.24f, rowH, 0, 0, 0, 170);

        SET_TEXT_SCALE(0.30f, 0.45f);
        SET_TEXT_CENTRE(true);
        if (i == gMenuSel) SET_TEXT_COLOUR(0, 0, 0, 255);
        else               SET_TEXT_COLOUR(255, 255, 255, 255);
        DISPLAY_TEXT_WITH_LITERAL_STRING(x, y - 0.013f, "STRING", MenuLabel(gMenuItems[i]));
    }

    /* button help under the menu */
    SET_TEXT_SCALE(0.25f, 0.38f);
    SET_TEXT_CENTRE(true);
    SET_TEXT_COLOUR(220, 220, 220, 255);
    SET_TEXT_DROPSHADOW(true, 0, 0, 0, 255);
    DISPLAY_TEXT_WITH_LITERAL_STRING(x, top + rowH * gMenuCount, "STRING", "Up/Down: Move   X: Select   O: Close");
}

void UpdateMenu(void)
{
    BuildMenu();   /* keep it up to date (e.g. a callout comes in) */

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

/* Hold KEY_RADIO to open the menu (a quick tap does nothing) */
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
            else OpenMenu();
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

    WAIT(3000);
    Notify("Liberty City Patrol loaded. Hold D-pad Left to open the Police Radio.");

    while (true)
    {
        WAIT(0);

        gPlayer = CONVERT_INT_TO_PLAYERINDEX(GET_PLAYER_ID());
        if (!IS_PLAYER_PLAYING(gPlayer))
        {
            /* player died or got busted: drop the current call */
            if (gMenuOpen) CloseMenu();
            if (gCallState != CS_NONE)
                EndCallout(0);
            continue;
        }
        GET_PLAYER_CHAR(gPlayer, &gPed);

        if (IS_PAUSE_MENU_ACTIVE())
            continue;

        gPrompt = 0;
        gActionPressed = !gMenuOpen && IS_BUTTON_JUST_PRESSED(PAD, KEY_ACTION);

        CheckRadioButton();
        if (gMenuOpen)
            UpdateMenu();

        if (!gOnDuty)
            continue;

        DrawDutyHud();
        UpdateCallouts();
        UpdateBackup();

        if (!gMenuOpen)
            DrawPrompt();
    }
}
