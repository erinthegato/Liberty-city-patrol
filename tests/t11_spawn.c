#ifndef TARGET_RDR2
#define TARGET_RDR2 99
#endif
#include "types.h"
#include "constants.h"
#include "intrinsics.h"
#include "natives.h"

Vehicle gCar;
Ped gPed;
void main()
{
    Hash m = GET_HASH_KEY("POLICE3");
    Hash c = GET_HASH_KEY("S_M_Y_COP_01");
    REQUEST_MODEL(m);
    while (!HAS_MODEL_LOADED(m)) WAIT(0);
    gCar = CREATE_VEHICLE(m, GET_ENTITY_COORDS(PLAYER_PED_ID(), true), 0.0f, false, true);
    gPed = CREATE_PED_INSIDE_VEHICLE(gCar, 6, c, -1, false, true);
    TASK_VEHICLE_DRIVE_TO_COORD(gPed, gCar, GET_ENTITY_COORDS(PLAYER_PED_ID(), true), 30.0f, 1, GET_ENTITY_MODEL(gCar), 1074528293, 15.0f, -1.0f);
    TASK_FOLLOW_TO_OFFSET_OF_ENTITY(gPed, PLAYER_PED_ID(), Vector3(2.0f, -2.0f, 0.0f), 2.0f, -1, 2.0f, true);
    GIVE_WEAPON_TO_PED(gPed, WEAPON_PISTOL, 500, false, true);
    while (true) { WAIT(0); }
}
