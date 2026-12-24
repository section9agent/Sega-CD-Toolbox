/* A small SGDK program. Sega CD Toolbox builds it into a bootable disc.
   Move the ball with the D-pad. A makes it beep. */
#include <genesis.h>
#include "art.h"

int main(bool hard)
{
    s16 x = 144, y = 96;
    u16 beep = 0;

    PAL_setColor(0, RGB24_TO_VDPCOLOR(0x140A3C));
    PAL_setColor(15, RGB24_TO_VDPCOLOR(0x00DCFF));
    SPR_init();
    PAL_setPalette(PAL1, ball.palette->data, DMA);
    Sprite *s = SPR_addSprite(&ball, x, y, TILE_ATTR(PAL1, TRUE, FALSE, FALSE));

    VDP_drawText("SGDK ON SEGA CD", 12, 3);
    VDP_drawText("D-PAD MOVES   A BEEPS", 9, 25);

    while (TRUE)
    {
        const u16 joy = JOY_readJoypad(JOY_1);

        if ((joy & BUTTON_LEFT) && x > 0) x -= 2;
        if ((joy & BUTTON_RIGHT) && x < 288) x += 2;
        if ((joy & BUTTON_UP) && y > 32) y -= 2;
        if ((joy & BUTTON_DOWN) && y < 160) y += 2;
        if (joy & BUTTON_A) beep = 8;
        PSG_setEnvelope(0, beep ? 2 : PSG_ENVELOPE_MIN);
        PSG_setFrequency(0, 440 + (x << 1));
        if (beep) beep--;

        SPR_setPosition(s, x, y);
        SPR_update();
        SYS_doVBlankProcess();
    }
}
