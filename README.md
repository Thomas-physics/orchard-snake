# Orchard Snake

[Play or install on your phone](https://thomas-physics.github.io/orchard-snake/)
· [Download the desktop source ZIP](https://thomas-physics.github.io/orchard-snake/orchard-snake-desktop.zip)
· [Download the standalone HTML game](https://thomas-physics.github.io/orchard-snake/orchard-snake.html)

## Phone

1. Open the game while online. On iPhone, use Safari's **Share → Add to Home Screen**. On Android, use Chrome's **Install app** or **Add to Home screen**.
2. Launch the game from the home screen while still online. Once it says **Offline ready**, it can reopen without a connection.
3. Swipe on the board or in the area around the direction buttons. You can also tap the buttons.

The standalone HTML file also runs offline in browsers that support scripts in local HTML files.

## Computer

The browser version works on computers too. To run the original desktop versions, extract the source ZIP and open a terminal in its `desktop` folder. These versions target Linux, including Ubuntu on WSL.

### C terminal game

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 snake.c -o snake
./snake --size 12 --difficulty medium --apples 5
```

### Python graphical game

Requires GCC, Python 3 with Tkinter, and a graphical display such as WSLg. The launcher compiles the shared C engine automatically.

```bash
python3 snake_gui.py --size 12 --difficulty medium --apples 5
```

Use the arrow keys or WASD to steer and Q to quit. In the graphical version, R restarts the game. Both programs support `--help`. The board side is 4–30, the difficulty is easy, medium, or hard, and the apple limit is 1 through the board area minus one.
