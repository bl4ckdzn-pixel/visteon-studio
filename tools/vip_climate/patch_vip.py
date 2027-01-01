#!/usr/bin/env python3
"""Adapt a copy of the 5532 LS vipImage.bin so the radio receives the climate frames.

The stock CAN module drops the frames of the climate unit in a software table.
The copy passes five of them, unchanged, to Linux on the existing telemetry
channel (IPCL 0C/08, VMF 198/0), with the message type 0x43. Nothing is sent to
the car. See README.md. This tool writes a file and never talks to a radio.
"""
import argparse, hashlib, struct, sys
from pathlib import Path

STOCK = "a54a6bba1c2105ce647b39e6c13f883bd90e7923a727000d60b94b764483692d"
IDS = (0x3E1, 0x3E3, 0x5E1, 0x5E3, 0x6DB)   # position = frame number in the message
TYPE = 0x43
CODE = 0x68000          # zeros in the stock application area
RAM = 0xFEE07000        # cleared at power-up, referenced nowhere in the stock image
SLOTS = 16
RX_HOOK, RX_BACK, RX_MISS = 0x29806, 0x2980A, 0x29866
TX_HOOK, TX_STOCK, SEND = 0x2F234, 0x30A60, 0x2F7C4
SP, TP, LP = 3, 5, 31


class Asm:
    """The few RH850 instructions used here."""
    def __init__(self, base):
        self.base, self.data, self.labels, self.fix = base, bytearray(), {}, []

    def pc(self): return self.base + len(self.data)
    def h(self, *words):
        for w in words: self.data += struct.pack("<H", w & 0xFFFF)
    def label(self, name): self.labels[name] = self.pc()

    def rr(self, op, r1, r2): self.h(r2 << 11 | op << 5 | r1)
    def mov(self, r1, r2): self.rr(0, r1, r2)
    def zxb(self, r): self.h(4 << 5 | r)
    def sub(self, r1, r2): self.rr(0x0D, r1, r2)
    def add(self, r1, r2): self.rr(0x0E, r1, r2)
    def cmp(self, r1, r2): self.rr(0x0F, r1, r2)
    def imm5(self, op, v, r2):
        assert -16 <= v <= 15 or op == 0x14 and 0 <= v < 32
        self.h(r2 << 11 | op << 5 | v & 31)
    def movi(self, v, r): self.imm5(0x10, v, r)
    def addi5(self, v, r): self.imm5(0x12, v, r)
    def cmpi(self, v, r): self.imm5(0x13, v, r)
    def shr(self, v, r): self.imm5(0x14, v, r)
    def mov32(self, v, r): self.h(0x31 << 5 | r, v, v >> 16)
    def i16(self, op, v, r1, r2): self.h(r2 << 11 | op << 5 | r1, v)
    def movea(self, v, r1, r2): self.i16(0x31, v, r1, r2)
    def movhi(self, v, r1, r2): self.i16(0x32, v, r1, r2)
    def andi(self, v, r1, r2): self.i16(0x36, v, r1, r2)
    def mulhi(self, v, r1, r2): self.i16(0x37, v, r1, r2)
    def ldbu(self, d, r1, r2): self.h(r2 << 11 | (0x3C | d & 1) << 5 | r1, d & 0xFFFE | 1)
    def ldhu(self, d, r1, r2): self.i16(0x3F, d | 1, r1, r2)
    def ldw(self, d, r1, r2): self.i16(0x39, d | 1, r1, r2)
    def stb(self, r2, d, r1): self.i16(0x3A, d, r1, r2)
    def stw(self, r2, d, r1): self.i16(0x3B, d | 1, r1, r2)
    def enter(self, size): self.h(0x780 | size // 4 << 1, 0x21)      # push lp, reserve
    def leave(self, size): self.h(0x640 | size // 4 << 1, 0x3F)      # pop lp, return
    def jump(self, target, link=0): self.h(*far(self.pc(), target, link))
    def br(self, cond, name):
        self.fix.append((len(self.data), "bv bl bz bnh bn br blt ble bnv bnl bnz bh bp bsa bge bgt".split().index(cond), name))
        self.h(0)
    def done(self):
        for at, cond, name in self.fix:
            d = self.labels[name] - (self.base + at)
            assert -256 <= d <= 254 and not d & 1
            struct.pack_into("<H", self.data, at, (d >> 4 & 31) << 11 | 0x580 | (d >> 1 & 7) << 4 | cond)
        return bytes(self.data)


def far(here, target, link=0):
    d = target - here
    assert -1 << 21 <= d < 1 << 21 and not d & 1
    return link << 11 | 0x780 | d >> 16 & 63, d & 0xFFFF


def build():
    a = Asm(CODE)
    table = CODE
    a.h(*IDS, 0)
    # Receive: the stock search is at its next probe. Registers r2 (CAN ID) and
    # tp (probes left) are live, r6..r13 are scratch at the exit of the search.
    a.label("rx")
    a.andi(0xFFFF, TP, 0)                       # the instruction replaced by the hook
    a.br("bz", "miss")
    a.jump(RX_BACK)                             # flags kept: the stock branch falls through
    a.label("miss")
    a.mov32(table, 6); a.movi(0, 7)
    a.label("next")
    a.ldhu(0, 6, 8); a.cmp(8, 2); a.br("bz", "found")
    a.addi5(2, 6); a.addi5(1, 7); a.cmpi(len(IDS), 7); a.br("blt", "next")
    a.label("drop")
    a.jump(RX_MISS)
    a.label("found")
    a.mov32(RAM, 9); a.ldbu(0, 9, 10); a.ldbu(1, 9, 11)
    a.mov(10, 12); a.sub(11, 12); a.zxb(12)
    a.movea(SLOTS, 0, 13); a.cmp(13, 12); a.br("bnl", "drop")       # full: lose the new frame
    a.andi(SLOTS - 1, 10, 12); a.mulhi(12, 12, 12); a.addi5(4, 12); a.add(9, 12)
    a.movhi(0xFEDF, 0, 13)
    a.ldw(-19568, 13, 8); a.ldw(4, 8, 8); a.shr(28, 8)              # length, as the stock code
    a.cmpi(8, 8); a.br("bnh", "sized"); a.movi(8, 8)
    a.label("sized")
    a.stb(7, 0, 12); a.stb(8, 1, 12)
    a.ldw(-19564, 13, 13)
    a.ldw(0, 13, 8); a.stw(8, 4, 12); a.ldw(4, 13, 8); a.stw(8, 8, 12)
    a.addi5(1, 10); a.stb(10, 0, 9)                                 # publish last
    a.jump(RX_MISS)
    # Send: the stock telemetry step, then at most one frame per step.
    a.label("tx")
    a.enter(16)
    a.jump(TX_STOCK, LP)
    a.mov32(RAM, 9)
    a.movhi(0xFEDF, 0, 2); a.ldbu(-32442, 2, 2); a.cmpi(0, 2); a.br("bnz", "ready")
    a.ldbu(0, 9, 10); a.stb(10, 1, 9)                               # Linux not ready: forget
    a.leave(16)
    a.label("ready")
    a.ldbu(0, 9, 10); a.ldbu(1, 9, 11); a.cmp(10, 11); a.br("bz", "out")
    a.andi(SLOTS - 1, 11, 12); a.mulhi(12, 12, 12); a.addi5(4, 12); a.add(9, 12)
    for at, value in enumerate((0x0C, 0x08)): a.movi(value, 2); a.stb(2, at, SP)
    a.movea(TYPE, 0, 2); a.stb(2, 2, SP)
    for to, source in enumerate((0, 1, *range(4, 12)), 3): a.ldbu(source, 12, 2); a.stb(2, to, SP)
    a.mov(SP, 6); a.movi(13, 7); a.jump(SEND, LP)
    a.cmpi(0, 10); a.br("bnz", "out")                               # busy: try again later
    a.mov32(RAM, 9); a.ldbu(1, 9, 11); a.addi5(1, 11); a.stb(11, 1, 9)
    a.label("out")
    a.leave(16)
    return a.done(), a.labels


VERSION, MARK, OWN = 0xFFFFC, 0xFFFE0, (7, 5, 0, 4)

def acc2(data):
    return sum(struct.unpack(f">{len(data) // 4}I", data)) & 0xFFFFFFFF


def seal(image):
    struct.pack_into(">I", image, 0x100004, acc2(image[0x10000:0x100000]))
    struct.pack_into(">I", image, 0x100008, acc2(image[:0x100008]))


def patch(stock):
    if hashlib.sha256(stock).hexdigest() != STOCK:
        raise SystemExit("vipImage.bin não é o da 5532 LS: nada foi alterado")
    image = bytearray(stock)
    check = bytearray(stock); seal(check)
    if check != stock:
        raise SystemExit("As somas do arquivo original não conferem com o cálculo")
    code, labels = build()
    if any(image[CODE:CODE + len(code)]): raise SystemExit("Área de código ocupada")
    image[CODE:CODE + len(code)] = code
    for at, old, new in ((RX_HOOK, bytes.fromhex("c506ffff"), far(RX_HOOK, labels["rx"])),
                         (TX_HOOK, struct.pack("<2H", *far(TX_HOOK, TX_STOCK, LP)), far(TX_HOOK, labels["tx"], LP))):
        if image[at:at + 4] != old: raise SystemExit(f"Código inesperado em {at:#x}: {image[at:at+4].hex()}")
        struct.pack_into("<2H", image, at, *new)
    # Own version, so that the updater writes this image over 7.5.0.3 and the
    # factory 5532 writes its own back. At power-on the loader runs the program
    # only if the byte at MARK equals the sum of the four version bytes.
    if image[VERSION:VERSION + 4] != bytes((7, 5, 0, 3)) or image[MARK] != 15:
        raise SystemExit("Marca de versão inesperada")
    image[VERSION:VERSION + 4] = bytes(OWN)
    image[MARK] = sum(OWN) & 0xFF
    seal(image)
    return bytes(image), labels, len(code)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("stock", type=Path); p.add_argument("output", type=Path)
    o = p.parse_args()
    if o.output.exists() and o.output.samefile(o.stock): sys.exit("A saída não pode ser o original")
    image, labels, size = patch(o.stock.read_bytes())
    o.output.write_bytes(image)
    print(f"{size} bytes de código, rx {labels['rx']:#x}, tx {labels['tx']:#x}")
    print(hashlib.sha256(image).hexdigest())
