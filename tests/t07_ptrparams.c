#ifndef TARGET_RDR2
#define TARGET_RDR2 99
#endif
#include "types.h"
#include "constants.h"
#include "intrinsics.h"
#include "natives.h"

Ped gSus;
Blip gBlip;
void ReleasePed(Ped* p)
{
    if (DOES_ENTITY_EXIST(*p))
        SET_PED_AS_NO_LONGER_NEEDED(p);
    *p = 0;
}
void RemoveBlipSafe(Blip* b)
{
    if (DOES_BLIP_EXIST(*b))
        REMOVE_BLIP(b);
    *b = 0;
}
void main()
{
    ReleasePed(&gSus);
    RemoveBlipSafe(&gBlip);
    while (true) { WAIT(0); }
}
