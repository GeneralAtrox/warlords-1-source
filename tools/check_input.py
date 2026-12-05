"""Scripted keyboard and mouse input, and waits for input, for tools/check_function.py.

Setup `input=EVENTS` (comma-separated, no spaces) answers INT 16h, INT 33h and DOS console input (INT 21h 01h, 06h-08h,
0Bh, 0Ch) on both sides from one script, its events taken in order:
  key(0x011b)    a keystroke (AH scan code, AL character) goes in the keyboard buffer; the next event waits until it is read
  mouse(X,Y,B)   the mouse moves to X,Y with buttons B held (1 left, 2 right, 4 middle); the next event waits for one
                 mouse status poll (INT 33h 3, 5 or 6)
  idle(N)        N input polls see nothing new
INT 16h: 00h/10h read (no key left: waits for input), 01h/11h status (ZF=1: none, else AX the key), 02h/12h shift
flags 0, 05h stores CX. INT 33h: 0 reset (AX=FFFFh, BX=2 buttons), 3 status (BX buttons, CX X, DX Y), 4 set position,
5/6 button BX's press/release count and last position since the last call; others change nothing. INT 21h: 0Bh AL=FFh
when a key waits, 01h/07h/08h read (an extended key gives 0, then its scan code; none left: waits), 06h DL=FFh read
(ZF=1: none), 0Ch flushes the buffer, then runs AL's function. A spec's own int:16.AH, int:33.AH or int:21.AH wins.

Waits for input. Every input poll (INT 16h 00h/01h/10h/11h, INT 33h 3/5/6, the INT 21h reads above), scripted or
declared with regs(), is counted per side. A side waits for input when it reads a key with none left, polls more than
`polls=N` times (default 2000) after its script ended (or in all, without a script), or stops at the instruction or time
limit after at least 20 polls. The verdict names the poll: `waits for input at SSSS:OOOO (INT 16h AH=01h poll, ...)`;
the original waiting makes the row uncheckable (exit code 2), the rebuilt side waiting after the original returned is a
difference (check_limits.py ends the run there, since native C cannot be stopped from inside).
"""
from check_values import SpecError

POLLS = 2000
CONSOLE = (0x01, 0x06, 0x07, 0x08, 0x0B, 0x0C)  # The INT 21h console input services the script answers.


def items(body):
    """Split a comma list at depth 0."""
    out, depth, at = [], 0, 0
    for i, ch in enumerate(body + ","):
        depth += (ch == "(") - (ch == ")")
        if ch == "," and depth == 0:
            out.append(body[at:i].strip())
            at = i + 1
    return [a for a in out if a]


def poll_kind(number, side):
    """'INT 16h AH=01h' when this interrupt is an input poll, else None."""
    ah = side.get("ah")
    if number == 0x16 and ah in (0x00, 0x01, 0x10, 0x11):
        return f"INT 16h AH={ah:02x}h"
    if number == 0x33 and side.get("ax") in (3, 5, 6):
        return f"INT 33h AX={side.get('ax')}"
    if number == 0x21 and (ah in (0x01, 0x07, 0x08, 0x0B, 0x0C) or ah == 0x06 and side.get("dl") == 0xFF):
        return f"INT 21h AH={ah:02x}h"
    return None


def place(side):
    """SSSS:OOOO (Ghidra) of the interrupt the original code just ran, or the rebuilt C."""
    if side.cpu is None:
        return "the rebuilt C (w1_interrupt)"
    from unicorn.x86_const import UC_X86_REG_CS, UC_X86_REG_IP
    cs, ip = side.cpu.reg_read(UC_X86_REG_CS), side.cpu.reg_read(UC_X86_REG_IP)
    return f"{cs + 0x1000:04x}:{(ip - 2) & 0xFFFF:04x}"


class Script:
    """One side's keyboard buffer and mouse, fed by the spec's events."""

    def __init__(self, text):
        self.events = []
        for item in items(text):
            name, _, body = item.partition("(")
            try:
                values = [int(v, 0) for v in body.rstrip(")").split(",") if v.strip()]
            except ValueError:
                raise SpecError(f"input: cannot read '{item}'")
            if (name, len(values)) not in (("key", 1), ("mouse", 3), ("idle", 1)) or not item.endswith(")"):
                raise SpecError(f"input: '{item}' is not key(K), mouse(X,Y,B) or idle(N)")
            self.events.append((name, values))
        self.reset()

    def reset(self):
        self.at, self.keys, self.scan, self.wait = 0, [], None, None
        self.x = self.y = self.buttons = 0
        self.counts = {}  # (press or release, button) -> [count, x, y]
        self.advance()

    def ended(self):
        return self.at >= len(self.events) and self.wait is None

    def advance(self):
        while True:
            if self.wait == "key" and (self.keys or self.scan is not None):
                return
            if self.wait == "mouse" or isinstance(self.wait, int) and self.wait > 0:
                return
            self.wait = None
            if self.at >= len(self.events):
                return
            name, values = self.events[self.at]
            self.at += 1
            if name == "key":
                self.keys.append(values[0] & 0xFFFF)
                self.wait = "key"
            elif name == "idle":
                self.wait = values[0]
            else:
                x, y, buttons = values
                for bit in range(3):
                    was, now = self.buttons >> bit & 1, buttons >> bit & 1
                    if was != now:
                        cell = self.counts.setdefault(("press" if now else "release", bit), [0, 0, 0])
                        cell[:] = [cell[0] + 1, x, y]
                self.x, self.y, self.buttons, self.wait = x & 0xFFFF, y & 0xFFFF, buttons, "mouse"

    def polled(self, mouse):
        if isinstance(self.wait, int):
            self.wait -= 1
        elif self.wait == "mouse" and mouse:
            self.wait = 0
        self.advance()

    def char(self):
        """The next DOS character: an extended key gives 0 first, then its scan code; None when none is left."""
        if self.scan is not None:
            scan, self.scan = self.scan, None
            return scan
        if not self.keys:
            return None
        key = self.keys.pop(0)
        if key & 0xFF in (0, 0xE0):
            self.scan = key >> 8
            return 0
        return key & 0xFF

    def service(self, side, number, ah):
        """Answer one scripted interrupt; 'read' when the function reads a key and none is left."""
        mouse, blocked = False, None
        if number == 0x16:
            if ah in (0x00, 0x10):
                blocked = None if self.keys else "read"
                if self.keys:
                    side.set("ax", self.keys.pop(0))
            elif ah in (0x01, 0x11):
                side.set("zf", int(not self.keys))
                if self.keys:
                    side.set("ax", self.keys[0])
            elif ah in (0x02, 0x12):
                side.set("ax", 0) if ah == 0x12 else side.set("al", 0)
            elif ah == 0x05:
                self.keys.append(side.get("cx"))
                side.set("al", 0)
        elif number == 0x33:
            ax = side.get("ax")
            mouse = ax in (3, 5, 6)
            if ax == 0:
                side.set("ax", 0xFFFF)
                side.set("bx", 2)
            elif ax == 3:
                for reg, value in (("bx", self.buttons), ("cx", self.x), ("dx", self.y)):
                    side.set(reg, value)
            elif ax == 4:
                self.x, self.y = side.get("cx"), side.get("dx")
            elif ax in (5, 6):
                cell = self.counts.pop(("press" if ax == 5 else "release", side.get("bx") & 3), [0, self.x, self.y])
                for reg, value in zip(("ax", "bx", "cx", "dx"), [self.buttons] + cell):
                    side.set(reg, value)
        else:
            if ah == 0x0C:
                self.keys, self.scan = [], None
                ah = side.get("al")
            if ah == 0x0B:
                side.set("al", 0xFF if self.keys or self.scan is not None else 0)
            elif ah in (0x01, 0x07, 0x08) or ah == 0x06 and side.get("dl") == 0xFF:
                char = self.char()
                if ah == 0x06:
                    side.set("zf", int(char is None))
                    side.set("al", char or 0)
                elif char is None:
                    blocked = "read"
                else:
                    side.set("al", char)
        self.polled(mouse)
        return blocked
