#include "cpu6502.hpp"

Cpu6502::Cpu6502(Bus b) : bus(b) {}

uint8_t Cpu6502::read(uint16_t a) const {
    return bus.read ? bus.read(bus.context, a) : 0;
}
void Cpu6502::write(uint16_t a, uint8_t v) const {
    if (bus.write) bus.write(bus.context, a, v);
}
uint16_t Cpu6502::fetch16() {
    const uint8_t lo = read(PC++);
    const uint8_t hi = read(PC++);
    return uint16_t(lo | (uint16_t(hi) << 8));
}
uint16_t Cpu6502::zp() { return read(PC++); }
uint16_t Cpu6502::zpx() { return uint8_t(read(PC++) + X); }
uint16_t Cpu6502::zpy() { return uint8_t(read(PC++) + Y); }
uint16_t Cpu6502::abs() { return fetch16(); }
uint16_t Cpu6502::absx(bool& crossed) {
    uint16_t base = fetch16(), result = uint16_t(base + X);
    crossed = (base & 0xFF00) != (result & 0xFF00);
    return result;
}
uint16_t Cpu6502::absy(bool& crossed) {
    uint16_t base = fetch16(), result = uint16_t(base + Y);
    crossed = (base & 0xFF00) != (result & 0xFF00);
    return result;
}
uint16_t Cpu6502::indx() {
    uint8_t p = uint8_t(read(PC++) + X);
    return uint16_t(read(p) | (uint16_t(read(uint8_t(p + 1))) << 8));
}
uint16_t Cpu6502::indy(bool& crossed) {
    uint8_t p = read(PC++);
    uint16_t base = uint16_t(read(p) | (uint16_t(read(uint8_t(p + 1))) << 8));
    uint16_t result = uint16_t(base + Y);
    crossed = (base & 0xFF00) != (result & 0xFF00);
    return result;
}
void Cpu6502::push(uint8_t v) { write(uint16_t(0x100 | SP), v); --SP; }
uint8_t Cpu6502::pop() { ++SP; return read(uint16_t(0x100 | SP)); }
void Cpu6502::setNZ(uint8_t v) { setFlag(Z, v == 0); setFlag(N, (v & 0x80) != 0); }
bool Cpu6502::flag(uint8_t f) const { return (P & f) != 0; }
void Cpu6502::setFlag(uint8_t f, bool v) { if (v) P |= f; else P &= uint8_t(~f); P |= U; }
void Cpu6502::compare(uint8_t l, uint8_t r) {
    uint16_t d = uint16_t(l) - uint16_t(r);
    setFlag(C, l >= r); setNZ(uint8_t(d));
}
uint8_t Cpu6502::adc(uint8_t v) {
    uint16_t sum = uint16_t(A) + v + (flag(C) ? 1 : 0);
    uint8_t result = uint8_t(sum);
    setFlag(C, sum > 0xFF);
    setFlag(V, ((~(A ^ v) & (A ^ result)) & 0x80) != 0);
    A = result; setNZ(A); return A;
}
uint8_t Cpu6502::sbc(uint8_t v) { return adc(uint8_t(~v)); }
uint8_t Cpu6502::asl(uint8_t v) { setFlag(C, v & 0x80); v <<= 1; setNZ(v); return v; }
uint8_t Cpu6502::lsr(uint8_t v) { setFlag(C, v & 1); v >>= 1; setNZ(v); return v; }
uint8_t Cpu6502::rol(uint8_t v) { bool c = flag(C); setFlag(C, v & 0x80); v = uint8_t((v << 1) | c); setNZ(v); return v; }
uint8_t Cpu6502::ror(uint8_t v) { bool c = flag(C); setFlag(C, v & 1); v = uint8_t((v >> 1) | (c ? 0x80 : 0)); setNZ(v); return v; }

void Cpu6502::reset() {
    A = X = Y = 0; SP = 0xFD; P = U | I;
    PC = uint16_t(read(0xFFFC) | (uint16_t(read(0xFFFD)) << 8));
    nmiPending = irqPending = false;
}
void Cpu6502::requestNMI() { nmiPending = true; }
void Cpu6502::requestIRQ() { irqPending = true; }

uint8_t Cpu6502::interrupt(uint16_t vector, bool brk) {
    push(uint8_t(PC >> 8)); push(uint8_t(PC));
    setFlag(B, brk);
    push(uint8_t(P | U));
    setFlag(I, true); setFlag(B, false);
    PC = uint16_t(read(vector) | (uint16_t(read(vector + 1)) << 8));
    return 7;
}
uint8_t Cpu6502::branch(bool condition) {
    int8_t offset = int8_t(read(PC++));
    if (!condition) return 2;
    uint16_t old = PC; PC = uint16_t(PC + offset);
    return uint8_t(3 + ((old & 0xFF00) != (PC & 0xFF00)));
}

uint8_t Cpu6502::step() {
    if (nmiPending) { nmiPending = false; return interrupt(0xFFFA, false); }
    if (irqPending && !flag(I)) { irqPending = false; return interrupt(0xFFFE, false); }

    const uint8_t op = read(PC++);
    bool cross = false;
    uint16_t addr = 0;
    uint8_t v = 0;

    // Official 6502 instruction set. Decimal mode is intentionally ignored:
    // the NES 2A03 CPU disables decimal arithmetic.
    switch (op) {
    // Loads
    case 0xA9: A=read(PC++); setNZ(A); return 2;
    case 0xA5: A=read(zp()); setNZ(A); return 3;
    case 0xB5: A=read(zpx()); setNZ(A); return 4;
    case 0xAD: A=read(abs()); setNZ(A); return 4;
    case 0xBD: addr=absx(cross); A=read(addr); setNZ(A); return 4+cross;
    case 0xB9: addr=absy(cross); A=read(addr); setNZ(A); return 4+cross;
    case 0xA1: A=read(indx()); setNZ(A); return 6;
    case 0xB1: addr=indy(cross); A=read(addr); setNZ(A); return 5+cross;
    case 0xA2: X=read(PC++); setNZ(X); return 2;
    case 0xA6: X=read(zp()); setNZ(X); return 3;
    case 0xB6: X=read(zpy()); setNZ(X); return 4;
    case 0xAE: X=read(abs()); setNZ(X); return 4;
    case 0xBE: addr=absy(cross); X=read(addr); setNZ(X); return 4+cross;
    case 0xA0: Y=read(PC++); setNZ(Y); return 2;
    case 0xA4: Y=read(zp()); setNZ(Y); return 3;
    case 0xB4: Y=read(zpx()); setNZ(Y); return 4;
    case 0xAC: Y=read(abs()); setNZ(Y); return 4;
    case 0xBC: addr=absx(cross); Y=read(addr); setNZ(Y); return 4+cross;

    // Stores
    case 0x85: write(zp(),A); return 3;
    case 0x95: write(zpx(),A); return 4;
    case 0x8D: write(abs(),A); return 4;
    case 0x9D: write(absx(cross),A); return 5;
    case 0x99: write(absy(cross),A); return 5;
    case 0x81: write(indx(),A); return 6;
    case 0x91: write(indy(cross),A); return 6;
    case 0x86: write(zp(),X); return 3;
    case 0x96: write(zpy(),X); return 4;
    case 0x8E: write(abs(),X); return 4;
    case 0x84: write(zp(),Y); return 3;
    case 0x94: write(zpx(),Y); return 4;
    case 0x8C: write(abs(),Y); return 4;

    // Transfers and register increments/decrements
    case 0xAA: X=A; setNZ(X); return 2;
    case 0x8A: A=X; setNZ(A); return 2;
    case 0xA8: Y=A; setNZ(Y); return 2;
    case 0x98: A=Y; setNZ(A); return 2;
    case 0xBA: X=SP; setNZ(X); return 2;
    case 0x9A: SP=X; return 2;
    case 0xE8: ++X; setNZ(X); return 2;
    case 0xCA: --X; setNZ(X); return 2;
    case 0xC8: ++Y; setNZ(Y); return 2;
    case 0x88: --Y; setNZ(Y); return 2;

    // Logical operations
    case 0x29: A &= read(PC++); setNZ(A); return 2;
    case 0x25: A &= read(zp()); setNZ(A); return 3;
    case 0x35: A &= read(zpx()); setNZ(A); return 4;
    case 0x2D: A &= read(abs()); setNZ(A); return 4;
    case 0x3D: addr=absx(cross); A &= read(addr); setNZ(A); return 4+cross;
    case 0x39: addr=absy(cross); A &= read(addr); setNZ(A); return 4+cross;
    case 0x21: A &= read(indx()); setNZ(A); return 6;
    case 0x31: addr=indy(cross); A &= read(addr); setNZ(A); return 5+cross;
    case 0x09: A |= read(PC++); setNZ(A); return 2;
    case 0x05: A |= read(zp()); setNZ(A); return 3;
    case 0x15: A |= read(zpx()); setNZ(A); return 4;
    case 0x0D: A |= read(abs()); setNZ(A); return 4;
    case 0x1D: addr=absx(cross); A |= read(addr); setNZ(A); return 4+cross;
    case 0x19: addr=absy(cross); A |= read(addr); setNZ(A); return 4+cross;
    case 0x01: A |= read(indx()); setNZ(A); return 6;
    case 0x11: addr=indy(cross); A |= read(addr); setNZ(A); return 5+cross;
    case 0x49: A ^= read(PC++); setNZ(A); return 2;
    case 0x45: A ^= read(zp()); setNZ(A); return 3;
    case 0x55: A ^= read(zpx()); setNZ(A); return 4;
    case 0x4D: A ^= read(abs()); setNZ(A); return 4;
    case 0x5D: addr=absx(cross); A ^= read(addr); setNZ(A); return 4+cross;
    case 0x59: addr=absy(cross); A ^= read(addr); setNZ(A); return 4+cross;
    case 0x41: A ^= read(indx()); setNZ(A); return 6;
    case 0x51: addr=indy(cross); A ^= read(addr); setNZ(A); return 5+cross;
    case 0x24: v=read(zp()); setFlag(Z,(A&v)==0); setFlag(V,v&0x40); setFlag(N,v&0x80); return 3;
    case 0x2C: v=read(abs()); setFlag(Z,(A&v)==0); setFlag(V,v&0x40); setFlag(N,v&0x80); return 4;

    // Arithmetic and comparisons
    case 0x69: adc(read(PC++)); return 2;
    case 0x65: adc(read(zp())); return 3;
    case 0x75: adc(read(zpx())); return 4;
    case 0x6D: adc(read(abs())); return 4;
    case 0x7D: addr=absx(cross); adc(read(addr)); return 4+cross;
    case 0x79: addr=absy(cross); adc(read(addr)); return 4+cross;
    case 0x61: adc(read(indx())); return 6;
    case 0x71: addr=indy(cross); adc(read(addr)); return 5+cross;
    case 0xE9: case 0xEB: sbc(read(PC++)); return 2;
    case 0xE5: sbc(read(zp())); return 3;
    case 0xF5: sbc(read(zpx())); return 4;
    case 0xED: sbc(read(abs())); return 4;
    case 0xFD: addr=absx(cross); sbc(read(addr)); return 4+cross;
    case 0xF9: addr=absy(cross); sbc(read(addr)); return 4+cross;
    case 0xE1: sbc(read(indx())); return 6;
    case 0xF1: addr=indy(cross); sbc(read(addr)); return 5+cross;
    case 0xC9: compare(A,read(PC++)); return 2;
    case 0xC5: compare(A,read(zp())); return 3;
    case 0xD5: compare(A,read(zpx())); return 4;
    case 0xCD: compare(A,read(abs())); return 4;
    case 0xDD: addr=absx(cross); compare(A,read(addr)); return 4+cross;
    case 0xD9: addr=absy(cross); compare(A,read(addr)); return 4+cross;
    case 0xC1: compare(A,read(indx())); return 6;
    case 0xD1: addr=indy(cross); compare(A,read(addr)); return 5+cross;
    case 0xE0: compare(X,read(PC++)); return 2;
    case 0xE4: compare(X,read(zp())); return 3;
    case 0xEC: compare(X,read(abs())); return 4;
    case 0xC0: compare(Y,read(PC++)); return 2;
    case 0xC4: compare(Y,read(zp())); return 3;
    case 0xCC: compare(Y,read(abs())); return 4;

    // Shifts and rotates
    case 0x0A: A=asl(A); return 2;
    case 0x06: addr=zp(); write(addr,asl(read(addr))); return 5;
    case 0x16: addr=zpx(); write(addr,asl(read(addr))); return 6;
    case 0x0E: addr=abs(); write(addr,asl(read(addr))); return 6;
    case 0x1E: addr=absx(cross); write(addr,asl(read(addr))); return 7;
    case 0x4A: A=lsr(A); return 2;
    case 0x46: addr=zp(); write(addr,lsr(read(addr))); return 5;
    case 0x56: addr=zpx(); write(addr,lsr(read(addr))); return 6;
    case 0x4E: addr=abs(); write(addr,lsr(read(addr))); return 6;
    case 0x5E: addr=absx(cross); write(addr,lsr(read(addr))); return 7;
    case 0x2A: A=rol(A); return 2;
    case 0x26: addr=zp(); write(addr,rol(read(addr))); return 5;
    case 0x36: addr=zpx(); write(addr,rol(read(addr))); return 6;
    case 0x2E: addr=abs(); write(addr,rol(read(addr))); return 6;
    case 0x3E: addr=absx(cross); write(addr,rol(read(addr))); return 7;
    case 0x6A: A=ror(A); return 2;
    case 0x66: addr=zp(); write(addr,ror(read(addr))); return 5;
    case 0x76: addr=zpx(); write(addr,ror(read(addr))); return 6;
    case 0x6E: addr=abs(); write(addr,ror(read(addr))); return 6;
    case 0x7E: addr=absx(cross); write(addr,ror(read(addr))); return 7;

    // Memory increment/decrement
    case 0xE6: addr=zp(); v=uint8_t(read(addr)+1); write(addr,v); setNZ(v); return 5;
    case 0xF6: addr=zpx(); v=uint8_t(read(addr)+1); write(addr,v); setNZ(v); return 6;
    case 0xEE: addr=abs(); v=uint8_t(read(addr)+1); write(addr,v); setNZ(v); return 6;
    case 0xFE: addr=absx(cross); v=uint8_t(read(addr)+1); write(addr,v); setNZ(v); return 7;
    case 0xC6: addr=zp(); v=uint8_t(read(addr)-1); write(addr,v); setNZ(v); return 5;
    case 0xD6: addr=zpx(); v=uint8_t(read(addr)-1); write(addr,v); setNZ(v); return 6;
    case 0xCE: addr=abs(); v=uint8_t(read(addr)-1); write(addr,v); setNZ(v); return 6;
    case 0xDE: addr=absx(cross); v=uint8_t(read(addr)-1); write(addr,v); setNZ(v); return 7;

    // Branches
    case 0x10: return branch(!flag(N));
    case 0x30: return branch(flag(N));
    case 0x50: return branch(!flag(V));
    case 0x70: return branch(flag(V));
    case 0x90: return branch(!flag(C));
    case 0xB0: return branch(flag(C));
    case 0xD0: return branch(!flag(Z));
    case 0xF0: return branch(flag(Z));

    // Jumps, calls and returns
    case 0x4C: PC=abs(); return 3;
    case 0x6C: {
        uint16_t p=abs();
        // Preserve the original NMOS 6502 indirect-JMP page-wrap behavior.
        uint16_t hi=uint16_t((p & 0xFF00) | uint8_t(p + 1));
        PC=uint16_t(read(p) | (uint16_t(read(hi)) << 8)); return 5;
    }
    case 0x20: {
        uint16_t target=fetch16(); uint16_t ret=uint16_t(PC-1);
        push(uint8_t(ret >> 8)); push(uint8_t(ret)); PC=target; return 6;
    }
    case 0x60: { uint8_t lo=pop(), hi=pop(); PC=uint16_t((lo | (uint16_t(hi)<<8))+1); return 6; }
    case 0x40: { P=uint8_t((pop() & ~B) | U); uint8_t lo=pop(), hi=pop(); PC=uint16_t(lo | (uint16_t(hi)<<8)); return 6; }

    // Stack
    case 0x48: push(A); return 3;
    case 0x68: A=pop(); setNZ(A); return 4;
    case 0x08: push(uint8_t(P | B | U)); return 3;
    case 0x28: P=uint8_t((pop() & ~B) | U); return 4;

    // Flag changes
    case 0x18: setFlag(C,false); return 2;
    case 0x38: setFlag(C,true); return 2;
    case 0x58: setFlag(I,false); return 2;
    case 0x78: setFlag(I,true); return 2;
    case 0xB8: setFlag(V,false); return 2;
    case 0xD8: setFlag(D,false); return 2;
    case 0xF8: setFlag(D,true); return 2;

    case 0xEA: return 2; // NOP
    case 0x00: ++PC; return interrupt(0xFFFE,true);
    default:
        // Unknown/undocumented opcode: consume a safe two-cycle NOP.
        return 2;
    }
}
