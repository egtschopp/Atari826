#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Optional host keyboard frontend. The C process owns all guest state."""
import argparse
import pathlib
import queue
import subprocess
import threading
import time

KEYS = {"Up": 1, "Down": 2, "Left": 4, "Right": 8, "space": 16}
FRAME_SIZE = 320 * 200 * 3
PPM_HEADER = b"P6\n320 200\n255\n"


def contact_mask(held):
    return sum(KEYS[key] for key in held if key in KEYS)


def read_frame(stream):
    # Buffered pipe read can return short at EOF; never display partial pixels.
    frame = stream.read(FRAME_SIZE)
    if len(frame) != FRAME_SIZE:
        raise EOFError("incomplete emulator frame")
    return frame


def main():
    parser = argparse.ArgumentParser(description="Atari 826 — arrow keys and Space")
    parser.add_argument("ram_image")
    parser.add_argument("--frames", type=int, default=3600, choices=range(1, 3601),
                        metavar="1..3600")
    parser.add_argument("--emulator", type=pathlib.Path,
                        default=pathlib.Path(__file__).resolve().parents[1] / "build/atari826-headless")
    parser.add_argument("--exit-on-finish", action="store_true", help="close when the bounded run ends")
    args = parser.parse_args()
    import tkinter as tk

    root = tk.Tk()
    root.title("Atari 826 | RAINBOW")
    root.configure(background="#111111")
    picture = tk.Label(root, bg="#000000", borderwidth=0, width=640, height=400)
    # PhotoImage makes label width/height pixel units rather than text units.
    black = tk.PhotoImage(width=640, height=400)
    picture.configure(image=black)
    picture.pack()
    status = tk.Label(root, text="Arrow keys: steer  ·  Space: fire contact  ·  Esc: quit",
                      fg="#eeeeee", bg="#111111", pady=8)
    status.pack(fill="x")
    held = set()
    lock = threading.Lock()
    frames = queue.Queue(maxsize=1)
    stopped = threading.Event()
    result = queue.SimpleQueue()
    displayed = False
    final_rc = 0
    try:
        proc = subprocess.Popen([str(args.emulator), args.ram_image, str(args.frames),
                                 "0", "--joystick"],
                                stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    except OSError as exc:
        root.destroy()
        parser.exit(2, f"Cannot start emulator: {exc}\n")

    def key(event, down):
        if event.keysym in KEYS:
            with lock:
                if down:
                    held.add(event.keysym)
                else:
                    held.discard(event.keysym)
            return "break"
        return None

    def release_all(_event):
        with lock:
            held.clear()

    def worker():
        try:
            deadline = time.monotonic()
            for _ in range(args.frames):
                if stopped.is_set():
                    break
                with lock:
                    mask = contact_mask(held)
                proc.stdin.write(bytes([mask]))
                proc.stdin.flush()
                frame = read_frame(proc.stdout)
                try:
                    frames.put_nowait(frame)
                except queue.Full:
                    try:
                        frames.get_nowait()
                    except queue.Empty:
                        pass
                    frames.put_nowait(frame)
                # Host pacing only; virtual time is never derived from this.
                deadline += 0.0166632
                delay = deadline - time.monotonic()
                if delay > 0:
                    stopped.wait(delay)
                else:
                    deadline = time.monotonic()
            proc.stdin.close()
            rc = proc.wait()
            result.put((rc, "Demo finished" if rc == 0 else f"Emulator exited ({rc})"))
        except (OSError, EOFError) as exc:
            if not stopped.is_set():
                result.put((1, f"Emulator stopped: {exc}"))
            if proc.poll() is None:
                proc.terminate()
            proc.wait()
        finally:
            proc.stdout.close()
            if not proc.stdin.closed:
                proc.stdin.close()

    def refresh():
        nonlocal displayed, final_rc
        try:
            data = frames.get_nowait()
            photo = tk.PhotoImage(data=PPM_HEADER + data, format="PPM").zoom(2, 2)
            picture.configure(image=photo)
            picture.image = photo
            displayed = True
        except queue.Empty:
            pass
        try:
            rc, message = result.get_nowait()
            status.configure(text=message)
            final_rc = 1 if rc or not displayed else 0
            if args.exit_on_finish:
                close()
                return
        except queue.Empty:
            pass
        if not stopped.is_set():
            root.after(10, refresh)

    def close(_event=None):
        stopped.set()
        if proc.poll() is None:
            proc.terminate()
        root.destroy()

    root.bind("<KeyPress>", lambda e: key(e, True))
    root.bind("<KeyRelease>", lambda e: key(e, False))
    root.bind("<FocusOut>", release_all)
    root.bind("<Escape>", close)
    root.protocol("WM_DELETE_WINDOW", close)
    root.focus_set()
    thread = threading.Thread(target=worker, daemon=True)
    thread.start()
    root.after(10, refresh)
    root.mainloop()
    stopped.set()
    if proc.poll() is None:
        proc.terminate()
    thread.join(timeout=2)
    if proc.poll() is None:
        proc.kill()
        proc.wait()
    return final_rc


if __name__ == "__main__":
    raise SystemExit(main())
