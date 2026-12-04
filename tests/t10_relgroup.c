#ifndef TARGET_RDR2
#define TARGET_RDR2 99
#endif
#include "types.h"
#include "constants.h"
#include "intrinsics.h"
#include "natives.h"

Hash gGroup;
void main()
{
    ADD_RELATIONSHIP_GROUP("PATROL_SUSPECTS", &gGroup);
    SET_RELATIONSHIP_BETWEEN_GROUPS(5, gGroup, GET_HASH_KEY("PLAYER"));
    while (true) { WAIT(0); }
}
