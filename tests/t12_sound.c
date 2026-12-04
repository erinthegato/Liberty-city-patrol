#ifndef TARGET_RDR2
#define TARGET_RDR2 99
#endif
#include "types.h"
#include "constants.h"
#include "intrinsics.h"
#include "natives.h"

void main()
{
    PLAY_SOUND_FRONTEND(-1, "SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET", true);
    DISABLE_CONTROL_ACTION(0, INPUT_PHONE, true);
    if (IS_DISABLED_CONTROL_JUST_PRESSED(2, INPUT_FRONTEND_ACCEPT)) WAIT(1);
    while (true) { WAIT(0); }
}
