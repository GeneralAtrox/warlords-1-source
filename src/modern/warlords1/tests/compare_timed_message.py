"""Replay the original timed-message and event-wait routines with controlled graphics, input and clock."""
import argparse
import ctypes as ct
from pathlib import Path

from keystone import Ks, KS_ARCH_X86, KS_MODE_16

from compare_dos import EDITIONS
from compare_gameplay import Trace, words


def compare(research, dosbox, edition, library=None):
    demo = edition == "demo-1.02"
    if demo:
        message, wait = (0xfb6,0x51de), (0,0xacf0)
        measure, color, clear, draw = [(0xfb6,ip) for ip in (0xeff6,0xe386,0x6b48,0xee4e)]
        clock, idle, poll = (0x1fac,0x7f2e), (0xfb6,0xe790), (0xfb6,0xda24)
        ink = 0x1ce0
    else:
        message, wait = (0x19b2,0xa6a), (0xc65,0x1bf)
        measure, color, clear, draw = (0x2587,0x2e0), (0x24b7,0x370), (0x1d3c,0), (0x2587,0x138)
        clock, idle, poll = (0x29e5,0x2ef2), (0x252b,0x3a), (0x2457,0xe)
        ink = 0x25e6
    trace = Trace()
    asm = Ks(KS_ARCH_X86,KS_MODE_16)

    def service(entry, body):
        code = bytes(asm.asm("push bp; mov bp,sp; " + body + "; pop bp; .byte 0xcb")[0])
        trace.command(1,*entry,len(code),code)

    # Test-only DGROUP words at 1200h hold the supplied services' inputs and call log.
    service(measure, "mov bx,[bp+8]; mov ax,[0x1200]; mov ss:[bx],ax; "
            "mov bx,[bp+10]; mov word ptr ss:[bx],9; inc word ptr [0x1210]")
    service(color, "mov ax,[bp+6]; mov [0x1212],ax")
    service(clear, "inc word ptr [0x1214]")
    service(draw, "mov ax,[bp+6]; mov [0x1216],ax; mov ax,[bp+8]; mov [0x1218],ax; "
            "mov ax,[bp+10]; mov [0x121a],ax")
    service(idle, "inc word ptr [0x121c]")
    service(poll, "inc word ptr [0x121e]; mov ax,[0x121e]; cmp ax,[0x1202]; "
            "mov ax,0; jne no_event; inc ax; no_event: mov bx,[bp+10]; mov ss:[bx],ax")
    service(clock, "mov bx,[bp+8]; mov ax,[0x1204]; mov ss:[bx],ax; mov ax,[0x1206]; "
            "mov ss:[bx+2],ax; mov ax,[0x1208]; cwd; add [0x1204],ax; adc [0x1206],dx; "
            "inc word ptr [0x1220]")

    # (duration, clock increment, first event, polls, clock reads, idle calls)
    timings = [(0,1,0,0,1,0),(-1,1,0,0,1,0),(4,1,0,4,5,4),(4,1,1,1,1,1),
               (4,1,3,3,3,3),(6,4,0,2,3,2),(4,-1,0,1,2,2)]
    for routine in (wait,message):
        for width in (0,21,62) if routine == message else (0,):
            for duration, step, event, polls, reads, idles in timings:
                if library and routine == wait:
                    polls_seen = reads_seen = 0
                    @ct.CFUNCTYPE(ct.c_uint32)
                    def read_ticks():
                        nonlocal reads_seen
                        stamp = (0x1fffe + reads_seen*step) & 0xffffffff
                        reads_seen += 1
                        return stamp
                    @ct.CFUNCTYPE(ct.c_int,ct.c_void_p)
                    def poll_input(_):
                        nonlocal polls_seen
                        polls_seen += 1
                        return int(polls_seen == event)
                    library.w1_wait_for_input_or_timeout(duration,read_ticks,poll_input,None)
                    assert (polls_seen,reads_seen) == (polls,reads)
                trace.group = f"{edition} {routine} width={width} duration={duration} step={step} event={event}"
                text = 0x1240 if width else 0
                trace.write(0x1200,words([width,event,0xfffe,1,step]))
                trace.write(0x1210,bytes(18))
                trace.write(ink,words([13]))
                trace.write(0x1240,b"Battle\0")
                args = [text,duration] if routine == message else [duration]
                trace.command(10,*routine,len(args)*2,words(args))
                expected = [1,13,1,320-width//2,178,text] if text else [0]*6
                trace.expect(0x1210,words([*expected,idles,polls,reads]))
    trace.execute(dosbox,research,edition)
    print(f"{edition}: {len(trace.checks)} original timed-message and input-wait cases matched")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("research",type=Path)
    parser.add_argument("dosbox",type=Path)
    parser.add_argument("--library",type=Path,help="Compare the compiled input wait with the same clock and events.")
    args = parser.parse_args()
    lib = ct.CDLL(str(args.library.resolve())) if args.library else None
    for version in EDITIONS:
        compare(args.research.resolve(),args.dosbox.resolve(),version,lib)
