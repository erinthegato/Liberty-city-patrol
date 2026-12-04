#ifndef TARGET_RDR2
#define TARGET_RDR2 99
#endif
#include "types.h"
#include "constants.h"
#include "intrinsics.h"
#include "natives.h"

Ped gPed;
vector3 PlayerPos(void)
{
    return GET_ENTITY_COORDS(gPed, true);
}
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
void main()
{
    vector3 pos;
    float h;
    gPed = PLAYER_PED_ID();
    FindRoadSpot(10.0f, 50.0f, &pos, &h);
    while (true) { WAIT(0); }
}
