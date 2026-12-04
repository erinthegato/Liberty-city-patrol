#ifndef TARGET_RDR2
#define TARGET_RDR2 99
#endif
#include "types.h"
#include "constants.h"
#include "intrinsics.h"
#include "natives.h"

Ped gA;
Ped gB;
float Dist(Entity e) { return VDIST(GET_ENTITY_COORDS(PLAYER_PED_ID(), true), GET_ENTITY_COORDS(e, true)); }
void main()
{
    bool aok = DOES_ENTITY_EXIST(gA);
    float d = Dist(aok ? gA : gB);
    float r = (d > 2.0f) ? 70.0f : 40.0f;
    while (true) { WAIT(0); }
}
