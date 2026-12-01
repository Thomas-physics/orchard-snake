#include "snake_game.h"
#include <time.h>

/* The window owns the clock and animation. C owns the game state. */
Game *snake_create(int side, int apples)
{
    if (side < MIN_SIDE || side > MAX_SIDE || apples < 1 || apples >= side * side)
        return NULL;
    Game *game = malloc(sizeof *game);
    if (game) {
        static int seeded;
        if (!seeded) {
            srand((unsigned)time(NULL));
            seeded = 1;
        }
        *game = new_game(side, apples);
    }
    return game;
}

void snake_destroy(Game *game)
{
    free(game);
}

int snake_tick(Game *game, int x, int y)
{
    Cell turn = {x, y};
    if ((abs(x) + abs(y) == 1) && can_turn(game, turn))
        game->direction = turn;
    return advance(game);
}

int snake_snapshot(const Game *game, int *body, unsigned char *apples)
{
    for (int i = 0; i < game->length; ++i)
        body[i] = game->body[i].y * game->side + game->body[i].x;
    for (int y = 0; y < game->side; ++y)
        memcpy(apples + y * game->side, game->apples[y], (size_t)game->side);
    return game->length;
}
