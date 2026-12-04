/*
 * Liberty City Patrol - GTA V (PS3) edition
 * An LCPDFR / LSPDFR-style police mod for GTA V on a CFW PS3 (game version 1.27).
 *
 * Compile with SC-CL (makes patrol.csc):
 *   SC-CL.exe -platform=PSX -target=GTAV -name=patrol patrol.c -- -I "path/to/SC-CL/bin/include"
 *
 * Controls:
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

#define USE_COP_UNIFORM 1            /* 1 = become an LSPD officer on duty, 0 = keep your character */

#define CALLOUT_MIN_WAIT   45000
#define CALLOUT_MAX_WAIT   100000
#define OFFER_TIMEOUT      15000

/* GTA V ped types */
#define PEDTYPE_CIVMALE 4
#define PEDTYPE_COP     6

/* Blip colours */
#define BLIPCOL_RED   1
#define BLIPCOL_BLUE  3

/* Driving styles */
#define DRIVE_NORMAL  786603
#define DRIVE_RUSHED  1074528293

#define CALL_FOOT     1
#define CALL_ARMED    2
#define CALL_PURSUIT  3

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

void DrawDutyHud(void)
{
    DrawText("LSPD - ON DUTY", 0.92f, 0.05f, 0.40f, true, RGBA(90, 160, 255, 255));
}

/* The action prompt uses GTA V's own help box (top left).
   ~INPUT_CONTEXT~ shows the right button icon (D-pad Right on PS3). */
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
/*  CALLOUTS                                                             */
/* ===================================================================== */

void ScheduleNextCallout(void)
{
    gNextCallTime = Now() + GET_RANDOM_INT_IN_RANGE(CALLOUT_MIN_WAIT, CALLOUT_MAX_WAIT);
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
    gCallType = GET_RANDOM_INT_IN_RANGE(CALL_FOOT, CALL_PURSUIT + 1);  /* max is exclusive */
    if (gCallType == CALL_FOOT)
        Notify("~b~Dispatch:~s~ Robbery suspect fleeing on foot nearby.");
    else if (gCallType == CALL_ARMED)
        Notify("~b~Dispatch:~s~ ~r~Armed suspect~s~ reported nearby.");
    else
        Notify("~b~Dispatch:~s~ Stolen vehicle spotted nearby.");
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

Hash PickCarModel(void)
{
    int r = GET_RANDOM_INT_IN_RANGE(0, 4);
    if (r == 0) return GET_HASH_KEY("SULTAN");
    if (r == 1) return GET_HASH_KEY("BUFFALO");
    if (r == 2) return GET_HASH_KEY("FUGITIVE");
    return GET_HASH_KEY("EMPEROR");
}

void StartCallout(void)
{
    vector3 pos;
    float h;
    Hash pedModel, carModel;

    if (!FindRoadSpot(150.0f, 300.0f, &pos, &h))
    {
        EndCallout("~b~Dispatch:~s~ Lost contact with the caller. Stand by.");
        return;
    }

    pedModel = PickSuspectModel();
    if (!LoadModel(pedModel))
    {
        EndCallout("~b~Dispatch:~s~ Callout cancelled.");
        return;
    }

    if (gCallType == CALL_PURSUIT)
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
        SET_VEHICLE_IS_STOLEN(gSuspectCar, true);
        gSuspect = CREATE_PED_INSIDE_VEHICLE(gSuspectCar, PEDTYPE_CIVMALE, pedModel, -1, false, true);
        SET_MODEL_AS_NO_LONGER_NEEDED(carModel);
        TASK_VEHICLE_DRIVE_WANDER(gSuspect, gSuspectCar, 15.0f, DRIVE_NORMAL);
    }
    else
    {
        gSuspect = CREATE_PED(PEDTYPE_CIVMALE, pedModel, pos, h, false, true);
        TASK_WANDER_STANDARD(gSuspect, 10.0f, 10);
        if (gCallType == CALL_ARMED)
            GIVE_WEAPON_TO_PED(gSuspect, WEAPON_PISTOL, 300, false, true);
    }
    SET_MODEL_AS_NO_LONGER_NEEDED(pedModel);

    SET_ENTITY_AS_MISSION_ENTITY(gSuspect, true, true);
    SET_PED_RELATIONSHIP_GROUP_HASH(gSuspect, gSuspectGroup);
    SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(gSuspect, true);
    SET_PED_KEEP_TASK(gSuspect, true);
    SET_PED_DROPS_WEAPONS_WHEN_DEAD(gSuspect, false);

    gSuspectBlip = MakeBlip(gSuspect, BLIPCOL_RED, "Suspect");
    SET_BLIP_ROUTE(gSuspectBlip, true);

    gAlerted = false;
    gHostile = false;
    gSurrendered = false;
    gCuffed = false;
    gBailed = false;
    gStoppedSince = 0;
    gLastArrestTry = 0;
    gCallState = CS_ACTIVE;
    Notify("Responding. The suspect is marked ~r~red~s~ on your map.");
}

void SuspectFlee(void)
{
    CLEAR_PED_TASKS(gSuspect);
    TASK_SMART_FLEE_PED(gSuspect, gPed, 500.0f, -1, false, false);
}

void SuspectFight(void)
{
    gHostile = true;
    SET_RELATIONSHIP_BETWEEN_GROUPS(5, gSuspectGroup, GET_HASH_KEY("PLAYER"));
    SET_RELATIONSHIP_BETWEEN_GROUPS(5, gSuspectGroup, GET_HASH_KEY("COP"));
    SET_PED_COMBAT_ATTRIBUTES(gSuspect, 46, true);   /* always fight */
    SET_PED_FLEE_ATTRIBUTES(gSuspect, 0, false);
    CLEAR_PED_TASKS(gSuspect);
    TASK_COMBAT_PED(gSuspect, gPed, 0, 16);
}

void AlertSuspect(void)
{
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
    else
    {
        SET_DRIVER_ABILITY(gSuspect, 1.0f);
        SET_DRIVER_AGGRESSIVENESS(gSuspect, 1.0f);
        SuspectFlee();   /* in a car this makes them drive away */
        Notify("~r~PURSUIT IN PROGRESS!~s~ Stop the vehicle.");
    }
}

void TryArrest(void)
{
    int chance;

    gLastArrestTry = Now();

    if (gCallType == CALL_FOOT) chance = 60;
    else if (gCallType == CALL_ARMED) chance = 35;
    else chance = 50;

    /* a hurt suspect almost always gives up */
    if (GET_ENTITY_HEALTH(gSuspect) < 150)
        chance = 90;

    if (GET_RANDOM_INT_IN_RANGE(0, 100) < chance)
    {
        CLEAR_PED_TASKS_IMMEDIATELY(gSuspect);
        REMOVE_ALL_PED_WEAPONS(gSuspect, true);
        SET_RELATIONSHIP_BETWEEN_GROUPS(3, gSuspectGroup, GET_HASH_KEY("PLAYER"));
        TASK_HANDS_UP(gSuspect, -1, gPed, -1, false);
        gSurrendered = true;
        gSurrenderTime = Now();
        Notify("\"OK, OK! Don't shoot!\"");
    }
    else
    {
        Notify("The suspect ~r~refuses to comply~s~!");
        if (gCallType == CALL_ARMED && GET_RANDOM_INT_IN_RANGE(0, 100) < 50)
            SuspectFight();
        else
            SuspectFlee();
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
        gPrompt = "Press ~INPUT_CONTEXT~ to respond to the callout.";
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
    if (!DOES_ENTITY_EXIST(gSuspect))
    {
        EndCallout("~b~Dispatch:~s~ Callout closed.");
        return;
    }
    if (IS_ENTITY_DEAD(gSuspect) || IS_PED_FATALLY_INJURED(gSuspect))
    {
        EndCallout("Suspect is down. ~g~Callout complete.~s~ Code 4.");
        return;
    }

    dist = DistToEntity(gSuspect);

    /* hands up -> cuffs -> taken away */
    if (gSurrendered)
    {
        if (!gCuffed && Now() - gSurrenderTime > 2500)
        {
            SET_ENABLE_HANDCUFFS(gSuspect, true);
            gCuffed = true;
            Notify("Suspect is ~g~cuffed~s~.");
        }
        if (Now() - gSurrenderTime > 6000)
        {
            DELETE_PED(&gSuspect);
            EndCallout("Suspect ~g~in custody~s~ and transported. Good work, officer!");
        }
        return;
    }

    if (gAlerted && dist > 500.0f)
    {
        EndCallout("You ~r~lost the suspect~s~. Dispatch has closed the call.");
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
        gPrompt = "Press ~INPUT_CONTEXT~ to arrest the suspect.";
        if (gActionPressed && Now() - gLastArrestTry > 1500)
            TryArrest();
    }
}

/* ===================================================================== */
/*  DUTY                                                                 */
/* ===================================================================== */

void SpawnCruiser(void)
{
    vector3 pos;
    float h;
    Hash model = GET_HASH_KEY("POLICE3");

    if (!GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(PlayerPos(), &pos, &h, 1, 3.0f, 0))
        return;
    if (!LoadModel(model))
        return;
    gCruiser = CREATE_VEHICLE(model, pos, h, false, true);
    SET_ENTITY_AS_MISSION_ENTITY(gCruiser, true, true);
    SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER(gCruiser, true);
    SET_MODEL_AS_NO_LONGER_NEEDED(model);
}

void GoOnDuty(void)
{
    if (!IS_PED_ON_FOOT(gPed))
    {
        Notify("Get out of your vehicle to go on duty.");
        return;
    }

#if USE_COP_UNIFORM
    {
        Hash copModel = GET_HASH_KEY("S_M_Y_COP_01");
        if (LoadModel(copModel))
        {
            gOldModel = GET_ENTITY_MODEL(gPed);
            SET_PLAYER_MODEL(gPlayer, copModel);
            gPed = PLAYER_PED_ID();          /* the player ped changes after a model swap */
            SET_PED_DEFAULT_COMPONENT_VARIATION(gPed);
            SET_MODEL_AS_NO_LONGER_NEEDED(copModel);
        }
    }
#endif

    GIVE_WEAPON_TO_PED(gPed, WEAPON_NIGHTSTICK, 1, false, false);
    GIVE_WEAPON_TO_PED(gPed, WEAPON_STUNGUN, 100, false, false);
    GIVE_WEAPON_TO_PED(gPed, WEAPON_PUMPSHOTGUN, 60, false, false);
    GIVE_WEAPON_TO_PED(gPed, WEAPON_PISTOL, 250, false, true);
    SET_PED_ARMOUR(gPed, 100);

    CLEAR_PLAYER_WANTED_LEVEL(gPlayer);
    SET_MAX_WANTED_LEVEL(0);
    SET_POLICE_IGNORE_PLAYER(gPlayer, true);

    SpawnCruiser();

    gOnDuty = true;
    gCallState = CS_NONE;
    gNextCallTime = Now() + 20000;
    Notify("You are now ~b~ON DUTY~s~. Hold D-pad Left for the Police Radio.");
}

void GoOffDuty(void)
{
    if (gCallState != CS_NONE)
        EndCallout(0);
    DismissBackup();
    ReleaseCar(&gCruiser);

#if USE_COP_UNIFORM
    if (gOldModel != 0 && IS_PED_ON_FOOT(gPed) && LoadModel(gOldModel))
    {
        SET_PLAYER_MODEL(gPlayer, gOldModel);
        gPed = PLAYER_PED_ID();
        SET_PED_DEFAULT_COMPONENT_VARIATION(gPed);
        SET_MODEL_AS_NO_LONGER_NEEDED(gOldModel);
    }
#endif

    SET_MAX_WANTED_LEVEL(5);
    SET_POLICE_IGNORE_PLAYER(gPlayer, false);
    gOnDuty = false;
    Notify("You are now ~r~OFF DUTY~s~.");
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

void BuildMenu(void)
{
    gMenuCount = 0;
    if (!gOnDuty)
        AddMenuItem(MI_GO_ON_DUTY);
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

void RequestCallout(void)
{
    gCallType = GET_RANDOM_INT_IN_RANGE(CALL_FOOT, CALL_PURSUIT + 1);
    StartCallout();
}

void RunMenuItem(int item)
{
    CloseMenu();
    if (item == MI_GO_ON_DUTY)        GoOnDuty();
    else if (item == MI_GO_OFF_DUTY)  GoOffDuty();
    else if (item == MI_REQUEST_CALL) RequestCallout();
    else if (item == MI_RESPOND_CALL) StartCallout();
    else if (item == MI_END_CALL)     EndCallout("~b~Dispatch:~s~ Callout cancelled. Back on patrol.");
    else if (item == MI_CALL_BACKUP)  CallBackup();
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
    float w = 0.22f;

    /* title */
    DRAW_RECT(Vector2(x, top - rowH), Size(w, rowH), RGBA(20, 50, 120, 230));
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

/* Hold KEY_RADIO to open/close the menu (a quick tap does nothing) */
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

    ADD_RELATIONSHIP_GROUP("PATROL_SUSPECTS", &gSuspectGroup);

    WAIT(3000);
    Notify("~b~Liberty City Patrol~s~ loaded. Hold D-pad Left to open the Police Radio.");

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

        CheckRadioButton();
        if (gMenuOpen)
            UpdateMenu();

        if (!gOnDuty)
            continue;

        /* keep the radio wheel from popping up while holding D-pad Left in a car */
        DISABLE_CONTROL_ACTION(0, INPUT_VEH_RADIO_WHEEL, true);

        DrawDutyHud();
        UpdateCallouts();
        UpdateBackup();

        if (!gMenuOpen)
            DrawPrompt();
    }
}
