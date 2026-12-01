#ifndef SNAKE_GAME_H
#define SNAKE_GAME_H

#include <stdlib.h>
#include <string.h>

enum {
    MIN_SIDE = 4, MAX_SIDE = 30, DEFAULT_SIDE = 12,
    EASY_MS = 220, MEDIUM_MS = 140, HARD_MS = 85
};
typedef struct { int x, y; } Cell;
typedef enum { PLAYING, LOST, WON } Result;
typedef struct {
    int side, length;
    int apple_limit, apple_count;
    unsigned char apples[MAX_SIDE][MAX_SIDE];
    Cell body[MAX_SIDE * MAX_SIDE]; /* Head first, tail last. */
    Cell direction;
} Game;

static inline int same(Cell a, Cell b)
{
    return a.x == b.x && a.y == b.y;
}

static inline void spawn_apples(Game *game)
{
    int limit = game->side * game->side - game->length;
    if (limit > game->apple_limit)
        limit = game->apple_limit;
    int remaining = limit - game->apple_count;
    if (remaining == 0)
        return;
    int minimum = game->apple_count == 0;
    int spawn = minimum + rand() % (remaining - minimum + 1);
    if (spawn == 0)
        return;

    unsigned char occupied[MAX_SIDE][MAX_SIDE] = {{0}};
    for (int i = 0; i < game->length; ++i)
        occupied[game->body[i].y][game->body[i].x] = 1;

    Cell available[MAX_SIDE * MAX_SIDE];
    int count = 0;
    for (int y = 0; y < game->side; ++y) {
        for (int x = 0; x < game->side; ++x)
            if (!occupied[y][x] && !game->apples[y][x])
                available[count++] = (Cell){x, y};
    }

    /* Sample without replacement by removing each chosen cell. */
    for (int i = 0; i < spawn; ++i) {
        int index = rand() % count;
        Cell apple = available[index];
        available[index] = available[--count];
        game->apples[apple.y][apple.x] = 1;
    }
    game->apple_count += spawn;
}

static inline Result advance(Game *game)
{
    Cell head = {game->body[0].x + game->direction.x,
                 game->body[0].y + game->direction.y};
    if (head.x < 0 || head.x >= game->side ||
        head.y < 0 || head.y >= game->side)
        return LOST;

    int grows = game->apples[head.y][head.x];
    int retained = game->length - !grows;
    /* A non-growing move frees the old tail cell. */
    for (int i = 0; i < retained; ++i)
        if (same(game->body[i], head))
            return LOST;

    memmove(game->body + 1, game->body, (size_t)retained * sizeof(Cell));
    game->body[0] = head;
    if (grows) {
        game->apples[head.y][head.x] = 0;
        --game->apple_count;
        ++game->length;
        if (game->length == game->side * game->side)
            return WON;
        spawn_apples(game);
    }
    return PLAYING;
}

static inline Game new_game(int side, int apple_limit)
{
    Game game = {.side = side, .length = 1, .apple_limit = apple_limit,
                 .direction = {1, 0}, .body = {{side / 2, side / 2}}};
    spawn_apples(&game);
    return game;
}

static inline int can_turn(const Game *game, Cell direction)
{
    return !same(direction, game->direction) &&
           (game->length == 1 ||
            !same(direction, (Cell){-game->direction.x, -game->direction.y}));
}

#endif
