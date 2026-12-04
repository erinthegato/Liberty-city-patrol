#ifndef TARGET_RDR2
#define TARGET_RDR2 99
#endif
#include "types.h"
#include "constants.h"
#include "intrinsics.h"
#include "natives.h"

const char* gPrompt;
void main()
{
    while (true)
    {
        WAIT(0);
        gPrompt = 0;
        if (GET_GAME_TIMER() > 5) gPrompt = "Press ~INPUT_CONTEXT~ now";
        if (gPrompt != 0)
        {
            BEGIN_TEXT_COMMAND_DISPLAY_HELP("STRING");
            ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(gPrompt);
            END_TEXT_COMMAND_DISPLAY_HELP(0, false, false, -1);
        }
    }
}
