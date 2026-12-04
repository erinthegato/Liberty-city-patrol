#ifndef TARGET_RDR2
#define TARGET_RDR2 99
#endif
#include "types.h"
#include "constants.h"
#include "intrinsics.h"
#include "natives.h"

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
void main()
{
    while (true)
    {
        WAIT(0);
        DRAW_RECT(Vector2(0.5f, 0.5f), Size(0.2f, 0.04f), RGBA(0, 0, 0, 170));
        DrawText("hi", 0.5f, 0.5f, 0.4f, true, RGBA(255, 255, 255, 255));
    }
}
