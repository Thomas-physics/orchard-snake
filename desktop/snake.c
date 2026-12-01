/*
 * Snake for the Ubuntu terminal
 *
 * In Ubuntu, compile and run from the directory containing snake.c.
 *   gcc -std=c11 -Wall -Wextra -Wpedantic -O2 snake.c -o snake
 *   ./snake
 *
 * Command-line options
 *   -s, --size N           Set the square board's side length (4 to 30).
 *                          Defaults to 12. A positional size also works (./snake 6).
 *   -d, --difficulty LEVEL Set the time per move: easy (220 ms),
 *                          medium (140 ms, default), or hard (85 ms).
 *   -a, --apples N         Cap the apples on the board (default 1).
 *                          Valid values are 1 through the board area minus 1.
 *   -h, --help             Show usage and exit.
 *
 *   ./snake --size 10 --difficulty hard --apples 5
 *
 * Use the arrow keys or WASD to start and steer. Press Q to quit.
 * For the animated window, run python3 snake_gui.py from the same directory.
 */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <getopt.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include "snake_game.h"

static struct termios original_terminal;
static volatile sig_atomic_t interrupted;
static int screen_active;

static void stop(int signal_number)
{
    (void)signal_number;
    interrupted = 1;
}

static void restore_terminal(void)
{
    if (!screen_active)
        return;
    screen_active = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &original_terminal);
    fputs("\033[?25h\033[?1049l", stdout);
    fflush(stdout);
}

static int terminal_fits(int side)
{
    struct winsize size;
    int width = 2 * side + 3;
    if (width < 44)
        width = 44;
    return ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 &&
           size.ws_col >= width && size.ws_row >= side + 4;
}

static void draw(const Game *game, const char *status)
{
    char cells[MAX_SIDE][MAX_SIDE];
    for (int y = 0; y < game->side; ++y)
        for (int x = 0; x < game->side; ++x)
            cells[y][x] = game->apples[y][x] ? '*' : '.';
    for (int i = game->length - 1; i >= 0; --i)
        cells[game->body[i].y][game->body[i].x] = i == 0 ? '@' : 'o';

    fputs("\033[H", stdout);
    for (int y = -1; y <= game->side; ++y) {
        int border = y == -1 || y == game->side;
        putchar(border ? '+' : '|');
        for (int x = 0; x < game->side; ++x) {
            putchar(border ? '-' : cells[y][x]);
            putchar(border ? '-' : ' ');
        }
        printf("%c\n", border ? '+' : '|');
    }
    printf("Length %d / %d   * apple\033[K\n", game->length, game->side * game->side);
    printf("%s\033[K", status);
    fflush(stdout);
}

static long long milliseconds(void)
{
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

/* Preserve the escape-sequence state across individual reads. */
static Cell read_direction(unsigned char key, int *escape)
{
    if (key == 27) {
        *escape = 1;
        return (Cell){0, 0};
    }
    if (*escape == 1 && (key == '[' || key == 'O')) {
        *escape = 2;
        return (Cell){0, 0};
    }
    int arrow = *escape == 2;
    *escape = 0;
    if (key == 'w' || key == (arrow ? 'A' : 'W')) return (Cell){0, -1};
    if (key == 's' || key == (arrow ? 'B' : 'S')) return (Cell){0, 1};
    if (key == 'a' || key == (arrow ? 'D' : 'A')) return (Cell){-1, 0};
    if (key == 'd' || key == (arrow ? 'C' : 'D')) return (Cell){1, 0};
    return (Cell){0, 0};
}

static int parse_side(const char *text, int *side)
{
    char *end;
    long value = strtol(text, &end, 10);
    if (end == text || *end != '\0' || value < MIN_SIDE || value > MAX_SIDE) {
        fprintf(stderr, "Board size must be an integer from %d to %d.\n",
                MIN_SIDE, MAX_SIDE);
        return 0;
    }
    *side = (int)value;
    return 1;
}

static void usage(FILE *stream, const char *program)
{
    fprintf(stream,
            "Usage: %s [--size N] [--difficulty LEVEL] [--apples N]\n"
            "       %s N\n"
            "  -s, --size N            Board side, %d to %d (default %d)\n"
            "  -d, --difficulty LEVEL  easy (%d ms), medium (%d ms, default),\n"
            "                          hard (%d ms) per move\n"
            "  -a, --apples N          Apple limit, 1 to board area minus 1 (default 1)\n"
            "  -h, --help              Show this help\n",
            program, program, MIN_SIDE, MAX_SIDE, DEFAULT_SIDE,
            EASY_MS, MEDIUM_MS, HARD_MS);
}

int main(int argc, char **argv)
{
    static const struct option options[] = {
        {"size", required_argument, NULL, 's'},
        {"difficulty", required_argument, NULL, 'd'},
        {"apples", required_argument, NULL, 'a'},
        {"help", no_argument, NULL, 'h'},
        {0}
    };
    int side = DEFAULT_SIDE, tick_ms = MEDIUM_MS, size_set = 0;
    const char *apple_arg = "1";
    int option;
    while ((option = getopt_long(argc, argv, "s:d:a:h", options, NULL)) != -1) {
        switch (option) {
        case 's':
            if (!parse_side(optarg, &side))
                return EXIT_FAILURE;
            size_set = 1;
            break;
        case 'd':
            if (strcmp(optarg, "easy") == 0)
                tick_ms = EASY_MS;
            else if (strcmp(optarg, "medium") == 0)
                tick_ms = MEDIUM_MS;
            else if (strcmp(optarg, "hard") == 0)
                tick_ms = HARD_MS;
            else {
                fputs("Difficulty must be easy, medium, or hard.\n", stderr);
                return EXIT_FAILURE;
            }
            break;
        case 'a':
            apple_arg = optarg;
            break;
        case 'h':
            usage(stdout, argv[0]);
            return EXIT_SUCCESS;
        default:
            usage(stderr, argv[0]);
            return EXIT_FAILURE;
        }
    }
    if (argc - optind > 1 || (size_set && optind < argc)) {
        usage(stderr, argv[0]);
        return EXIT_FAILURE;
    }
    if (optind < argc && !parse_side(argv[optind], &side))
        return EXIT_FAILURE;
    char *end;
    long apple_limit = strtol(apple_arg, &end, 10);
    if (end == apple_arg || *end != '\0' || apple_limit < 1 ||
        apple_limit >= side * side) {
        fprintf(stderr, "Apple limit must be an integer from 1 to %d for a %dx%d board.\n",
                side * side - 1, side, side);
        return EXIT_FAILURE;
    }
    if (!terminal_fits(side)) {
        fprintf(stderr, "Use a terminal at least %d columns by %d rows.\n",
                2 * side + 3 > 44 ? 2 * side + 3 : 44, side + 4);
        return EXIT_FAILURE;
    }
    if (tcgetattr(STDIN_FILENO, &original_terminal) == -1) {
        perror("Reading terminal settings");
        return EXIT_FAILURE;
    }
    struct sigaction action = {.sa_handler = stop};
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) == -1 ||
        sigaction(SIGTERM, &action, NULL) == -1 ||
        sigaction(SIGHUP, &action, NULL) == -1) {
        perror("Setting signal handlers");
        return EXIT_FAILURE;
    }
    struct termios input = original_terminal;
    input.c_lflag &= ~(ICANON | ECHO);
    input.c_cc[VMIN] = 1;
    input.c_cc[VTIME] = 0;
    input.c_cc[VSUSP] = _POSIX_VDISABLE;
    if (atexit(restore_terminal) != 0 ||
        tcsetattr(STDIN_FILENO, TCSANOW, &input) == -1) {
        fputs("Could not configure terminal input.\n", stderr);
        return EXIT_FAILURE;
    }
    screen_active = 1;
    fputs("\033[?1049h\033[?25l\033[2J", stdout);

    srand((unsigned)time(NULL));
    Game game = new_game(side, (int)apple_limit);
    draw(&game, "Arrows or WASD to start. Q to quit.");
    Cell next = game.direction;
    int started = 0, turned = 0, escape = 0;
    Result result = PLAYING;
    long long deadline = 0;
    struct pollfd keyboard = {.fd = STDIN_FILENO, .events = POLLIN};
    while (!interrupted) {
        if (!terminal_fits(game.side)) {
            restore_terminal();
            fputs("The terminal became too small.\n", stderr);
            return EXIT_FAILURE;
        }
        int moving = started && result == PLAYING;
        long long remaining = moving ? deadline - milliseconds() : MEDIUM_MS;
        if (remaining <= 0) {
            game.direction = next;
            result = advance(&game);
            turned = 0;
            const char *status = "Arrows or WASD to steer. Q to quit.";
            if (result == LOST) status = "Game over. Press Q to quit.";
            if (result == WON) status = "You filled the board! Press Q to quit.";
            draw(&game, status);
            deadline = milliseconds() + tick_ms;
            continue;
        }
        int ready = poll(&keyboard, 1, (int)remaining);
        if (ready == -1 && errno == EINTR)
            continue;
        if (ready == -1 || (ready > 0 && !(keyboard.revents & POLLIN)))
            break;
        if (ready == 0)
            continue;
        unsigned char key;
        ssize_t count = read(STDIN_FILENO, &key, 1);
        if (count < 0 && errno == EINTR)
            continue;
        if (count != 1 || key == 'q' || key == 'Q')
            break;
        Cell direction = read_direction(key, &escape);
        if (result != PLAYING || (!direction.x && !direction.y))
            continue;
        if (!started) {
            started = 1;
            next = direction;
            turned = 1;
            deadline = milliseconds() + tick_ms;
        } else if (!turned && can_turn(&game, direction)) {
            next = direction;
            turned = 1;
        }
    }
    return EXIT_SUCCESS;
}
