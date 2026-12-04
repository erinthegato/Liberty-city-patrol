#ifndef TARGET_RDR2
#define TARGET_RDR2 99
#endif
#include "types.h"
#include "constants.h"
#include "intrinsics.h"
#include "natives.h"

int gItems[8];
int gCount;
const char* Label(int item)
{
    if (item == 1) return "One";
    if (item == 2) return "Two";
    return "Close";
}
void Add(int item)
{
    if (gCount < 8)
    {
        gItems[gCount] = item;
        gCount++;
    }
}
void main()
{
    int i;
    Add(1); Add(2);
    for (i = 0; i < gCount; i++)
    {
        BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
        ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(Label(gItems[i]));
        END_TEXT_COMMAND_DISPLAY_TEXT(Vector2(0.1f, 0.1f * i));
    }
    while (true) { WAIT(0); }
}
