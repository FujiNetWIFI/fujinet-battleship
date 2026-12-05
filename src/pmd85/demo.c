#if defined(__PMD85__) && defined(PMD85_DEMO)

/**
 * @brief   Board demo - Tesla PMD 85
 * @license gpl v. 3, see LICENSE for details
 *
 * Built with `make pmd85 PMD85_DEMO=<mode>`: initGraphics() runs this
 * instead of returning to the game, starting in colour mode <mode> (1 Mono,
 * 2 RGBM, 3 ColorACE). It draws a made-up game through the graphics
 * functions (src/pmd85/graphics.c), to check the symbols and the layout
 * without a server. Keys:
 *   C        next colour mode (Mono, RGBM, ColorACE)
 *   2 3 4    that many players
 *   1        placing ships (one board)
 *   E        the end game message
 *   S        play the next sound, its name on the status line
 * Until the first key it moves to the next colour mode every 10 seconds.
 *
 * The game is in its middle and it is eric's turn: his cursor blinks on
 * everyone else's field, then his attack falls on them at that cell, as in
 * the game - a miss for you and thom, a second hit on honza's carrier - and
 * after a while the cell is cleared and it starts again. Every field has its
 * sunk ships burnt out cell by cell (the legend shows the same ships sunk),
 * a hit or two on ships still afloat, and more misses than hits.
 */

#include "../misc.h"
#include "../gamelogic.h"
#include "pmd85.h"

static const uint8_t ships[5] = {5, 4, 3, 3, 2};
/* Ship positions as the game sends them: 0-99, +100 for vertical. Player 0
   is you and the ships are shown; the others' are hidden but for their hits. */
static const uint8_t shipPos[4][5] = {
    {101, 23, 45, 177, 88},
    {108, 61, 133, 86, 15},
    {70, 102, 157, 5, 189},
    {90, 106, 41, 168, 23},
};
/* Hits on ships still afloat (255: none) */
static const uint8_t extraHits[4][2] = {
    {21, 25},
    {28, 255},
    {72, 22},
    {92, 255},
};
static const char *const names[4] = {"you", "eric", "honza", "thom"};

#define ACTIVE 1        // eric
#define TARGET_X 3      // his cursor on the others' fields, where his attack falls
#define TARGET_Y 7
#define TARGET (TARGET_Y * 10 + TARGET_X)

/* The sounds, for the S key */
static void (*const sounds[])(void) = {
    soundCursor, soundSelect, soundInvalid, soundTick, soundPlaceShip,
    soundJoinGame, soundMyTurn, soundAttack, soundMiss, soundHit, soundSink,
    soundGameDone,
};
static const char *const soundNames[] = {
    "cursor", "select", "invalid", "tick", "place ship",
    "join game", "my turn", "attack", "miss", "hit", "sink",
    "game done",
};
#define SOUNDS (sizeof(sounds) / sizeof(sounds[0]))

static uint8_t field[4][100];
static uint8_t players = 4;
static bool placing, endgame;

/* As the legend shows it: ship j of player p afloat? */
static bool afloat(uint8_t p, uint8_t j)
{
    return ((p + j) & 1) || j == 0;
}

/* Mark the cells of ship j of player p in f with v */
static void markShip(uint8_t *f, uint8_t p, uint8_t j, uint8_t v)
{
    static uint8_t pos, step, n;

    pos = shipPos[p][j];
    step = 1;
    if (pos > 99)
    {
        pos -= 100;
        step = 10;
    }
    for (n = ships[j]; n; n--, pos += step)
        f[pos] = v;
}

static void makeFields(void)
{
    static uint8_t p, j, hits, misses, pos;
    static uint8_t ship[100];
    static uint16_t seed;

    memset(field, 0, sizeof(field));
    seed = 12345;
    for (p = 0; p < 4; p++)
    {
        // Where the ships are, so the misses miss them
        memset(ship, 0, sizeof(ship));
        for (j = 0; j < 5; j++)
            markShip(ship, p, j, 1);

        hits = 0;
        for (j = 0; j < 5; j++)
        {
            if (!afloat(p, j))
            {
                markShip(field[p], p, j, FIELD_ATTACK);
                hits += ships[j];
            }
        }
        for (j = 0; j < 2; j++)
        {
            if (extraHits[p][j] < 100)
            {
                field[p][extraHits[p][j]] = FIELD_ATTACK;
                hits++;
            }
        }

        // Half again as many misses as hits, anywhere else
        for (misses = hits + hits / 2; misses;)
        {
            seed = seed * 25173 + 13849;
            pos = (seed >> 8) % 100;
            if (pos == TARGET || ship[pos] || field[p][pos])
                continue;
            field[p][pos] = FIELD_MISS;
            misses--;
        }
    }
}

static void draw(void)
{
    static uint8_t i, j;

    resetScreen();
    drawBoard(placing ? 1 : players);

    if (placing)
    {
        centerText(5, "place your five ships");
        centerTextAlt(7, "press R to rotate");
        for (i = 0; i < 5; i++)
            drawShip(0, ships[i], shipPos[0][i], false);
        return;
    }

    for (i = 0; i < 5; i++)
        drawShip(0, ships[i], shipPos[0][i], false);
    for (i = 0; i < players; i++)
    {
        drawGamefield(i, field[i]);
        for (j = 0; j < 5; j++)
            drawLegendShip(i, j, ships[j], afloat(i, j));
        drawPlayerName(i, names[i], i == ACTIVE);
    }
    drawConnectionIcon(true);
    drawClock();
    drawTextAlt(WIDTH - 4, HEIGHT - 1, "15");
    if (endgame)
        drawEndgameMessage("honza won the game");
}

/* The fields eric's attack falls on */
static bool target(uint8_t p)
{
    return p != ACTIVE && p < players;
}

/* One step of eric's turn: t counts frames, 0-299 */
static void turn(uint16_t t)
{
    static uint8_t p;

    if (t <= 150)
    {
        // His cursor blinks on everyone else's field: frames 0, 1, 2 as in
        // the game, and frame 0 (the bare cell) as the attack starts
        if (t % 10 == 0)
        {
            for (p = 0; p < 4; p++)
                if (target(p))
                    drawGamefieldCursor(p, TARGET_X, TARGET_Y, field[p], t < 150 ? (t / 10) % 3 : 0);
        }
    }
    if (t >= 150 && t < 180)
    {
        // The attack falls everywhere but on his field
        if (t % 5 == 0)
        {
            for (p = 0; p < 4; p++)
                if (target(p))
                    drawGamefieldUpdate(p, field[p], TARGET, 10 + (t - 150) / 5);
        }
    }
    else if (t < 208)
    {
        // A hit on honza's carrier, misses elsewhere; the hit flickers
        if (t == 180)
        {
            for (p = 0; p < 4; p++)
                field[p][TARGET] = p == 2 ? FIELD_ATTACK : FIELD_MISS;
        }
        if (t % 4 == 0)
        {
            for (p = 0; p < 4; p++)
                if (target(p))
                    drawGamefieldUpdate(p, field[p], TARGET, ((207 - t) / 4) & 1);
        }
    }
    else if (t == 299)
    {
        // Clear the cell for the next round: sea, drawn as a cursor's frame 0
        for (p = 0; p < 4; p++)
        {
            field[p][TARGET] = 0;
            if (target(p))
                drawGamefieldCursor(p, TARGET_X, TARGET_Y, field[p], 0);
        }
    }
}

void pmd85_demo(void)
{
    static uint8_t k, sound;
    static uint16_t idle, t;

    // PMD85_DEMO is the colour mode to start in
    prefs.colorMode = PMD85_DEMO - 1;
    cycleNextColor();
    makeFields();
    draw();
    idle = 0;
    t = 0;
    for (;;)
    {
        waitvsync();

        // Until a key is pressed, the next colour mode every 10 s
        if (idle != 0xFFFF && ++idle == 500)
        {
            idle = 0;
            cycleNextColor();
            draw();
        }

        if (!placing && !endgame)
            turn(t);
        if (++t == 300)
            t = 0;

        if (!kbhit())
            continue;
        idle = 0xFFFF;
        k = cgetc();
        if (k == 's' || k == 'S')
        {
            // Name it, then play it
            drawSpace(4, HEIGHT - 1, WIDTH - 9);
            centerText(HEIGHT - 1, soundNames[sound]);
            sounds[sound]();
            if (++sound == SOUNDS)
                sound = 0;
            continue;
        }
        switch (k)
        {
        case 'c':
        case 'C':
            cycleNextColor();
            break;
        case '1':
            placing = true;
            break;
        case '2':
        case '3':
        case '4':
            placing = false;
            players = k - '0';
            break;
        case 'e':
        case 'E':
            endgame = !endgame;
            break;
        default:
            continue;
        }
        // Start the turn again on the redrawn screen
        for (k = 0; k < 4; k++)
            field[k][TARGET] = 0;
        t = 0;
        draw();
    }
}

#endif /* __PMD85__ && PMD85_DEMO */
