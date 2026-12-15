"""Open the actual Windows game window and check painting and navigation."""
import argparse
import ctypes as ct
from contextlib import contextmanager
from ctypes import wintypes
from pathlib import Path
import os
import subprocess
import time

from PIL import Image
import win32con
import win32gui
import win32process
import win32ui


def capture(window):
    _, _, width, height = win32gui.GetClientRect(window)
    handle = win32gui.GetDC(window)
    screen = win32ui.CreateDCFromHandle(handle)
    target = screen.CreateCompatibleDC()
    bitmap = win32ui.CreateBitmap()
    bitmap.CreateCompatibleBitmap(screen, width, height)
    previous = target.SelectObject(bitmap)
    try:
        print_window = ct.windll.user32.PrintWindow
        print_window.argtypes = [wintypes.HWND, wintypes.HDC, wintypes.UINT]
        if not print_window(window, target.GetSafeHdc(), 1):  # PW_CLIENTONLY
            raise OSError("Could not capture the game client")
        return Image.frombytes("RGB", (width, height), bitmap.GetBitmapBits(True), "raw", "BGRX", 0, 1)
    finally:
        target.SelectObject(previous)
        target.DeleteDC()
        win32gui.DeleteObject(bitmap.GetHandle())
        win32gui.ReleaseDC(window, handle)


@contextmanager
def game_window(args, *, cwd=None, stdin=None):
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = win32con.SW_HIDE
    # These checks compare the 640x200 screen, so the window shows it unchanged.
    proc = subprocess.Popen(args, cwd=cwd, stdin=stdin, startupinfo=startup,
                            env=dict(os.environ, W1_UI_MODE="original"),
                            creationflags=subprocess.CREATE_NO_WINDOW, stderr=subprocess.PIPE)
    windows = []

    def inspect(window, _):
        if win32process.GetWindowThreadProcessId(window)[1] == proc.pid and win32gui.GetClassName(window) == "Warlords1Board":
            windows.append(window)
        return True

    try:
        for _ in range(100):
            win32gui.EnumWindows(inspect, None)
            if windows or proc.poll() is not None:
                break
            time.sleep(0.05)
        if not windows:
            raise RuntimeError(proc.stderr.read().decode() if proc.poll() is not None else "Game window did not open")
        window = windows[0]
        win32gui.SetWindowPos(window, 0, -16000, -16000, 0, 0, win32con.SWP_NOSIZE |
                             win32con.SWP_NOACTIVATE | win32con.SWP_NOZORDER | win32con.SWP_SHOWWINDOW)
        win32gui.UpdateWindow(window)
        yield window, proc
    finally:
        if proc.poll() is None:
            proc.terminate()
            proc.wait()
        proc.stderr.close()


def pointer(window, message, buttons, x, y):
    _, _, width, height = win32gui.GetClientRect(window)
    w, h = min(width, height * 4 // 3), min(height, width * 3 // 4)
    # Round up to a display coordinate inside the requested source pixel.
    x = (width-w)//2 + (x*w+639)//640
    y = (height-h)//2 + (y*h+199)//200
    win32gui.SendMessage(window, message, buttons, x | y << 16)


def click(window, x, y):
    pointer(window, win32con.WM_LBUTTONDOWN, 1, x, y)


def check(game, tables, pictures, save, screenshot=None, order_output=None):
    args = [game, tables, pictures, save]
    if order_output:
        args.append(order_output)
    with game_window(args) as (window, proc):
        win32gui.SendMessage(window, win32con.WM_CHAR, ord("c"), 0)
        start = capture(window)
        if screenshot:
            start.save(screenshot)
        color_count = len(start.getcolors(1024) or [])
        assert color_count >= 10, (start.size, color_count)
        win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_RIGHT, 0)
        assert capture(window).tobytes() != start.tobytes()
        win32gui.SendMessage(window, win32con.WM_CHAR, ord("c"), 0)
        assert capture(window).tobytes() == start.tobytes()
        click(window, 415, 12)
        assert capture(window).tobytes() != start.tobytes()
        if order_output:
            # Each first-turn fixture has a hero on its capital, at tile (4,4) in the viewport.
            win32gui.SendMessage(window, win32con.WM_CHAR, ord("c"), 0)
            click(window, 188, 95)
            selected = capture(window).tobytes()
            assert selected != start.tobytes(), "Selection did not appear on the capital"
            win32gui.SendMessage(window, win32con.WM_TIMER, 1, 0)
            assert capture(window).tobytes() != selected, "Selected army did not animate"
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_RIGHT, 0)
        win32gui.PostMessage(window, win32con.WM_KEYDOWN, win32con.VK_ESCAPE, 0)
        assert proc.wait(timeout=10) == 0
        print("Saved game opened, board painted, arrow keys, capital and minimap click worked, game exited")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for field in ("game", "tables", "pictures", "save"):
        parser.add_argument(field, type=Path)
    parser.add_argument("--screenshot", type=Path)
    args = parser.parse_args()
    check(args.game.resolve(), args.tables.resolve(), args.pictures.resolve(), args.save.resolve(), args.screenshot)
