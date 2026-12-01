"""Animated Tk window for the C Snake game.

Run from the directory containing this file in Ubuntu. The GUI needs GCC, Python 3 with
Tkinter, and a graphical display such as WSLg. It builds the C engine
automatically in a temporary directory.

    python3 snake_gui.py
    python3 snake_gui.py --size 10 --difficulty hard --apples 5

Options
    -s, --size N           Set the board side to 4 through 30 (default 12).
                           A positional size also works (python3 snake_gui.py 6).
    -d, --difficulty LEVEL Choose easy (220 ms), medium (140 ms, default),
                           or hard (85 ms) per move.
    -a, --apples N         Cap the apples on the board (default 1).
                           Valid values are 1 through the board area minus 1.
    -h, --help             Show usage and exit.

Use the arrow keys or WASD to start and steer, R to restart, and Q or Esc
to quit. For terminal play, see the compile and run instructions in snake.c.
"""

import argparse
import ctypes as c
import math
from pathlib import Path
import subprocess
import tempfile
import time
import tkinter as tk


SPEEDS = {"easy": 0.220, "medium": 0.140, "hard": 0.085}
DIRECTIONS = {
    "up": (0, -1), "w": (0, -1), "down": (0, 1), "s": (0, 1),
    "left": (-1, 0), "a": (-1, 0), "right": (1, 0), "d": (1, 0),
}


def load_game(directory):
    source = Path(__file__).with_name("snake_gui.c")
    library = Path(directory) / "snake.so"
    subprocess.run(
        ["gcc", "-std=c11", "-O2", "-shared", "-fPIC", str(source), "-o", str(library)],
        check=True,
    )
    engine = c.CDLL(str(library))
    signatures = {
        "snake_create": (c.c_void_p, [c.c_int, c.c_int]),
        "snake_destroy": (None, [c.c_void_p]),
        "snake_tick": (c.c_int, [c.c_void_p, c.c_int, c.c_int]),
        "snake_snapshot": (c.c_int, [c.c_void_p, c.POINTER(c.c_int),
                                    c.POINTER(c.c_ubyte)]),
    }
    for name, (result, arguments) in signatures.items():
        function = getattr(engine, name)
        function.restype, function.argtypes = result, arguments
    return engine


class Orchard:
    def __init__(self, root, engine, side, difficulty, apple_limit):
        self.root, self.engine, self.side = root, engine, side
        self.difficulty, self.apple_limit = difficulty, apple_limit
        self.period = SPEEDS[difficulty]
        self.handle = None
        self.canvas = tk.Canvas(root, bg="#16251e", highlightthickness=0)
        self.canvas.pack(fill="both", expand=True)
        root.title("Orchard Snake")
        root.geometry("660x730")
        root.minsize(360, 440)
        root.bind("<KeyPress>", self.key)
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.reset()
        self.frame()

    def reset(self):
        if self.handle:
            self.engine.snake_destroy(self.handle)
        self.handle = self.engine.snake_create(self.side, self.apple_limit)
        if not self.handle:
            raise RuntimeError("Could not start the C game.")
        self.direction = (1, 0)
        self.queued = None
        self.state = "ready"
        self.moved = 0.0
        self.deadline = 0.0
        self.body, self.apples = self.snapshot()
        self.previous = self.body
        self.birth = {apple: time.monotonic() for apple in self.apples}
        self.bursts = []

    def snapshot(self):
        size = self.side ** 2
        body = (c.c_int * size)()
        apples = (c.c_ubyte * size)()
        length = self.engine.snake_snapshot(self.handle, body, apples)
        return (
            [(cell % self.side, cell // self.side) for cell in body[:length]],
            {(i % self.side, i // self.side) for i, apple in enumerate(apples) if apple},
        )

    def key(self, event):
        key = event.keysym.lower()
        if key in ("q", "escape"):
            self.close()
        elif key == "r":
            self.reset()
        elif key in DIRECTIONS:
            turn = DIRECTIONS[key]
            if self.state == "ready":
                self.queued = turn
                self.state = "playing"
                self.deadline = time.monotonic()
            elif self.state == "playing" and self.queued is None:
                reverse = (-self.direction[0], -self.direction[1])
                if turn != self.direction and (len(self.body) == 1 or turn != reverse):
                    self.queued = turn

    def step(self, now):
        turn = self.queued or self.direction
        self.queued = None
        result = self.engine.snake_tick(self.handle, *turn)
        self.deadline = now + self.period
        if result == 1:
            self.state = "lost"
            return
        self.direction = turn
        self.previous, old_apples = self.body, self.apples
        self.body, self.apples = self.snapshot()
        self.moved = now
        for apple in self.apples - old_apples:
            self.birth[apple] = now
        for apple in old_apples - self.apples:
            del self.birth[apple]
            self.bursts.append((apple, now))
        if result == 2:
            self.state = "won"

    def draw(self, now):
        cv = self.canvas
        width, height = cv.winfo_width(), cv.winfo_height()
        cv.delete("all")
        if width < 100:
            return
        area = min(width - 44, height - 132)
        tile = area / self.side
        left, top = (width - area) / 2, 80
        skin, light, shadow = "#78c557", "#a9e475", "#234931"

        def point(x, y):
            return left + (x + .5) * tile, top + (y + .5) * tile

        def oval(x, y, rx, ry, fill):
            cv.create_oval(x - rx * tile, y - ry * tile, x + rx * tile,
                           y + ry * tile, fill=fill, outline="")

        cv.create_text(left, 31, text="Orchard Snake", anchor="w", fill="#f3f5d9",
                       font=("DejaVu Sans", 21, "bold"))
        cv.create_text(left, 57, anchor="w", fill="#bad3ae", font=("DejaVu Sans", 10),
                       text=f"{self.side} × {self.side}  •  {self.difficulty.title()}")
        cv.create_text(left + area, 57, anchor="e", fill="#ecf1ce",
                       font=("DejaVu Sans", 10, "bold"),
                       text=f"Length {len(self.body)} / {self.side ** 2}")
        cv.create_rectangle(left - 4, top - 4, left + area + 4, top + area + 4,
                            fill="#729257", outline="")
        for y in range(self.side):
            for x in range(self.side):
                px, py = left + x * tile, top + y * tile
                grass = "#38563a" if (x + y) % 2 else "#3d5d3d"
                cv.create_rectangle(px, py, px + tile + .5, py + tile + .5,
                                    fill=grass, outline="")
                if (x * 7 + y * 11) % 13 == 0:
                    cv.create_line(px + tile * .18, py + tile * .76,
                                   px + tile * .24, py + tile * .64,
                                   px + tile * .31, py + tile * .76, fill="#628454")

        for ax, ay in self.apples:
            x, y = point(ax, ay)
            scale = min(1.0, .35 + (now - self.birth[(ax, ay)]) * 5)
            oval(x, y + .30 * tile, .24, .08, "#29422e")
            y += math.sin(6 * now + ax + ay) * .055 * tile
            oval(x - .11 * tile * scale, y, .20 * scale, .24 * scale, "#ff665a")
            oval(x + .10 * tile * scale, y, .21 * scale, .24 * scale, "#e94846")
            oval(x - .15 * tile * scale, y - .08 * tile * scale,
                 .047 * scale, .07 * scale, "#ffd4a7")
            cv.create_line(x, y - .17 * tile * scale, x + .036 * tile * scale,
                           y - .36 * tile * scale, fill="#774c30", width=max(1, tile * .06))
            oval(x + .13 * tile * scale, y - .29 * tile * scale,
                 .13 * scale, .06 * scale, "#a9e475")

        phase = min(1, (now - self.moved) / self.period)
        points = []
        for i, (x, y) in enumerate(self.body):
            old_x, old_y = self.previous[min(i, len(self.previous) - 1)]
            points.append(point(old_x + (x - old_x) * phase, old_y + (y - old_y) * phase))
        # Connect centers so corners stay joined during interpolation.
        if len(points) > 1:
            cv.create_line(*[coord for pair in points for coord in pair],
                           fill=shadow, width=tile * .76, capstyle="round", joinstyle="round")
            cv.create_line(*[coord for pair in points for coord in pair],
                           fill=skin, width=tile * .64, capstyle="round", joinstyle="round")
            for x, y in points[1:]:
                oval(x, y, .105, .078, light)

        x, y = points[0]
        oval(x, y + .035 * tile, .44, .44, shadow)
        oval(x, y, .40, .40, light)
        dx, dy = self.direction
        # The eyes sit on opposite sides of the forward-facing snout.
        for sign in (-1, 1):
            ex = x + (dx * .11 - dy * sign * .18) * tile
            ey = y + (dy * .11 + dx * sign * .18) * tile
            blink = .025 if now % 3.8 > 3.68 else .11
            oval(ex, ey, .105, blink, "#fff8db")
            if blink > .05:
                oval(ex + dx * .028 * tile, ey + dy * .028 * tile, .053, .059, "#172b24")
        oval(x + dx * .30 * tile, y + dy * .30 * tile, .061, .044, "#54883e")

        self.bursts = [(cell, start) for cell, start in self.bursts if now - start < .34]
        for (bx, by), start in self.bursts:
            x, y = point(bx, by)
            progress = (now - start) / .34
            for i in range(7):
                angle = i * math.tau / 7
                distance = (.15 + progress * .65) * tile
                radius = .075 * (1 - progress)
                oval(x + math.cos(angle) * distance, y + math.sin(angle) * distance,
                     radius, radius, "#ffd485" if i % 2 else "#ff8e72")

        cv.create_text(width / 2, top + area + 26, fill="#bad3ae",
                       text="Arrows / WASD to steer  •  R to restart  •  Q to quit",
                       font=("DejaVu Sans", 9))
        if self.state in ("ready", "lost", "won"):
            title, hint = {
                "ready": ("Ready to grow?", "Press an arrow key or WASD to start"),
                "lost": ("Game over", "Press R to play again"),
                "won": ("Orchard full!", "You filled every cell. Press R to play again"),
            }[self.state]
            center = top + area * .70
            panel = min(350, area - 20)
            cv.create_rectangle(width / 2 - panel / 2, center - 33,
                                width / 2 + panel / 2, center + 33,
                                fill="#192d24", outline="#92b970", width=2)
            cv.create_text(width / 2, center - 10, text=title, fill="#f8efcc",
                           font=("DejaVu Sans", 16, "bold"))
            cv.create_text(width / 2, center + 14, text=hint, fill="#c6d9ac",
                           font=("DejaVu Sans", 9))

    def frame(self):
        now = time.monotonic()
        if self.state == "playing" and now >= self.deadline:
            self.step(now)
        self.draw(now)
        self.root.after(16, self.frame)

    def close(self):
        self.root.destroy()


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("board_side", nargs="?", type=int, help="positional board side")
    parser.add_argument("-s", "--size", type=int, help="board side, 4–30 (default 12)")
    parser.add_argument("-d", "--difficulty", choices=SPEEDS, default="medium")
    parser.add_argument("-a", "--apples", type=int, default=1, help="maximum apples (default 1)")
    args = parser.parse_args()
    if args.board_side is not None and args.size is not None:
        parser.error("specify board size once")
    side = args.size if args.size is not None else args.board_side
    if side is None:
        side = 12
    if not 4 <= side <= 30:
        parser.error("board side must be from 4 to 30")
    if not 1 <= args.apples < side ** 2:
        parser.error(f"apple limit must be from 1 to {side ** 2 - 1} for a {side}×{side} board")
    with tempfile.TemporaryDirectory(prefix="orchard-snake-") as directory:
        try:
            engine = load_game(directory)
            root = tk.Tk()
        except (OSError, subprocess.CalledProcessError, tk.TclError) as error:
            parser.exit(1, f"Could not start the graphical game: {error}\n")
        window = Orchard(root, engine, side, args.difficulty, args.apples)
        try:
            root.mainloop()
        finally:
            engine.snake_destroy(window.handle)


if __name__ == "__main__":
    main()
