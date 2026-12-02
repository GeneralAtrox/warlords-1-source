"""Open the actual Windows game window and check painting and navigation."""
import argparse
import ctypes as ct
from ctypes import wintypes
from pathlib import Path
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


def check(game, tables, pictures, save, screenshot=None, order_output=None):
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = win32con.SW_HIDE
    args = [game, tables, pictures, save]
    if order_output:
        args.append(order_output)
    proc = subprocess.Popen(args, startupinfo=startup,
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
        win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_HOME, 0)
        start = capture(window)
        if screenshot:
            start.save(screenshot)
        color_count = len(start.getcolors(1024) or [])
        assert color_count >= 10, (start.size, color_count)
        win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_RIGHT, 0)
        assert capture(window).tobytes() != start.tobytes()
        win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_HOME, 0)
        assert capture(window).tobytes() == start.tobytes()
        width, height = start.size
        left = (width - min(width, height * 4 // 3)) // 2
        top = (height - min(height, width * 3 // 4)) // 2
        click_x = left + 415 * (width - 2 * left) // 640
        click_y = top + 12 * (height - 2 * top) // 200
        win32gui.SendMessage(window, win32con.WM_LBUTTONDOWN, 1, click_x | click_y << 16)
        assert capture(window).tobytes() != start.tobytes()
        if order_output:
            # Each first-turn fixture has a hero on its capital, at tile (4,4) in the viewport.
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_HOME, 0)
            click_x = left + 188 * (width - 2 * left) // 640
            click_y = top + 95 * (height - 2 * top) // 200
            win32gui.SendMessage(window, win32con.WM_LBUTTONDOWN, 1, click_x | click_y << 16)
            selected = capture(window).tobytes()
            assert selected != start.tobytes(), "Selection did not appear on the capital"
            win32gui.SendMessage(window, win32con.WM_TIMER, 1, 0)
            assert capture(window).tobytes() != selected, "Selected army did not animate"
            win32gui.SendMessage(window, win32con.WM_KEYDOWN, win32con.VK_RIGHT, 0)
        win32gui.PostMessage(window, win32con.WM_KEYDOWN, win32con.VK_ESCAPE, 0)
        assert proc.wait(timeout=10) == 0
        print("Saved game opened, board painted, arrow keys, Home and minimap click worked, game exited")
    finally:
        if proc.poll() is None:
            proc.terminate()
            proc.wait()
        proc.stderr.close()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for field in ("game", "tables", "pictures", "save"):
        parser.add_argument(field, type=Path)
    parser.add_argument("--screenshot", type=Path)
    args = parser.parse_args()
    check(args.game.resolve(), args.tables.resolve(), args.pictures.resolve(), args.save.resolve(), args.screenshot)
