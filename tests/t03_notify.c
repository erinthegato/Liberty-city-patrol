#ifndef TARGET_RDR2
#define TARGET_RDR2 99
#endif
#include "types.h"
#include "constants.h"
#include "intrinsics.h"
#include "natives.h"

void Notify(const char* text)
{
    _SET_NOTIFICATION_TEXT_ENTRY("STRING");
    ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    _DRAW_NOTIFICATION(false, true);
}
void main()
{
    Notify("hello");
    while (true) { WAIT(0); }
}
