"""The pinned Unicorn ABI is required on both profiles."""
import ctypes as ct

from unicorn import UcError
from unicorn.unicorn_py3.unicorn import uclib as UCLIB

for entry in ("uc_mem_read", "uc_mem_write", "uc_reg_write_batch", "uc_reg_read_batch"):
    if not callable(getattr(UCLIB, entry)):
        raise ImportError(f"Unicorn failed to bind {entry}")


def checked(code):
    if code:
        raise UcError(code)


class Registers:
    """Unicorn's batch register calls on fixed ctypes arrays. The binding's reg_read/reg_write and mem_write cost
    about 5 us each in Python; a check of a function that makes tens of thousands of original-callee calls per
    case spent most of its time there (w2c_redrawWholeMiniMap: 87,360 calls of 11-35 instructions per case)."""

    def __init__(self, cpu, ids):
        self.uch, self.ids = cpu._uch, (ct.c_int * len(ids))(*ids)
        self.values = [ct.c_uint64() for _ in ids]
        self.pointers = (ct.c_void_p * len(ids))(*[ct.addressof(v) for v in self.values])

    def write(self, values):
        for cell, value in zip(self.values, values):
            cell.value = value
        checked(UCLIB.uc_reg_write_batch(self.uch, self.ids, self.pointers, len(self.values)))

    def read(self):
        checked(UCLIB.uc_reg_read_batch(self.uch, self.ids, self.pointers, len(self.values)))
        return [cell.value for cell in self.values]
